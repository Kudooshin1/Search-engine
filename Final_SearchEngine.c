#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <time.h>
#include <math.h>
#include <windows.h>

#define STRCASECMP _stricmp
#define MAX_WORD_LEN 100
#define MAX_TOKENS 5000
#define MAX_QUERY_TOKENS 32
#define MAX_DOCUMENTS 2000
#define MAX_DOCS MAX_DOCUMENTS
#define MAX_INPUT 256

// ============================================================================
// SHARED DATA STRUCTURES
// ============================================================================
typedef struct PostingNode {
    int doc_id;
    int term_freq;
    struct PostingNode *next;
} PostingNode;

typedef struct TermNode {
    char term[MAX_WORD_LEN];
    PostingNode *postings;
    struct TermNode *next;
} TermNode;

typedef struct {
    int doc_id;
    float score;
} SearchResult;

typedef struct {
    bool has_result;
    char query[256];
    int top_k;
    int count;
    double index_ms;
    double linear_ms;
    SearchResult items[MAX_DOCS];
} LastSearchReport;

// ============================================================================
// GLOBAL ENGINE STATE (Shared across interface2.c handlers)
// ============================================================================
static char g_doc_names[MAX_DOCUMENTS + 1][MAX_PATH];
static int g_doc_lengths[MAX_DOCUMENTS + 1];
static char g_doc_tokens[MAX_TOKENS][MAX_WORD_LEN];
static SearchResult g_results[MAX_DOCUMENTS];

static char g_folder_path[MAX_PATH] = "Document";
static char g_index_file[MAX_PATH] = "inverted_index_document.txt";
static int g_total_docs = 0;
static int g_max_doc_id = 0;
static long long g_total_tokens = 0;
static int g_top_k = 5;

static TermNode *g_index_head = NULL;
static LastSearchReport g_last_report;

// ============================================================================
// [MODULE 1] RECURSIVE DIRECTORY TRAVERSAL (Recursive_Transversal (1).c)
// ============================================================================
void traverse_directory(const char *base_path, char doc_names[][MAX_PATH], int *max_doc_id, int *total_docs) {
    char search_path[MAX_PATH * 2];
    int written = snprintf(search_path, sizeof(search_path), "%s\\*", base_path);
    if (written < 0 || written >= (int)sizeof(search_path)) return;

    WIN32_FIND_DATA findData;
    HANDLE hfind = FindFirstFileA(search_path, &findData);
    if (hfind == INVALID_HANDLE_VALUE) return;

    do {
        if (strcmp(findData.cFileName, ".") == 0 || strcmp(findData.cFileName, "..") == 0) {
            continue;
        }
        char full_path[MAX_PATH * 2];
        int path_written = snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, findData.cFileName);
        if (path_written < 0 || path_written >= (int)sizeof(full_path)) continue;

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            traverse_directory(full_path, doc_names, max_doc_id, total_docs);
        } else {
            int len = (int)strlen(findData.cFileName);
            if (len > 4 && STRCASECMP(findData.cFileName + len - 4, ".txt") == 0) {
                if (*total_docs < MAX_DOCUMENTS) {
                    (*total_docs)++;
                    int current_id = *total_docs;
                    strncpy(doc_names[current_id], full_path, MAX_PATH - 1);
                    doc_names[current_id][MAX_PATH - 1] = '\0';
                    if (current_id > *max_doc_id) *max_doc_id = current_id;
                }
            }
        }
    } while (FindNextFileA(hfind, &findData) != 0);

    FindClose(hfind);
}

// ============================================================================
// [MODULE 2 & 4] STOPWORDS, TOKENIZATION & QUERY PREPROCESSING
// ============================================================================
bool is_stopword(const char *word) {
    const char *stopwords[] = {
        "the", "and", "for", "with", "that", "this", "from", "are", "was", "were"
    };
    int count = (int)(sizeof(stopwords) / sizeof(stopwords[0]));
    for (int i = 0; i < count; i++) {
        if (strcmp(word, stopwords[i]) == 0) {
            return true;
        }
    }
    return false;
}

