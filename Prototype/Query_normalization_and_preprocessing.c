#define _CRT_SECURE_NO_WARNINGS //Disable MSVC security warnings for standard string/I/O functions
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_WORD_LEN 100 //maximum length of a single token including '\0'
#define MAX_QUERY_TOKENS 32 //Maximum number of tokens stored from a query

//Returns 1 if word matches a stopword
int is_stopword(const char *word) {
    const char *stopwords[] = {
        "the", "and", "for", "with", "that", "this", "from", "are", "was", "were"
    };
    int count = (int)(sizeof(stopwords) / sizeof(stopwords[0]));
    //Loop through the list and compare with word
    for (int i = 0; i < count; i++) {
        if (strcmp(word, stopwords[i]) == 0) {
            return 1;
        }
    }
    return 0;
}
// Break the sentence into clean, lowercase words
int preprocess_query(const char *raw_query, char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN]) {
    char word[MAX_WORD_LEN];
    int word_len = 0;
    int token_count = 0;
    int query_len = (int)strlen(raw_query);
    // Go through every character to finish the last word)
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
            strcpy(tokens[token_count++], word);
        }
        word_len = 0; // Reset for the next word
    }

    return token_count; // Return valid words we found
}

int main() {
    char raw_query[256];
    char tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];

    printf("Enter searching query: ");
    if (fgets(raw_query, sizeof(raw_query), stdin) == NULL) {
        return 1;
    }
    raw_query[strcspn(raw_query, "\r\n")] = '\0';

    int count = preprocess_query(raw_query, tokens);

    printf("Total valid token: %d\n", count);
    for (int i = 0; i < count; i++) {
        printf("[%d] %s\n", i, tokens[i]);
    }

    return 0;
}