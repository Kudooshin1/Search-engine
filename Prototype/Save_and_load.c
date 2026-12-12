#define _CRT_SECURE_NO_WARNINGS // Turn off the compiler warnings 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_WORD_LEN 100 // Max letters in one term/word

// Stores which document (doc_id) a word appears in and how many times (term_freq)
typedef struct PostingNode {
    int doc_id;
    int term_freq;
    struct PostingNode *next; // Pointer to the next document for that has this word
} PostingNode;

// Stores one unique word and a linked list of documents where it appears
typedef struct TermNode {
    char term[MAX_WORD_LEN];
    PostingNode *postings; // List of documents containing this word
    struct TermNode *next; // Pointer to the next word in the index
} TermNode;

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

// Print the inverted index in a readable format
void print_index(TermNode *head) {
    for (TermNode *t = head; t != NULL; t = t->next) {
        printf("- %s:", t->term);
        for (PostingNode *p = t->postings; p != NULL; p = p->next) {
            printf(" [doc %d: %dx]", p->doc_id, p->term_freq);
        }
        printf("\n");
    }
}

// Free all dynamically allocated memory (postings first, then term nodes)
void free_index(TermNode **head) {
    TermNode *curr = *head;
    while (curr != NULL) {
        TermNode *next_t = curr->next;
        PostingNode *p = curr->postings;
        while (p != NULL) {
            PostingNode *next_p = p->next;
            free(p);
            p = next_p;
        }
        free(curr);
        curr = next_t;
    }
    *head = NULL; // Reset head pointer to avoid dangling pointers
}

int main() {
    // Build output filename from folder name "bbc-sport"
    char filename[260];
    build_index_filename("bbc-sport", filename, sizeof(filename));
    printf("Index's name: %s\n", filename);

    // Create sample index data in memory
    TermNode *sample_head = NULL;
    insert_inverted_index_freq(&sample_head, "cat", 1, 3);
    insert_inverted_index_freq(&sample_head, "cat", 4, 1);
    insert_inverted_index_freq(&sample_head, "dog", 2, 2);

    // Save to file and free the original memory
    save_index_to_file(sample_head, filename);
    printf("Index successfully save in '%s'.\n\n", filename);
    free_index(&sample_head);

    // Reload from file, print it out, and clean up memory
    TermNode *loaded_head = load_index_from_file(filename);
    printf("Fill index after reloaded:\n");
    print_index(loaded_head);

    free_index(&loaded_head);
    return 0;
}