int process_document(const char *filepath, char output_tokens[MAX_TOKENS][MAX_WORD_LEN]) {
    FILE *file = fopen(filepath, "r");
    if (!file) return 0;

    char line_buf[1024];
    long after_header_pos = ftell(file);
    int found_blank = 0;

    while (fgets(line_buf, sizeof(line_buf), file) != NULL) {
        if (line_buf[0] == '\n' || line_buf[0] == '\r') {
            found_blank = 1;
            break;
        }
        if (strchr(line_buf, ':') == NULL) {
            fseek(file, after_header_pos, SEEK_SET);
            break;
        }
        after_header_pos = ftell(file);
    }
    if (!found_blank && ftell(file) > 0) {
        rewind(file);
    }

    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int ch;

    while ((ch = fgetc(file)) != EOF) {
        if (isalnum((unsigned char)ch)) {
            if (word_len < MAX_WORD_LEN - 1) {
                word[word_len++] = (char)tolower((unsigned char)ch);
            }
        } else if (word_len > 0) {
            word[word_len] = '\0';
            if (word_len >= 3 && !is_stopword(word) && token_count < MAX_TOKENS) {
                strcpy(output_tokens[token_count++], word);
            }
            word_len = 0;
        }
    }
    if (word_len > 0 && token_count < MAX_TOKENS) {
        word[word_len] = '\0';
        if (word_len >= 3 && !is_stopword(word)) {
            strcpy(output_tokens[token_count++], word);
        }
    }

    fclose(file);
    return token_count;
}

int preprocess_query(const char *raw_query, char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN]) {
    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int query_len = (int)strlen(raw_query);

    for (int i = 0; i <= query_len; i++) {
        char c = raw_query[i];
        if (isalnum((unsigned char)c) && word_len < MAX_WORD_LEN - 1) {
            word[word_len++] = (char)tolower((unsigned char)c);
            continue;
        }
        if (word_len == 0) continue;

        word[word_len] = '\0';
        if (word_len >= 3 && !is_stopword(word) && token_count < MAX_QUERY_TOKENS) {
            bool duplicate = false;
            for (int k = 0; k < token_count; k++) {
                if (strcmp(tokens[k], word) == 0) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                strcpy(tokens[token_count++], word);
            }
        }
        word_len = 0;
    }
    return token_count;
}

// ============================================================================
// [MODULE 3] INVERTED INDEX, SAVE & LOAD (Save_and_load.c)
// ============================================================================
TermNode* create_term_node(const char *term) {
    TermNode *node = (TermNode*)malloc(sizeof(TermNode));
    if (!node) return NULL;
    strncpy(node->term, term, MAX_WORD_LEN - 1);
    node->term[MAX_WORD_LEN - 1] = '\0';
    node->postings = NULL;
    node->next = NULL;
    return node;
}

TermNode* find_term(TermNode *head, const char *term) {
    while (head != NULL) {
        if (strcmp(head->term, term) == 0) return head;
        head = head->next;
    }
    return NULL;
}

void insert_inverted_index_freq(TermNode **head, const char *term, int doc_id, int freq) {
    if (freq <= 0) return;

    TermNode *curr = *head;
    TermNode *prev = NULL;
    while (curr != NULL && strcmp(curr->term, term) != 0) {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL) {
        curr = create_term_node(term);
        if (!curr) return;
        if (prev == NULL) *head = curr;
        else prev->next = curr;
    }

    PostingNode *p_curr = curr->postings;
    PostingNode *p_prev = NULL;
    while (p_curr != NULL && p_curr->doc_id != doc_id) {
        p_prev = p_curr;
        p_curr = p_curr->next;
    }

    if (p_curr == NULL) {
        PostingNode *new_p = (PostingNode*)malloc(sizeof(PostingNode));
        if (!new_p) return;
        new_p->doc_id = doc_id;
        new_p->term_freq = freq;
        new_p->next = NULL;
        if (p_prev == NULL) curr->postings = new_p;
        else p_prev->next = new_p;
    } else {
        p_curr->term_freq += freq;
    }
}

