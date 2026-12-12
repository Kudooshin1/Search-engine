#define _CRT_SECURE_NO_WARNINGS // Turn off MSVC security warnings for standard string/I/O functions
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <time.h>
#include <math.h>
#include <windows.h>

#define STRCASECMP _stricmp      // Compare text ignoring uppercase/lowercase (Windows version)
#define MAX_WORD_LEN 100         
#define MAX_TOKENS 5000          // Max tokens extracted from a single document
#define MAX_QUERY_TOKENS 32      // Maximum number of tokens stored from a query
#define MAX_DOCUMENTS 2000       // Max number of .txt files we can save
#define MAX_DOCS MAX_DOCUMENTS
#define MAX_INPUT 256            // Max length of user query input buffer

// ============================================================================
// SHARED DATA STRUCTURES
// ============================================================================

// Stores which document (doc_id) a word appears in and how many times (term_freq)
typedef struct PostingNode {
    int doc_id;
    int term_freq;
    struct PostingNode *next; // Pointer to the next document that has this word
} PostingNode;

// Stores one unique word and a linked list of documents where it appears
typedef struct TermNode {
    char term[MAX_WORD_LEN];
    PostingNode *postings; // List of documents containing this word
    struct TermNode *next; // Pointer to the next word in the index
} TermNode;

// Stores a document's ID and calculated TF-IDF score for ranking
typedef struct {
    int doc_id;
    float score;
} SearchResult;

// Stores the latest search & benchmark results for report.txt export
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
// GLOBAL ENGINE STATE (Connects all 7 modules with interface2.c menu handlers)
// ============================================================================
static char g_doc_names[MAX_DOCUMENTS + 1][MAX_PATH]; // Maps doc_id (1..max_doc_id) -> file path
static int g_doc_lengths[MAX_DOCUMENTS + 1];          // Stores total valid token count per doc for TF normalization
static char g_doc_tokens[MAX_TOKENS][MAX_WORD_LEN];   // Reusable buffer for tokenizing documents
static SearchResult g_results[MAX_DOCUMENTS];         // Stores ranked search results for the active query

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

// Search inside a folder (and any subfolders) to collect all .txt file paths
void traverse_directory(const char *base_path, char doc_names[][MAX_PATH], int *max_doc_id, int *total_docs) {
    char search_path[MAX_PATH * 2];
    // Build pattern path like for example "C:\folder\*" to match everything inside the folder
    int written = snprintf(search_path, sizeof(search_path), "%s\\*", base_path);
    if (written < 0 || written >= (int)sizeof(search_path)) return;

    WIN32_FIND_DATA findData;
    // Start searching for the first item in the folder
    HANDLE hfind = FindFirstFileA(search_path, &findData);
    if (hfind == INVALID_HANDLE_VALUE) return; // error handling, skip if file cannot be opened

    do {
        // skip current folder(".") and parent folder ("..")
        if (strcmp(findData.cFileName, ".") == 0 || strcmp(findData.cFileName, "..") == 0) {
            continue;
        }
        // Combine the folder path and item name into a full path
        char full_path[MAX_PATH * 2];
        int path_written = snprintf(full_path, sizeof(full_path), "%s\\%s", base_path, findData.cFileName);
        if (path_written < 0 || path_written >= (int)sizeof(full_path)) continue;

        // If this item is a subfolder, call this same function inside it (recursion)
        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            traverse_directory(full_path, doc_names, max_doc_id, total_docs);
        } else {
            // if it not a subfolder then check if it ends with ".txt"
            int len = (int)strlen(findData.cFileName);
            if (len > 4 && STRCASECMP(findData.cFileName + len - 4, ".txt") == 0) {
                // Save the file path if not reach the limit yet
                if (*total_docs < MAX_DOCUMENTS) {
                    (*total_docs)++;
                    int current_id = *total_docs;
                    strncpy(doc_names[current_id], full_path, MAX_PATH - 1);
                    doc_names[current_id][MAX_PATH - 1] = '\0';
                    if (current_id > *max_doc_id) *max_doc_id = current_id;
                }
            }
        }
    } while (FindNextFileA(hfind, &findData) != 0); // Keep going until no more left

    FindClose(hfind);
}

