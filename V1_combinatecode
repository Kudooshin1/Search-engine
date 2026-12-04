#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <windows.h>

#define MAX_WORD_LEN 100
#define MAX_TOKENS 5000
#define MAX_QUERY_TOKENS 20
#define MAX_DOCS 2000

// ==========================================
// SHARED DATA STRUCTURES (Member 2 & 3)
// ==========================================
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

// ==========================================
// SHARED STOPWORDS HELPER (Member 1 & 3)
// ==========================================
const char *STOPWORDS[] = {"the", "is", "at", "and", "a", "of", "in", "to"};
const int STOPWORDS_COUNT = 8;

bool is_stopword(const char *token) {
    for (int i = 0; i < STOPWORDS_COUNT; i++) {
        if (strcmp(token, STOPWORDS[i]) == 0) {
            return true;
        }
    }
    return false;
}

// ==========================================
// MEMBER 1: DOCUMENT PROCESSING & TOKENIZER
// ==========================================
int extract_doc_id(const char *filename) {
    int id = 0;
    if (sscanf(filename, "doc_%d.txt", &id) == 1 && id > 0) {
        return id;
    }
    return -1; // Ignore non-matching files (e.g., desktop.ini)
}

int process_document(const char *file_path, char output_tokens[MAX_TOKENS][MAX_WORD_LEN]) {
    FILE *file = fopen(file_path, "r");
    if (file == NULL) {
        printf("Unable to open the file: %s\n", file_path);
        return 0;
    }

    // Skip email/newsgroup header block if present
    char line[1024];
    if (fgets(line, sizeof(line), file) != NULL) {
        if (strchr(line, ':') != NULL) {
            while (fgets(line, sizeof(line), file) != NULL) {
                if (line[0] == '\n' || (line[0] == '\r' && line[1] == '\n')) {
                    break;
                }
            }
        } else {
            rewind(file);
        }
    }

    char clean_token[MAX_WORD_LEN];
    int clean_idx = 0;
    int token_count = 0;
    int characters;

    while ((characters = fgetc(file)) != EOF) {
        if (isalnum((unsigned char)characters)) {
            if (clean_idx < MAX_WORD_LEN - 1) {
                clean_token[clean_idx++] = (char)tolower((unsigned char)characters);
            }
        } else if (clean_idx > 0) {
            clean_token[clean_idx] = '\0';
            if (!is_stopword(clean_token) && clean_idx >= 3) {
                if (token_count < MAX_TOKENS) {
                    strcpy(output_tokens[token_count++], clean_token);
                } else {
                    break;
                }
            }
            clean_idx = 0;
        }
    }

    if (clean_idx > 0 && token_count < MAX_TOKENS) {
        clean_token[clean_idx] = '\0';
        if (!is_stopword(clean_token) && clean_idx >= 3) {
            strcpy(output_tokens[token_count++], clean_token);
        }
    }

    fclose(file);
    return token_count;
}

// ==========================================
// MEMBER 2: INVERTED INDEX MODULE (Your Part)
// ==========================================
TermNode* create_term_node(const char *term) {
    TermNode *node = (TermNode*)malloc(sizeof(TermNode));
    if (!node) return NULL;
    strcpy(node->term, term);
    node->postings = NULL;
    node->next = NULL;
    return node;
}

void insert_inverted_index(TermNode **head, const char *term, int doc_id) {
    TermNode *curr = *head;
    TermNode *prev = NULL;

    while (curr != NULL && strcmp(curr->term, term) != 0) {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL) {
        curr = create_term_node(term);
        if (!curr) return;
        if (prev == NULL) {
            *head = curr;
        } else {
            prev->next = curr;
        }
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
        new_p->term_freq = 1;
        new_p->next = NULL;

        if (p_prev == NULL) {
            curr->postings = new_p;
        } else {
            p_prev->next = new_p;
        }
    } else {
        p_curr->term_freq++;
    }
}

TermNode* find_term(TermNode *head, const char *term) {
    TermNode *curr = head;
    while (curr != NULL) {
        if (strcmp(curr->term, term) == 0) return curr;
        curr = curr->next;
    }
    return NULL;
}

void save_index_to_file(TermNode *head, const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        printf("Unable to save index to %s\n", filename);
        return;
    }

    TermNode *t_curr = head;
    while (t_curr != NULL) {
        fprintf(file, "%s", t_curr->term);
        PostingNode *p_curr = t_curr->postings;
        while (p_curr != NULL) {
            fprintf(file, " %03d:%d", p_curr->doc_id, p_curr->term_freq);
            p_curr = p_curr->next;
        }
        fprintf(file, "\n");
        t_curr = t_curr->next;
    }
    fclose(file);
}

TermNode* load_index_from_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) return NULL;

    TermNode *head = NULL;
    char line[8192];

    while (fgets(line, sizeof(line), file)) {
        char *token = strtok(line, " \r\n");
        if (!token) continue;

        char term[MAX_WORD_LEN];
        strncpy(term, token, MAX_WORD_LEN - 1);
        term[MAX_WORD_LEN - 1] = '\0';

        char *posting_str = strtok(NULL, " \r\n");
        while (posting_str != NULL) {
            int doc_id, freq;
            if (sscanf(posting_str, "%d:%d", &doc_id, &freq) == 2) {
                for (int i = 0; i < freq; i++) {
                    insert_inverted_index(&head, term, doc_id);
                }
            }
            posting_str = strtok(NULL, " \r\n");
        }
    }
    fclose(file);
    return head;
}