void build_index_filename(const char *folder_path, char *out_name, size_t out_size) {
    char safe_tag[128];
    size_t idx = 0;

    for (size_t i = 0; folder_path[i] != '\0' && idx < sizeof(safe_tag) - 1; i++) {
        char c = folder_path[i];
        if (isalnum((unsigned char)c)) {
            safe_tag[idx++] = (char)tolower((unsigned char)c);
        } else if (idx > 0 && safe_tag[idx - 1] != '_') {
            safe_tag[idx++] = '_';
        }
    }

    while (idx > 0 && safe_tag[idx - 1] == '_') idx--;
    if (idx == 0) {
        strcpy(safe_tag, "default");
        idx = 7;
    }
    safe_tag[idx] = '\0';

    snprintf(out_name, out_size, "inverted_index_%s.txt", safe_tag);
}

char* read_line_dynamic(FILE *file) {
    size_t cap = 4096;
    size_t len = 0;
    char *buf = (char*)malloc(cap);
    if (!buf) return NULL;

    int ch;
    while ((ch = fgetc(file)) != EOF) {
        if (len + 1 >= cap) {
            cap *= 2;
            char *grown = (char*)realloc(buf, cap);
            if (!grown) {
                free(buf);
                return NULL;
            }
            buf = grown;
        }
        buf[len++] = (char)ch;
        if (ch == '\n') break;
    }

    if (len == 0 && ch == EOF) {
        free(buf);
        return NULL;
    }

    buf[len] = '\0';
    return buf;
}

void save_index_to_file(TermNode *head, const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        printf("[Error] Failed to save index to '%s'.\n", filename);
        return;
    }

    for (TermNode *t_curr = head; t_curr != NULL; t_curr = t_curr->next) {
        fprintf(file, "%s", t_curr->term);
        for (PostingNode *p_curr = t_curr->postings; p_curr != NULL; p_curr = p_curr->next) {
            fprintf(file, " %d:%d", p_curr->doc_id, p_curr->term_freq);
        }
        fprintf(file, "\n");
    }
    fclose(file);
}

TermNode* load_index_from_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) return NULL;

    TermNode *head = NULL;
    char *line = NULL;

    while ((line = read_line_dynamic(file)) != NULL) {
        char *token = strtok(line, " \t\r\n");
        if (!token) {
            free(line);
            continue;
        }

        char term[MAX_WORD_LEN];
        strncpy(term, token, MAX_WORD_LEN - 1);
        term[MAX_WORD_LEN - 1] = '\0';

        char *posting_str = strtok(NULL, " \t\r\n");
        while (posting_str != NULL) {
            int doc_id, freq;
            if (sscanf(posting_str, "%d:%d", &doc_id, &freq) == 2 && freq > 0) {
                insert_inverted_index_freq(&head, term, doc_id, freq);
            }
            posting_str = strtok(NULL, " \t\r\n");
        }
        free(line);
    }

    fclose(file);
    return head;
}

// ============================================================================
// [MODULE 5] RELEVANCE RANKING & TOP-K SORTING
// ============================================================================
int count_doc_freq(const TermNode *term_node, int max_doc_id, char doc_names[][MAX_PATH]) {
    if (!term_node) return 0;
    int df = 0;
    PostingNode *curr = term_node->postings;
    while (curr != NULL) {
        if (curr->doc_id >= 1 && curr->doc_id <= max_doc_id && doc_names[curr->doc_id][0] != '\0') {
            df++;
        }
        curr = curr->next;
    }
    return df;
}

float compute_idf(int total_docs, int doc_freq) {
    if (total_docs <= 0 || doc_freq <= 0) return 0.0f;
    return (float)(log10((double)total_docs / (double)doc_freq) + 1.0);
}

int compare_search_results(const void *a, const void *b) {
    const SearchResult *ra = (const SearchResult *)a;
    const SearchResult *rb = (const SearchResult *)b;
    if (ra->score < rb->score) return 1;
    if (ra->score > rb->score) return -1;
    if (ra->doc_id > rb->doc_id) return 1;
    if (ra->doc_id < rb->doc_id) return -1;
    return 0;
}