// ============================================================================
// [MODULE 4 - PART A] STOPWORD HELPER (Query_normalization_and_preprocessing (1).c)
// ============================================================================

// Returns true if word matches a stopword
bool is_stopword(const char *word) {
    const char *stopwords[] = {
        "the", "and", "for", "with", "that", "this", "from", "are", "was", "were"
    };
    int count = (int)(sizeof(stopwords) / sizeof(stopwords[0]));
    // Loop through the list and compare with word
    for (int i = 0; i < count; i++) {
        if (strcmp(word, stopwords[i]) == 0) {
            return true;
        }
    }
    return false;
}

// ============================================================================
// [MODULE 2] DOCUMENT TOKENIZATION
// ============================================================================

// Reads a .txt file, skips leading "Key: Value" email headers, and extracts clean tokens
int process_document(const char *filepath, char output_tokens[MAX_TOKENS][MAX_WORD_LEN]) {
    FILE *file = fopen(filepath, "r");
    if (!file) return 0; // Return 0 if file cannot be opened

    // Skip leading "Key: Value" header lines if followed by a blank line
    char line_buf[1024];
    long after_header_pos = ftell(file);
    int found_blank = 0;

    while (fgets(line_buf, sizeof(line_buf), file) != NULL) {
        if (line_buf[0] == '\n' || line_buf[0] == '\r') {
            found_blank = 1; // Reached the blank line separating headers from body
            break;
        }
        if (strchr(line_buf, ':') == NULL) {
            fseek(file, after_header_pos, SEEK_SET); // Not a header block; rewind to read from start
            break;
        }
        after_header_pos = ftell(file);
    }
    if (!found_blank && ftell(file) > 0) {
        rewind(file); // Rewind if every line contained ':' so body text is not lost
    }

    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int ch;

    // Read file character by character to build lowercase alphanumeric tokens
    while ((ch = fgetc(file)) != EOF) {
        if (isalnum((unsigned char)ch)) {
            if (word_len < MAX_WORD_LEN - 1) {
                word[word_len++] = (char)tolower((unsigned char)ch);
            }
        } else if (word_len > 0) {
            word[word_len] = '\0';
            // Keep tokens with 3+ characters that are not stopwords
            if (word_len >= 3 && !is_stopword(word) && token_count < MAX_TOKENS) {
                strcpy(output_tokens[token_count++], word);
            }
            word_len = 0; // Reset for next token
        }
    }
    // Flush final token if file did not end with whitespace/punctuation
    if (word_len > 0 && token_count < MAX_TOKENS) {
        word[word_len] = '\0';
        if (word_len >= 3 && !is_stopword(word)) {
            strcpy(output_tokens[token_count++], word);
        }
    }

    fclose(file);
    return token_count; // Return total valid tokens extracted
}

// ============================================================================
// [MODULE 3] INVERTED INDEX, SAVE & LOAD (Save_and_load.c)
// ============================================================================

// Create and initialize a new word node in memory
TermNode* create_term_node(const char *term) {
    TermNode *node = (TermNode*)malloc(sizeof(TermNode));
    if (!node) return NULL; // Stop if out of memory
    strncpy(node->term, term, MAX_WORD_LEN - 1);
    node->term[MAX_WORD_LEN - 1] = '\0'; // Make sure the word ends with '\0'
    node->postings = NULL;
    node->next = NULL;
    return node;
}

// Look up a specific term in the linked list and return its TermNode pointer (or NULL)
TermNode* find_term(TermNode *head, const char *term) {
    while (head != NULL) {
        if (strcmp(head->term, term) == 0) return head;
        head = head->next;
    }
    return NULL;
}

