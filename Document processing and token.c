#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <windows.h>

#define MAX_WORD_LEN 100
#define MAX_TOKENS 1000

const char *STOPWORDS[]= {"the", "is", "at", "and", "a", "of", "in", "to"};
const int STOPWORDS_COUNT=8;

bool is_stopword(const char *token){
    for (int i=0; i<STOPWORDS_COUNT; i++){
        if(strcmp(token, STOPWORDS[i]) == 0){
            return true;
        }
    }
    return false;
}

int process_document(const char *file_path, char output_tokens[MAX_TOKENS][MAX_WORD_LEN]){
    FILE *file = fopen(file_path, "r");
    if( file== NULL) {
        printf("Unable to open the file: %s\n", file_path);
        return 0;
    }
  char line[1024];
   if (fgets(line, sizeof(line), file)!= NULL){
    if(strchr(line, ':') != NULL){
    while (fgets(line, sizeof(line), file) != NULL){
    if (line [0]== '\n' || (line [0] == '\r' && line [1]=='\n')){
        break;
    }
    }
    } 
    else{
        rewind(file);
    }
}
char clean_token[MAX_WORD_LEN];
int clean_idx =0;
int token_count=0;
int characters;

while((characters = fgetc(file)) != EOF) {
    if(isalnum((unsigned char)characters)){
        if(clean_idx < MAX_WORD_LEN -1 ) {
            clean_token[clean_idx++]= tolower((unsigned char)characters);
        }
    }
    else if(clean_idx > 0) {
        clean_token[clean_idx] = '\0';

        if(!is_stopword(clean_token) && clean_idx >= 3){
            if(token_count < MAX_TOKENS ) {
                strcpy(output_tokens[token_count], clean_token);
                token_count++;
            } else {
                break;
            }
        }
        clean_idx=0;
    }
    }
    if (clean_idx > 0 && token_count < MAX_TOKENS) {
        clean_token[clean_idx]= '\0';
        if(!is_stopword(clean_token) && clean_idx >=3) {
            strcpy (output_tokens[token_count], clean_token);
            token_count++;
        }
    }
    fclose(file);
    return token_count;
}

int main() {
const char *folder_path = "doc_prototype";
char search_path[MAX_PATH];

snprintf(search_path, sizeof(search_path), "%s\\*", folder_path);

WIN32_FIND_DATA findData;
HANDLE hfind = FindFirstFileA(search_path, &findData);

if (hfind == INVALID_HANDLE_VALUE) {
    printf("Error: unable to open the file '%s'. Makes sure the files have been made!\n", folder_path);
    return 1;
}

int total_files_processed = 0;

do{
    if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        continue;
    }
    char full_path[MAX_PATH];
    snprintf(full_path, sizeof(full_path), "%s\\%s", folder_path, findData.cFileName);

    char cleaned_tokens [MAX_TOKENS][MAX_WORD_LEN];

    int total_tokens = process_document(full_path, cleaned_tokens);
    total_files_processed++;

    printf("\n[%d] loading: %s\n", total_files_processed, findData.cFileName);
    printf(" Total clean word: %d\n", total_tokens);
    printf("Word: ");
    for(int i=0; i < total_tokens && i <10; i++) {
        printf("%s ", cleaned_tokens[i]);
    }
    if(total_tokens > 10) printf("and etc..");
    printf("\n");

}while (FindNextFileA(hfind, &findData) != 0);

FindClose (hfind);

printf("Completed! Total %d Success.\n", total_files_processed);
return 0;

}

