#include "../include/search_engine.h"

//  Allocate a new vocabulary TermNode
TermNode* create_term_node(const char *term) {
    TermNode *node = (TermNode*)malloc(sizeof(TermNode));
    if (!node) return NULL;
    strcpy(node->term, term);
    node->postings = NULL;
    node->next = NULL;
    return node;
}

//  Insert a term occurrence into the Inverted Index
void insert_inverted_index(TermNode **head, const char *term, int doc_id) {
    TermNode *curr = *head;
    TermNode *prev = NULL;

    // Search for existing term
    while (curr != NULL && strcmp(curr->term, term) != 0) {
        prev = curr;
        curr = curr->next;
    }

    // Create new term node if not found
    if (curr == NULL) {
        curr = create_term_node(term);
        if (prev == NULL) *head = curr;
        else prev->next = curr;
    }

    // Search posting list for doc_id
    PostingNode *p_curr = curr->postings;
    PostingNode *p_prev = NULL;

    while (p_curr != NULL && p_curr->doc_id != doc_id) {
        p_prev = p_curr;
        p_curr = p_curr->next;
    }

    // Add new posting node or increment term frequency
    if (p_curr == NULL) {
        PostingNode *new_p = (PostingNode*)malloc(sizeof(PostingNode));
        new_p->doc_id = doc_id;
        new_p->term_freq = 1;
        new_p->next = NULL;
        if (p_prev == NULL) curr->postings = new_p;
        else p_prev->next = new_p;
    } else {
        p_curr->term_freq++;
    }
}

//  Lookup a term node in the index
TermNode* find_term(TermNode *head, const char *term) {
    TermNode *curr = head;
    while (curr != NULL) {
        if (strcmp(curr->term, term) == 0) return curr;
        curr = curr->next;
    }
    return NULL;
}

// Save Inverted Index to a persistent text file
void save_index_to_file(TermNode *head, const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        printf("[Member 2 Error] Unable to save index to %s\n", filename);
        return;
    }

    TermNode *t_curr = head;
    while (t_curr != NULL) {
        fprintf(file, "%s", t_curr->term);
        PostingNode *p_curr = t_curr->postings;
        while (p_curr != NULL) {
            fprintf(file, " %d:%d", p_curr->doc_id, p_curr->term_freq);
            p_curr = p_curr->next;
        }
        fprintf(file, "\n");
        t_curr = t_curr->next;
    }
    fclose(file);
}

//  Reload Inverted Index directly from saved file
TermNode* load_index_from_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) return NULL;

    TermNode *head = NULL;
    char line[4096];

    while (fgets(line, sizeof(line), file)) {
        char *token = strtok(line, " \n");
        if (!token) continue;
        char term[MAX_WORD_LEN];
        strcpy(term, token);

        char *posting_str = strtok(NULL, " \n");
        while (posting_str != NULL) {
            int doc_id, freq;
            if (sscanf(posting_str, "%d:%d", &doc_id, &freq) == 2) {
                for (int i = 0; i < freq; i++) {
                    insert_inverted_index(&head, term, doc_id);
                }
            }
            posting_str = strtok(NULL, " \n");
        }
    }
    fclose(file);
    return head;
}

//  Free all dynamically allocated memory to prevent leaks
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