// Add a word + document ID + count into the inverted index
void insert_inverted_index_freq(TermNode **head, const char *term, int doc_id, int freq) {
    if (freq <= 0) return; // ignore invalid or zero counts

    // Search the word list to see if term already exists
    TermNode *curr = *head;
    TermNode *prev = NULL;
    while (curr != NULL && strcmp(curr->term, term) != 0) {
        prev = curr;
        curr = curr->next;
    }

    // If the word isn't in the list yet, create it and put at the end
    if (curr == NULL) {
        curr = create_term_node(term);
        if (!curr) return;
        if (prev == NULL) {
            *head = curr; // First word in the index
        } else {
            prev->next = curr;
        }
    }

    // Search this word's document list to see if doc_id is already there
    PostingNode *p_curr = curr->postings;
    PostingNode *p_prev = NULL;
    while (p_curr != NULL && p_curr->doc_id != doc_id) {
        p_prev = p_curr;
        p_curr = p_curr->next;
    }

    // If this document isn't listed yet, create a new posting node; otherwise just increment the count
    if (p_curr == NULL) {
        PostingNode *new_p = (PostingNode*)malloc(sizeof(PostingNode));
        if (!new_p) return;
        new_p->doc_id = doc_id;
        new_p->term_freq = freq;
        new_p->next = NULL;

        if (p_prev == NULL) {
            curr->postings = new_p; // First document for this word
        } else {
            p_prev->next = new_p;
        }
    } else {
        p_curr->term_freq += freq; // Add to existing count in this document
    }
}

// Change a folder name into a safe filename like "inverted_index_bbc_sport.txt"
void build_index_filename(const char *folder_path, char *out_name, size_t out_size) {
    char safe_tag[128];
    size_t idx = 0;

    // Keep letters/numbers (lowercase) and turn other characters into single '_'
    for (size_t i = 0; folder_path[i] != '\0' && idx < sizeof(safe_tag) - 1; i++) {
        char c = folder_path[i];
        if (isalnum((unsigned char)c)) {
            safe_tag[idx++] = (char)tolower((unsigned char)c);
        } else if (idx > 0 && safe_tag[idx - 1] != '_') {
            safe_tag[idx++] = '_';
        }
    }

    // Remove '_' characters and use "default" if nothing is left
    while (idx > 0 && safe_tag[idx - 1] == '_') idx--;
    if (idx == 0) {
        strcpy(safe_tag, "default");
        idx = 7;
    }
    safe_tag[idx] = '\0';

    snprintf(out_name, out_size, "inverted_index_%s.txt", safe_tag);
}

// Read a single line of any length from a file using a growing buffer
char* read_line_dynamic(FILE *file) {
    size_t cap = 4096;
    size_t len = 0;
    char *buf = (char*)malloc(cap);
    if (!buf) return NULL;

    int ch;
    while ((ch = fgetc(file)) != EOF) {
        // Double buffer size if we are about to run out of space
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
        if (ch == '\n') break; // Stop at end of line
    }

    // Nothing read before reaching end of file
    if (len == 0 && ch == EOF) {
        free(buf);
        return NULL;
    }

    buf[len] = '\0';
    return buf;
}

// Write the entire inverted index to a text file
void save_index_to_file(TermNode *head, const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        printf("[Error] Failed to save index to '%s'.\n", filename);
        return;
    }

    // Print each word followed by "doc_id:freq" pairs on one line
    for (TermNode *t_curr = head; t_curr != NULL; t_curr = t_curr->next) {
        fprintf(file, "%s", t_curr->term);
        for (PostingNode *p_curr = t_curr->postings; p_curr != NULL; p_curr = p_curr->next) {
            fprintf(file, " %d:%d", p_curr->doc_id, p_curr->term_freq);
        }
        fprintf(file, "\n");
    }
    fclose(file);
}

// Read a saved index file back into memory as a linked list
TermNode* load_index_from_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) return NULL; // File doesn't exist or can't be opened

    TermNode *head = NULL;
    char *line = NULL;

    // Read line by line until end of file
    while ((line = read_line_dynamic(file)) != NULL) {
        char *token = strtok(line, " \t\r\n"); // First item on the line is the word
        if (!token) {
            free(line);
            line = NULL;
            continue; // Skip blank lines
        }

        char term[MAX_WORD_LEN];
        strncpy(term, token, MAX_WORD_LEN - 1);
        term[MAX_WORD_LEN - 1] = '\0';

        // Read each "doc_id:freq" part after the word
        char *posting_str = strtok(NULL, " \t\r\n");
        while (posting_str != NULL) {
            int doc_id, freq;
            if (sscanf(posting_str, "%d:%d", &doc_id, &freq) == 2 && freq > 0) {
                insert_inverted_index_freq(&head, term, doc_id, freq);
            }
            posting_str = strtok(NULL, " \t\r\n");
        }
        free(line); // Free the line buffer before reading the next line
        line = NULL;
    }

    fclose(file);
    return head;
}