int search_inverted_index(
    TermNode *index_head,
    const char *raw_query,
    int total_docs,
    int max_doc_id,
    char doc_names[][MAX_PATH],
    const int doc_lengths[],
    SearchResult *results,
    char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN],
    int *out_token_count
) {
    for (int i = 0; i < max_doc_id; i++) {
        results[i].doc_id = i + 1;
        results[i].score = 0.0f;
    }

    *out_token_count = preprocess_query(raw_query, tokens);
    for (int i = 0; i < *out_token_count; i++) {
        TermNode *term_node = find_term(index_head, tokens[i]);
        if (term_node == NULL) continue;

        int df = count_doc_freq(term_node, max_doc_id, doc_names);
        if (df <= 0) continue;
        float idf = compute_idf(total_docs, df);
        if (idf <= 0.0f) continue;

        PostingNode *curr = term_node->postings;
        while (curr != NULL) {
            if (curr->doc_id >= 1 && curr->doc_id <= max_doc_id && doc_names[curr->doc_id][0] != '\0') {
                int d_len = (doc_lengths && doc_lengths[curr->doc_id] > 0) ? doc_lengths[curr->doc_id] : 1;
                float norm_tf = ((float)curr->term_freq * 100.0f) / (float)d_len;
                results[curr->doc_id - 1].score += norm_tf * idf;
            }
            curr = curr->next;
        }
    }

    qsort(results, (size_t)max_doc_id, sizeof(SearchResult), compare_search_results);

    int matches = 0;
    for (int i = 0; i < max_doc_id; i++) {
        if (results[i].score > 0.0f) matches++;
    }
    return matches;
}

// ============================================================================
// [MODULE 6] LINEAR SCAN HELPER (Benchmarking.c)
// ============================================================================
int linear_scan_count_matches(const char *raw_query, int max_doc_id, char doc_names[][MAX_PATH]) {
    char q_tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int q_count = preprocess_query(raw_query, q_tokens);
    if (q_count == 0) return 0;

    static char doc_tokens[MAX_TOKENS][MAX_WORD_LEN];
    int matching_docs = 0;

    for (int d = 1; d <= max_doc_id; d++) {
        if (doc_names[d][0] == '\0') continue;
        int t_count = process_document(doc_names[d], doc_tokens);
        bool matched_any = false;

        for (int i = 0; i < t_count && !matched_any; i++) {
            for (int q = 0; q < q_count; q++) {
                if (strcmp(doc_tokens[i], q_tokens[q]) == 0) {
                    matched_any = true;
                    break;
                }
            }
        }
        if (matched_any) matching_docs++;
    }
    return matching_docs;
}

// ============================================================================
// [MODULE 7] MEMORY CLEANUP & REPORT HELPERS
// ============================================================================
void free_index(TermNode **head) {
    if (head == NULL || *head == NULL) return;

    TermNode *curr_term = *head;
    while (curr_term != NULL) {
        PostingNode *curr_post = curr_term->postings;
        while (curr_post != NULL) {
            PostingNode *next_post = curr_post->next;
            free(curr_post);
            curr_post = next_post;
        }
        TermNode *next_term = curr_term->next;
        free(curr_term);
        curr_term = next_term;
    }
    *head = NULL;
}

void reset_report(LastSearchReport *report) {
    if (report == NULL) return;
    report->has_result = false;
    report->query[0] = '\0';
    report->top_k = 0;
    report->count = 0;
    report->index_ms = 0.0;
    report->linear_ms = 0.0;
}

void cleanup_system(TermNode **index_head, LastSearchReport *report) {
    free_index(index_head);
    reset_report(report);
}