void free_index(TermNode *head) {
    while (head != NULL) {
        TermNode *temp_t = head;
        head = head->next;

        PostingNode *p_head = temp_t->postings;
        while (p_head != NULL) {
            PostingNode *temp_p = p_head;
            p_head = p_head->next;
            free(temp_p);
        }
        free(temp_t);
    }
}

// ==========================================
// MEMBER 3: QUERY PREPROCESSING & RANKING
// ==========================================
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
            strcpy(tokens[token_count++], word);
        }
        word_len = 0;
    }
    return token_count;
}

void search_query(TermNode *index_head, const char *raw_query, int max_doc_id, int top_k, char doc_names[][MAX_PATH]) {
    if (max_doc_id <= 0) {
        printf("No documents indexed.\n");
        return;
    }

    char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int token_count = preprocess_query(raw_query, tokens);

    SearchResult *results = (SearchResult*)malloc(sizeof(SearchResult) * max_doc_id);
    if (!results) return;

    // Initialize results for 1-based doc_id (001 to max_doc_id)
    for (int i = 0; i < max_doc_id; i++) {
        results[i].doc_id = i + 1;
        results[i].score = 0.0f;
    }

    // Accumulate scores (convert 1-based doc_id to 0-based array index)
    for (int i = 0; i < token_count; i++) {
        TermNode *term_node = find_term(index_head, tokens[i]);
        if (term_node == NULL) continue;

        PostingNode *curr = term_node->postings;
        while (curr != NULL) {
            if (curr->doc_id >= 1 && curr->doc_id <= max_doc_id) {
                results[curr->doc_id - 1].score += (float)curr->term_freq;
            }
            curr = curr->next;
        }
    }

    // Bubble sort descending by score, tie-break ascending by doc_id
    for (int i = 0; i < max_doc_id - 1; i++) {
        for (int j = 0; j < max_doc_id - 1 - i; j++) {
            if (results[j].score < results[j + 1].score ||
               (results[j].score == results[j + 1].score && results[j].doc_id > results[j + 1].doc_id)) {
                SearchResult temp = results[j];
                results[j] = results[j + 1];
                results[j + 1] = temp;
            }
        }
    }

    int printed = 0;
    for (int i = 0; i < max_doc_id; i++) {
        if (printed >= top_k) break;
        if (results[i].score > 0.0f) {
            printf("Rank %d | Doc ID: %03d (%s) | Score: %.1f\n",
                   printed + 1, results[i].doc_id, doc_names[results[i].doc_id], results[i].score);
            printed++;
        }
    }

    if (printed == 0) {
        printf("No matching documents found.\n");
    }

    free(results);
}

// ==========================================
// MAIN PIPELINE (Connects Member 1 -> 2 -> 3)
// ==========================================
int main() {
    const char *folder_path = "Document";
    const char *index_file = "inverted_index.txt";
    char search_path[MAX_PATH];
    snprintf(search_path, sizeof(search_path), "%s\\*", folder_path);

    WIN32_FIND_DATA findData;
    HANDLE hfind = FindFirstFileA(search_path, &findData);
    if (hfind == INVALID_HANDLE_VALUE) {
        printf("Error: unable to open folder '%s'. Make sure the folder exists!\n", folder_path);
        return 1;
    }

    static char doc_names[MAX_DOCS + 1][MAX_PATH];
    static char cleaned_tokens[MAX_TOKENS][MAX_WORD_LEN];
    int max_doc_id = 0;
    int total_docs = 0;

    // Map each "doc_XXX.txt" file to its exact numeric ID (001, 002, ...)
    do {
        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;

        int doc_id = extract_doc_id(findData.cFileName);
        if (doc_id < 1 || doc_id > MAX_DOCS) {
            continue;
        }

        strcpy(doc_names[doc_id], findData.cFileName);
        if (doc_id > max_doc_id) max_doc_id = doc_id;
        total_docs++;
    } while (FindNextFileA(hfind, &findData) != 0);
    FindClose(hfind);

    // Try loading existing index from disk first (Member 2)
    TermNode *index_head = load_index_from_file(index_file);

    if (index_head != NULL) {
        printf("Loaded existing inverted index from '%s' (%d documents).\n", index_file, total_docs);
    } else {
        // Parse documents (Member 1) and build index (Member 2) using exact doc_id
        for (int doc_id = 1; doc_id <= max_doc_id; doc_id++) {
            if (doc_names[doc_id][0] == '\0') continue;

            char full_path[MAX_PATH];
            snprintf(full_path, sizeof(full_path), "%s\\%s", folder_path, doc_names[doc_id]);

            int total_tokens = process_document(full_path, cleaned_tokens);
            for (int i = 0; i < total_tokens; i++) {
                insert_inverted_index(&index_head, cleaned_tokens[i], doc_id);
            }
        }
        printf("Indexed %d documents successfully.\n", total_docs);
        save_index_to_file(index_head, index_file);
        printf("Saved inverted index to '%s'.\n", index_file);
    }

    // Interactive Search Loop (Member 3)
    char query[256];
    while (1) {
        printf("\nEnter search query (or type 'exit' to quit): ");
        if (!fgets(query, sizeof(query), stdin)) break;
        query[strcspn(query, "\r\n")] = '\0';

        if (strcmp(query, "exit") == 0) break;
        search_query(index_head, query, max_doc_id, 5, doc_names);
    }

    // Cleanup heap memory (Member 2)
    free_index(index_head);
    return 0;
}