// ============================================================================
// [MODULE 4 - PART B] QUERY NORMALIZATION (Query_normalization_and_preprocessing (1).c)
// ============================================================================

// Break the sentence into clean, lowercase words
int preprocess_query(const char *raw_query, char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN]) {
    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int query_len = (int)strlen(raw_query);

    // Go through every character to finish the last word
    for (int i = 0; i <= query_len; i++) {
        char c = raw_query[i];

        // If it's a letter or number, make it lowercase and add it to the current word
        if (isalnum((unsigned char)c) && word_len < MAX_WORD_LEN - 1) {
            word[word_len++] = (char)tolower((unsigned char)c);
            continue;
        }

        // Skip spaces or symbols if we haven't started a word yet
        if (word_len == 0) continue;

        // Finish the word and save it if it's 3+ letters, not a stopword, and we have space
        word[word_len] = '\0';
        if (word_len >= 3 && !is_stopword(word) && token_count < MAX_QUERY_TOKENS) {
            // Skip duplicate query terms so repeated words do not inflate TF-IDF scores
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
        word_len = 0; // Reset for the next word
    }

    return token_count; // Return valid words we found
}

// ============================================================================
// [MODULE 5] RELEVANCE RANKING & TOP-K SORTING (Relevance Ranking & Top-K Sorting.c)
// ============================================================================

// Counts document frequency(df) for a given term by traversing its posting list and checking against valid document slots
int count_doc_freq(const TermNode *term_node, int max_doc_id, char doc_names[][MAX_PATH]) {
    if (!term_node) return 0; // Return 0 if the term does not exist in the index

    int df = 0; // document frequency counter
    PostingNode *curr = term_node->postings; // Start at the head of the term's posting list

    while (curr != NULL) { // Traverse the linked list of postings for this term
        // Only count documents that are within valid ID range and have a non-empty name (i.e., they exist)
        if (curr->doc_id >= 1 && curr->doc_id <= max_doc_id && doc_names[curr->doc_id][0] != '\0') {
            df++; // Increment document frequency
        }
        curr = curr->next; // Move to the next document in the posting list
    }
    return df;
}

// Computes the Inverse Document Frequency (IDF) for a term based on total documents and document frequency
float compute_idf(int total_docs, int doc_freq) {
    if (total_docs <= 0 || doc_freq <= 0) return 0.0f; // Return 0 if invalid inputs are provided to avoid division by zero or log of zero
    // IDF formula: log10(total_docs / doc_freq) + 1.0 to ensure positive weighting
    return (float)(log10((double)total_docs / (double)doc_freq) + 1.0);
}

// Compares two SearchResult entries for sorting: first by descending score, then by ascending document ID
int compare_search_results(const void *a, const void *b) {
    const SearchResult *ra = (const SearchResult *)a; // Cast to SearchResult pointer for the first argument
    const SearchResult *rb = (const SearchResult *)b; // Cast to SearchResult pointer for the second argument

    // Primary comparison: higher TF-IDF score comes first (descending order)
    if (ra->score < rb->score) return 1;
    if (ra->score > rb->score) return -1;

    // Secondary comparison: if scores are equal, sort by ascending document ID
    if (ra->doc_id > rb->doc_id) return 1;
    if (ra->doc_id < rb->doc_id) return -1;

    return 0; // If both score and doc_id are equal, they are considered equivalent for sorting purposes
}

// Searches the inverted index for documents matching the query and ranks them by TF-IDF score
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

    // Preprocess the raw query into normalized tokens
    *out_token_count = preprocess_query(raw_query, tokens);
    for (int i = 0; i < *out_token_count; i++) {
        TermNode *term_node = find_term(index_head, tokens[i]); // Look up the term in the inverted index
        if (term_node == NULL) continue; // Skip if the term is not found in the index

        int df = count_doc_freq(term_node, max_doc_id, doc_names); // Count how many documents contain this term
        if (df <= 0) continue; // Skip if the term does not appear in any valid documents
        float idf = compute_idf(total_docs, df); // Compute the Inverse Document Frequency for this term
        if (idf <= 0.0f) continue;

        // Iterate through the posting list for this term and accumulate TF-IDF scores for each document
        PostingNode *curr = term_node->postings;
        while (curr != NULL) {
            if (curr->doc_id >= 1 && curr->doc_id <= max_doc_id && doc_names[curr->doc_id][0] != '\0') {
                // Determine the length of the document for normalization; use 1 if doc_lengths is NULL or invalid
                int d_len = (doc_lengths && doc_lengths[curr->doc_id] > 0) ? doc_lengths[curr->doc_id] : 1;

                // Compute normalized term frequency (TF) for the current document and term
                float norm_tf = ((float)curr->term_freq * 100.0f) / (float)d_len;

                // Accumulate the TF-IDF score for this document in the results array
                results[curr->doc_id - 1].score += norm_tf * idf;
            }
            curr = curr->next; // Move to next posting node
        }
    }

    // Sort the results array by descending score and ascending document ID for ranking
    qsort(results, (size_t)max_doc_id, sizeof(SearchResult), compare_search_results);

    // Count how many documents have a non-zero score (i.e., matched the query) and return that count
    int matches = 0;
    for (int i = 0; i < max_doc_id; i++) {
        if (results[i].score > 0.0f) matches++;
    }
    return matches; // Return the total number of matching documents found in the inverted index search
}