// Helper to load or build index for a given folder path
bool load_or_build_folder(const char *folder_path, bool force_rebuild) {
    size_t path_len = strlen(folder_path);
    char clean_folder[MAX_PATH];
    strncpy(clean_folder, folder_path, MAX_PATH - 1);
    clean_folder[MAX_PATH - 1] = '\0';

    while (path_len > 1 && (clean_folder[path_len - 1] == '\\' || clean_folder[path_len - 1] == '/')) {
        clean_folder[--path_len] = '\0';
    }

    int new_total = 0, new_max = 0;
    static char temp_names[MAX_DOCUMENTS + 1][MAX_PATH];
    memset(temp_names, 0, sizeof(temp_names));

    traverse_directory(clean_folder, temp_names, &new_max, &new_total);
    if (new_total == 0) {
        printf("[Error] No .txt files found in '%s' or folder cannot be accessed.\n", clean_folder);
        return false;
    }

    cleanup_system(&g_index_head, &g_last_report);
    strcpy(g_folder_path, clean_folder);
    memcpy(g_doc_names, temp_names, sizeof(g_doc_names));
    memset(g_doc_lengths, 0, sizeof(g_doc_lengths));
    g_total_docs = new_total;
    g_max_doc_id = new_max;
    g_total_tokens = 0;

    build_index_filename(g_folder_path, g_index_file, sizeof(g_index_file));

    if (!force_rebuild) {
        g_index_head = load_index_from_file(g_index_file);
    }

    if (g_index_head != NULL) {
        for (TermNode *t = g_index_head; t != NULL; t = t->next) {
            for (PostingNode *p = t->postings; p != NULL; p = p->next) {
                g_total_tokens += p->term_freq;
                if (p->doc_id >= 1 && p->doc_id <= g_max_doc_id) {
                    g_doc_lengths[p->doc_id] += p->term_freq;
                }
            }
        }
        printf("[Success] Loaded %d docs and cached index from '%s'.\n", g_total_docs, g_index_file);
    } else {
        clock_t t0 = clock();
        for (int id = 1; id <= g_max_doc_id; id++) {
            int count = process_document(g_doc_names[id], g_doc_tokens);
            g_doc_lengths[id] = count;
            g_total_tokens += count;
            for (int i = 0; i < count; i++) {
                insert_inverted_index_freq(&g_index_head, g_doc_tokens[i], id, 1);
            }
        }
        double build_ms = ((double)(clock() - t0)) / CLOCKS_PER_SEC * 1000.0;
        save_index_to_file(g_index_head, g_index_file);
        printf("[Success] Indexed %d docs in %.2f ms and saved to '%s'.\n",
               g_total_docs, build_ms, g_index_file);
    }
    return true;
}

// ============================================================================
// TEAMMATE'S INTERFACE (interface2.c — Connected to All 7 Modules)
// ============================================================================

// Read a line of text and remove the newline at the end
void read_line(char *buffer, int size) {
    if (fgets(buffer, size, stdin) != NULL) {
        if (strchr(buffer, '\n') == NULL) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF);
        }
        buffer[strcspn(buffer, "\r\n")] = '\0';
    } else {
        buffer[0] = '\0';
    }
}

// Safely read an integer choice to avoid infinite loop
int read_int_choice(void) {
    char buf[64];
    read_line(buf, sizeof(buf));
    return atoi(buf);
}

// 1. Search keyword and compare index with linear scan speed
void handle_search_query(void) {
    if (g_index_head == NULL || g_total_docs == 0) {
        printf("[Error] Index is empty. Please load or rebuild a folder first (Option 5).\n");
        return;
    }

    char query[MAX_INPUT];
    printf("\nEnter search query: ");
    read_line(query, sizeof(query));

    if (strlen(query) == 0) {
        printf("[Error] Query cannot be empty.\n");
        return;
    }

    char q_tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int q_count = 0;

    // Measure inverted index search time in milliseconds
    clock_t start_idx = clock();
    int matches = search_inverted_index(g_index_head, query, g_total_docs, g_max_doc_id,
                                        g_doc_names, g_doc_lengths, g_results, q_tokens, &q_count);
    clock_t end_idx = clock();
    double time_idx = ((double)(end_idx - start_idx) / CLOCKS_PER_SEC) * 1000.0;

    if (q_count == 0) {
        printf("[Error] Query contained only stopwords or words shorter than 3 letters.\n");
        return;
    }

    // Measure linear scan time for comparison
    clock_t start_lin = clock();
    int linear_matches = linear_scan_count_matches(query, g_max_doc_id, g_doc_names);
    clock_t end_lin = clock();
    double time_lin = ((double)(end_lin - start_lin) / CLOCKS_PER_SEC) * 1000.0;

    // Save results into g_last_report for Option 4 (Save Report)
    g_last_report.has_result = true;
    strncpy(g_last_report.query, query, sizeof(g_last_report.query) - 1);
    g_last_report.query[sizeof(g_last_report.query) - 1] = '\0';
    g_last_report.top_k = g_top_k;
    g_last_report.index_ms = time_idx;
    g_last_report.linear_ms = time_lin;
    g_last_report.count = 0;

    printf("\n--- Top-%d Search Results for \"%s\" (%d matching docs) ---\n",
           g_top_k, query, matches);
    if (matches == 0) {
        printf("No matching documents found.\n");
    } else {
        for (int i = 0; i < g_max_doc_id && g_last_report.count < g_top_k; i++) {
            if (g_results[i].score > 0.0f) {
                g_last_report.items[g_last_report.count++] = g_results[i];
                printf("Rank %d | Doc ID: %03d | TF-IDF Score: %.4f | %s\n",
                       g_last_report.count, g_results[i].doc_id,
                       g_results[i].score, g_doc_names[g_results[i].doc_id]);
            }
        }
    }

    printf("\n--- Performance Comparison ---\n");
    printf("Inverted Index Time : %.4f ms (%d matches)\n", time_idx, matches);
    printf("Linear Scan Time    : %.4f ms (%d matches)\n", time_lin, linear_matches);
    if (time_idx > 0.0001) {
        printf("Speedup Factor      : %.2fx faster\n", time_lin / time_idx);
    }
}

