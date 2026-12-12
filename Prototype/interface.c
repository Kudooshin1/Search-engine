#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define MAX_INPUT 200
#define MAX_WORD_LEN 50


typedef struct PostingNode {
    int doc_id;
    int freq;
    struct PostingNode *next;
} PostingNode;

typedef struct TermNode {
    char *term;
    PostingNode *postings;
    struct TermNode *next;
} TermNode;


void search_query(TermNode *index_head, char *query) {
    char word[MAX_WORD_LEN];
    int word_len = 0;
    int len = strlen(query);

    printf("\n--- Search Results ---\n");

    
    for (int i = 0; i <= len; i++) {
        char ch = query[i];

        
        if (isalnum(ch)) {
            if (word_len < MAX_WORD_LEN - 1) {
                word[word_len] = tolower(ch);
                word_len++;
            }
        } 
        
        else if (word_len > 0) {
            word[word_len] = '\0'; 
            printf("Searching keyword: [%s]\n", word);

          
            PostingNode *result = NULL; 

            if (result == NULL) {
                printf("  -> Not found.\n");
            } else {
                
                while (result != NULL) {
                    printf("  -> Doc ID: %d (Freq: %d)\n", result->doc_id, result->freq);
                    result = result->next;
                }
            }

            
            word_len = 0;
        }
    }
}


int main() {
    
    TermNode *index_head = NULL; 

    int choice = 0;
    char query[MAX_INPUT];

    
    while (1) {
        printf("\n=========================\n");
        printf("   Search Engine Menu    \n");
        printf("=========================\n");
        printf("1. Search\n");
        printf("2. Exit\n");
        printf("Enter choice: ");
        
        scanf("%d", &choice);
        getchar(); 
        if (choice == 2) {
            printf("Bye!\n");
            break; 
        }

        if (choice == 1) {
            printf("Enter keywords: ");
            fgets(query, MAX_INPUT, stdin); 
            search_query(index_head, query);
        } else {
            printf("Invalid choice! Please enter 1 or 2.\n");
        }
    }

    return 0;
}