// ============================================================================
// [MODULE 6] BENCHMARKING (Benchmarking.c)
// ============================================================================

// This file contains benchmarking functions to compare the performance of the Inverted Index search against a naive Linear Scan approach. It measures execution time for both methods and calculates the speedup factor.
int linear_scan_count_matches(const char *raw_query, int max_doc_id, char doc_names[][MAX_PATH]) {
    char q_tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int q_count = preprocess_query(raw_query, q_tokens); // Tokenize and normalize the raw query into individual terms
    if (q_count == 0) return 0; // Return 0 if no valid query terms remain after preprocessing

    static char doc_tokens[MAX_TOKENS][MAX_WORD_LEN]; // Static buffer to hold tokens from one document at a time
    int matching_docs = 0; // Counter for documents that contain at least one query term

    // Sequentially scan every document from ID 1 to max_doc_id
    for (int d = 1; d <= max_doc_id; d++) {
        if (doc_names[d][0] == '\0') continue; // Skip empty document slots

        // Re-open the raw .txt file from disk and tokenize its contents from scratch
        int t_count = process_document(doc_names[d], doc_tokens);
        bool matched_any = false;

        // Compare every token in the document against every query token
        for (int i = 0; i < t_count && !matched_any; i++) {
            for (int q = 0; q < q_count; q++) {
                if (strcmp(doc_tokens[i], q_tokens[q]) == 0) {
                    matched_any = true; // Stop scanning this file as soon as one match is found
                    break;
                }
            }
        }
        if (matched_any) matching_docs++; // Increment match count if document matched
    }
    return matching_docs; // Return total matching documents found via linear scan
}

// ============================================================================
// [MODULE 7] MEMORY CLEANUP, STATISTICS, PREVIEW & REPORT
// (Interactive Menu, Statistics, Document Preview, Report & Cleanup .c)
// ============================================================================

// Free all TermNode and PostingNode memory
void free_index(TermNode **head) {
    if (head == NULL || *head == NULL) {
        return;
    }

    TermNode *curr_term = *head;
    while (curr_term != NULL) {
        // Free the posting linked list inside this term first
        PostingNode *curr_post = curr_term->postings;
        while (curr_post != NULL) {
            PostingNode *next_post = curr_post->next;
            free(curr_post);
            curr_post = next_post;
        }

        // Then free the term node itself
        TermNode *next_term = curr_term->next;
        free(curr_term);
        curr_term = next_term;
    }

    *head = NULL;
}

// Reset the last search report back to empty
void reset_report(LastSearchReport *report) {
    if (report == NULL) {
        return;
    }

    report->has_result = false;
    report->query[0] = '\0';
    report->top_k = 0;
    report->count = 0;
    report->index_ms = 0.0;
    report->linear_ms = 0.0;
}

// Clean up index memory and reset the saved report together
void cleanup_system(TermNode **index_head, LastSearchReport *report) {
    free_index(index_head);
    reset_report(report);
}