// 2. Display total documents, unique terms and tokens
void handle_show_statistics(void) {
    int unique_terms = 0;
    long long total_postings = 0;

    for (TermNode *t = g_index_head; t != NULL; t = t->next) {
        unique_terms++;
        for (PostingNode *p = t->postings; p != NULL; p = p->next) {
            total_postings++;
        }
    }

    printf("\n==================================================\n");
    printf("             Comprehensive Statistics             \n");
    printf("==================================================\n");
    printf("Active Folder           : %s\n", g_folder_path);
    printf("Total Documents Indexed : %d\n", g_total_docs);
    printf("Total Unique Terms      : %d\n", unique_terms);
    printf("Total Tokens Processed  : %lld\n", g_total_tokens);
    printf("Total Posting Entries   : %lld\n", total_postings);
    printf("==================================================\n");
}

// 3. Display the full text of a document by its ID (up to 30 lines preview)
void handle_view_document(void) {
    printf("\nEnter Document ID to view (1 to %d): ", g_max_doc_id);
    int doc_id = read_int_choice();

    if (doc_id < 1 || doc_id > g_max_doc_id || g_doc_names[doc_id][0] == '\0') {
        printf("[Error] Invalid Document ID.\n");
        return;
    }

    FILE *file = fopen(g_doc_names[doc_id], "r");
    if (file == NULL) {
        printf("[Error] Cannot open file: %s\n", g_doc_names[doc_id]);
        return;
    }

    printf("\n--- Document #%03d (%s) ---\n", doc_id, g_doc_names[doc_id]);
    char line[512];
    int line_count = 0;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line_count >= 30) {
            printf("\n... [Preview stopped after 30 lines] ...\n");
            break;
        }
        printf("%s", line);
        line_count++;
    }
    fclose(file);
    printf("\n--------------------------------------------------\n");
}

