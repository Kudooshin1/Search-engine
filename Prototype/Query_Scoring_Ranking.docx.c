#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

#define MAX_WORD_LEN 100
#define MAX_QUERY_TOKENS 20
#define MAX_DOCS 100

 //declare struct 
typedef struct PostingNode {
    int doc_id;
    int term_freq;
    struct PostingNode *next_posting;
} PostingNode;
//for example p1={0,2,&p2}

typedef struct TermNode {
    char term[MAX_WORD_LEN];
    PostingNode *postings_head;
    struct TermNode *next_term;
} TermNode;

typedef struct {
    int doc_id;
    float score;
} SearchResult;

//use teammates‘function
const char *STOPWORDS[] = {"the", "is", "at", "and", "a", "of", "in", "to"};

bool is_stopword(const char *token) {
    for (int i = 0; i < 8; i++) {
        if (strcmp(token, STOPWORDS[i]) == 0) return true;
    }
    return false;
}

TermNode *find_term(TermNode *index_head, const char *term) {
    while (index_head != NULL) {
        if (strcmp(index_head->term, term) == 0) return index_head;
        index_head = index_head->next_term;
    }
    return NULL;
}



int preprocess_query(const char *raw_query, char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN]) {
    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int query_len = strlen(raw_query);
 // for example " the apple!"

    for (int i = 0; i <= query_len; i++) {
        char c = raw_query[i];

        if (isalnum((unsigned char)c) && word_len < MAX_WORD_LEN - 1) {
            word[word_len] = (char)tolower((unsigned char)c);
            word_len++;
            continue;
        }
// "isalnum" check whether word or number.
        if (word_len == 0) {
            continue;
        }

        word[word_len] = '\0';

        if (word_len >= 3 && !is_stopword(word) && token_count < MAX_QUERY_TOKENS) {
            strcpy(tokens[token_count], word);
            token_count++;
        }

        word_len = 0;
    }

    return token_count;
}


void search_query(TermNode *index_head, const char *raw_query, int total_docs, int top_k) {
    char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int token_count = preprocess_query(raw_query, tokens);

    // inisilize all the articles to zero
    SearchResult results[MAX_DOCS];
    for (int i = 0; i < total_docs; i++) {
        results[i].doc_id = i;
        results[i].score = 0.0f;
    }

    // find and accumulate the marks
    for (int i = 0; i < token_count; i++) {
        TermNode *term_node = find_term(index_head, tokens[i]);
        if (term_node == NULL) continue;

        PostingNode *curr = term_node->postings_head;
        while (curr != NULL) {
            if (curr->doc_id >= 0 && curr->doc_id < total_docs) {
                results[curr->doc_id].score += (float)curr->term_freq;
            }
            curr = curr->next_posting;
        }
    }

    // bubble sort
    for (int i = 0; i < total_docs - 1; i++) {
        for (int j = 0; j < total_docs - 1 - i; j++) {
            if (results[j].score < results[j + 1].score ||
               (results[j].score == results[j + 1].score && results[j].doc_id > results[j + 1].doc_id)) {
                SearchResult temp = results[j];
                results[j] = results[j + 1];
                results[j + 1] = temp;
            }
        }
    }

    
    int printed = 0;
    for (int i = 0; i < total_docs; i++) {
        if (printed >= top_k) break;

        if (results[i].score > 0.0f) {
            printf("Doc ID: %d, Score: %.1f\n", results[i].doc_id, results[i].score);
            printed++;
        }
    }

    if (printed == 0) {
        printf("No matching documents found.\n");
    }
}

 //test the code with the assuming data
int main() {
    //  for example "apple"
    PostingNode p2 = {2, 3, NULL};
    PostingNode p1 = {0, 2, &p2};
    TermNode t1 = {"apple", &p1, NULL};

    printf("Searching for: \"The Apple!\"\n");
    search_query(&t1, "The Apple!", 3, 5);

    return 0;
}