// Validate doc_id input and print up to the first 30 lines of the file
void view_document(int max_doc_id, char doc_names[][MAX_PATH]) {
    char input[64];
    printf("\nEnter Document ID to view (1 to %d): ", max_doc_id);
    if (fgets(input, sizeof(input), stdin) == NULL) {
        printf("[Error] Failed to read input.\n");
        return;
    }

    // Check if the document ID is valid and exists
    int doc_id = atoi(input);
    if (doc_id < 1 || doc_id > max_doc_id || doc_names[doc_id][0] == '\0') {
        printf("[Error] Invalid Document ID or document does not exist.\n");
        return;
    }

    FILE *file = fopen(doc_names[doc_id], "r");
    if (file == NULL) {
        printf("[Error] Cannot open file: %s\n", doc_names[doc_id]);
        return;
    }

    printf("\n=========================================\n");
    printf(" Viewing Document: %s (ID: %03d)\n", doc_names[doc_id], doc_id);
    printf("=========================================\n");

    // Print up to 30 lines for preview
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
    printf("\n=========================================\n");
}

// Count unique terms and postings, then display index statistics
void show_comprehensive_statistics(TermNode *index_head, int total_docs, long long total_tokens) {
    int unique_terms = 0;
    long long total_postings = 0;

    // Walk through every term and its posting list
    TermNode *curr_term = index_head;
    while (curr_term != NULL) {
        unique_terms++;
        PostingNode *curr_post = curr_term->postings;
        while (curr_post != NULL) {
            total_postings++;
            curr_post = curr_post->next;
        }
        curr_term = curr_term->next;
    }

    printf("\n=========================================\n");
    printf("        COMPREHENSIVE STATISTICS         \n");
    printf("=========================================\n");
    printf("Active Folder   : %s\n", g_folder_path);
    printf("Total Documents : %d\n", total_docs);
    printf("Total Tokens    : %lld\n", total_tokens);
    printf("Unique Terms    : %d\n", unique_terms);
    printf("Total Postings  : %lld\n", total_postings);
    printf("=========================================\n");
}

// Save index statistics and the latest search results to report.txt
void save_report_to_file(
    const char *report_file,
    TermNode *index_head,
    int total_docs,
    long long total_tokens,
    char doc_names[][MAX_PATH],
    const LastSearchReport *report
) {
    FILE *file = fopen(report_file, "w");
    if (file == NULL) {
        printf("[Error] Unable to create report file '%s'.\n", report_file);
        return;
    }

    // Count unique terms and total postings
    int unique_terms = 0;
    long long total_postings = 0;
    for (TermNode *t = index_head; t != NULL; t = t->next) {
        unique_terms++;
        for (PostingNode *p = t->postings; p != NULL; p = p->next) {
            total_postings++;
        }
    }

    // Write summary statistics
    fprintf(file, "=== SEARCH ENGINE REPORT ===\n");
    fprintf(file, "Folder Path     : %s\n", g_folder_path);
    fprintf(file, "Total Documents : %d\n", total_docs);
    fprintf(file, "Total Tokens    : %lld\n", total_tokens);
    fprintf(file, "Unique Terms    : %d\n", unique_terms);
    fprintf(file, "Total Postings  : %lld\n\n", total_postings);

    // Stop early if no search has been performed yet
    if (report == NULL || !report->has_result) {
        fprintf(file, "Last Query      : (No search performed yet)\n");
        fclose(file);
        printf("[Success] Report saved to '%s'.\n", report_file);
        return;
    }

    // Write the ranked results and benchmark timings from the last search
    fprintf(file, "Last Query      : \"%s\" (Top %d)\n", report->query, report->top_k);
    fprintf(file, "Index Latency   : %.4f ms\n", report->index_ms);
    fprintf(file, "Linear Latency  : %.4f ms\n", report->linear_ms);
    if (report->index_ms > 0.0001) {
        fprintf(file, "Speedup Factor  : %.2fx\n", report->linear_ms / report->index_ms);
    }
    fprintf(file, "Rank | Doc ID | TF-IDF Score | File Path\n");
    fprintf(file, "------------------------------------------------\n");
    for (int i = 0; i < report->count; i++) {
        int id = report->items[i].doc_id;
        fprintf(file, "%-4d | %06d | %-12.4f | %s\n",
                i + 1, id, report->items[i].score, doc_names[id]);
    }

    fclose(file);
    printf("[Success] Report saved to '%s'.\n", report_file);
}