// 4. Save summary statistics and results to report.txt
void handle_save_report(void) {
    FILE *fp = fopen("report.txt", "w");
    if (fp == NULL) {
        printf("[Error] Could not create 'report.txt'.\n");
        return;
    }

    int unique_terms = 0;
    long long total_postings = 0;
    for (TermNode *t = g_index_head; t != NULL; t = t->next) {
        unique_terms++;
        for (PostingNode *p = t->postings; p != NULL; p = p->next) {
            total_postings++;
        }
    }

    fprintf(fp, "========== Search Engine Report ==========\n");
    fprintf(fp, "Folder Path        : %s\n", g_folder_path);
    fprintf(fp, "Total Documents    : %d\n", g_total_docs);
    fprintf(fp, "Total Unique Terms : %d\n", unique_terms);
    fprintf(fp, "Total Tokens       : %lld\n", g_total_tokens);
    fprintf(fp, "Total Postings     : %lld\n", total_postings);
    fprintf(fp, "==========================================\n\n");

    if (g_last_report.has_result) {
        fprintf(fp, "Last Query         : \"%s\" (Top %d)\n", g_last_report.query, g_last_report.top_k);
        fprintf(fp, "Index Search Time  : %.4f ms\n", g_last_report.index_ms);
        fprintf(fp, "Linear Scan Time   : %.4f ms\n", g_last_report.linear_ms);
        if (g_last_report.index_ms > 0.0001) {
            fprintf(fp, "Speedup Factor     : %.2fx\n", g_last_report.linear_ms / g_last_report.index_ms);
        }
        fprintf(fp, "\nRank | Doc ID | TF-IDF Score | File Path\n");
        fprintf(fp, "------------------------------------------------\n");
        for (int i = 0; i < g_last_report.count; i++) {
            int id = g_last_report.items[i].doc_id;
            fprintf(fp, "%-4d | %06d | %-12.4f | %s\n",
                    i + 1, id, g_last_report.items[i].score, g_doc_names[id]);
        }
    } else {
        fprintf(fp, "Last Query         : (No search performed yet)\n");
    }

    fclose(fp);
    printf("[Success] Report has been saved to 'report.txt'.\n");
}

// 5. Clear old index and rebuild from a given folder
void handle_rebuild_index(void) {
    char new_folder[MAX_PATH];
    while (1) {
                printf("Enter folder path to rebuild index (or type 'cancel' to go back): ");
                read_line(new_folder, sizeof(new_folder));

                if (STRCASECMP(new_folder, "cancel") == 0) {
                    printf("Rebuild cancelled. Returning to menu...\n");
                    break;
                }

                if (strlen(new_folder) == 0) {
                    printf("[Error] Folder path cannot be empty. Try again or type 'cancel'.\n");
                    continue;
                }

                if (load_or_build_folder(new_folder, true)) {
                    break;
                }

                printf("Please enter a valid folder path containing .txt files, or type 'cancel'.\n\n");
            }
}

// Main menu loop
void run_menu(void) {
    int choice = 0;

    while (1) {
        printf("\n==================================================\n");
        printf("                Search Engine Menu                \n");
        printf("==================================================\n");
        printf("1. Search Query (TF-IDF + Index vs Linear Scan)\n");
        printf("2. Show Comprehensive Statistics\n");
        printf("3. View Document Content\n");
        printf("4. Save Report to 'report.txt'\n");
        printf("5. Rebuild Index from Folder\n");
        printf("6. Exit\n");
        printf("--------------------------------------------------\n");
        printf("Enter choice: ");

        choice = read_int_choice();

        switch (choice) {
            case 1:
                handle_search_query();
                break;
            case 2:
                handle_show_statistics();
                break;
            case 3:
                handle_view_document();
                break;
            case 4:
                handle_save_report();
                break;
            case 5: 
                handle_rebuild_index();
            break;
            case 6:
                cleanup_system(&g_index_head, &g_last_report);
                printf("Exiting Search Engine. Goodbye!\n");
                return;
            default:
                printf("[Invalid] Please enter a number between 1 and 6.\n");
                break;
        }
    }
}

int main(void) {
    reset_report(&g_last_report);

    char startup_folder[MAX_PATH];
    char active_folder[MAX_PATH] = "Document";

    while (1) {
        printf("Enter document folder path (press Enter for '%s', or type 'exit' to quit): ", active_folder);
        read_line(startup_folder, sizeof(startup_folder));

        if (STRCASECMP(startup_folder, "exit") == 0) {
            cleanup_system(&g_index_head, &g_last_report);
            printf("Exiting Search Engine. Goodbye!\n");
            return 0;
        }

        if (strlen(startup_folder) == 0) {
            strncpy(startup_folder, active_folder, MAX_PATH - 1);
            startup_folder[MAX_PATH - 1] = '\0';
        }

        if (load_or_build_folder(startup_folder, false)) {
            strncpy(active_folder, startup_folder, MAX_PATH - 1);
            active_folder[MAX_PATH - 1] = '\0';
            break;
        }

        printf("Please try again with a valid folder containing .txt files.\n\n");
    }

    run_menu();
    return 0;
}