// ============================================================================
// FOLDER LOADER HELPER (Connects Module 1, Module 2, Module 3, and Module 7)
// ============================================================================
bool load_or_build_folder(const char *folder_path, bool force_rebuild) {
    char clean_folder[MAX_PATH];
    strncpy(clean_folder, folder_path, MAX_PATH - 1);
    clean_folder[MAX_PATH - 1] = '\0';

    // Strip trailing slashes ('\' or '/') from folder path
    size_t path_len = strlen(clean_folder);
    while (path_len > 1 && (clean_folder[path_len - 1] == '\\' || clean_folder[path_len - 1] == '/')) {
        clean_folder[--path_len] = '\0';
    }

    // Recursively collect all .txt files into temporary buffer first
    int new_total = 0, new_max = 0;
    static char temp_names[MAX_DOCUMENTS + 1][MAX_PATH];
    memset(temp_names, 0, sizeof(temp_names));

    traverse_directory(clean_folder, temp_names, &new_max, &new_total);
    if (new_total == 0) {
        printf("[Error] No .txt files found in '%s' or folder cannot be accessed.\n", clean_folder);
        return false;
    }

    // Free old index and update active folder state
    cleanup_system(&g_index_head, &g_last_report);
    strcpy(g_folder_path, clean_folder);
    memcpy(g_doc_names, temp_names, sizeof(g_doc_names));
    memset(g_doc_lengths, 0, sizeof(g_doc_lengths));
    g_total_docs = new_total;
    g_max_doc_id = new_max;
    g_total_tokens = 0;

    build_index_filename(g_folder_path, g_index_file, sizeof(g_index_file));

    // Try loading saved index from disk unless user explicitly chose Rebuild
    if (!force_rebuild) {
        g_index_head = load_index_from_file(g_index_file);
    }

    if (g_index_head != NULL) {
        // Recompute total tokens and per-document lengths from the loaded index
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
        // Build index from scratch by tokenizing every collected .txt document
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
// [INTERFACE] MENU HANDLERS & MAIN LOOP (interface2.c)
// ============================================================================

// Read a line of text and remove the newline at the end
void read_line(char *buffer, int size) {
    if (fgets(buffer, size, stdin) != NULL) {
        if (strchr(buffer, '\n') == NULL) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF); // Flush extra input beyond buffer size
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

    // Check for empty input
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

    // Display Top-K ranked TF-IDF results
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

    // Print performance comparison between Inverted Index and Linear Scan
    printf("\n--- Performance Comparison ---\n");
    printf("Inverted Index Time : %.4f ms (%d matching docs)\n", time_idx, matches);
    printf("Linear Scan Time    : %.4f ms (%d matching docs)\n", time_lin, linear_matches);
    if (time_idx > 0.0001) {
        printf("Speedup Factor      : %.2fx faster\n", time_lin / time_idx);
    }
}

// 2. Display total documents, unique terms and tokens
void handle_show_statistics(void) {
    show_comprehensive_statistics(g_index_head, g_total_docs, g_total_tokens);
}

// 3. Display the full text of a document by its id
void handle_view_document(void) {
    view_document(g_max_doc_id, g_doc_names);
}

// 4. Save summary statistics or results to report.txt
void handle_save_report(void) {
    save_report_to_file("report.txt", g_index_head, g_total_docs, g_total_tokens, g_doc_names, &g_last_report);
}

// 5. Clear old index and rebuild from a given folder
void handle_rebuild_index(void) {
    char folder_path[MAX_PATH];
    printf("\nEnter folder path to index (press Enter for '%s'): ", g_folder_path);
    read_line(folder_path, sizeof(folder_path));

    if (strlen(folder_path) == 0) {
        strcpy(folder_path, g_folder_path);
    }

    printf("Rebuilding index from '%s'...\n", folder_path);
    load_or_build_folder(folder_path, true);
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

    // Load the default or user-specified folder index on startup
    char startup_folder[MAX_PATH];
    printf("Enter document folder path (press Enter for 'Document'): ");
    read_line(startup_folder, sizeof(startup_folder));
    if (strlen(startup_folder) == 0) {
        strcpy(startup_folder, "Document");
    }

    load_or_build_folder(startup_folder, false);
    run_menu();
    return 0;
}
