#define _CRT_SECURE_NO_WARNINGS //turn off the compiler's warning
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define STRCASECMP _stricmp // Compare text ignoring uppercase/lowercase (Windows version)
#define MAX_DOCUMENTS 2000 // Max number of .txt files we can save
#define MAX_PATH 260 // Max length of a file or folder path on Windows

// Search inside a folder (and any subfolders) to collect all .txt file paths
void traverse_directory(const char *base_path, char doc_names[][MAX_PATH], int *max_doc_id, int *total_docs) {
    char search_path[MAX_PATH * 2];
    // Build pattern path like for example "C:\folder\*" to match everything inside the folder
    int written = snprintf(search_path, sizeof(search_path), "%s\\*", base_path);
    if (written < 0 || written >= (int)sizeof(search_path)) return;

    WIN32_FIND_DATA findData;
    // Start searching for the first item in the folder
    HANDLE hfind = FindFirstFileA(search_path, &findData);
    if (hfind == INVALID_HANDLE_VALUE) return; //error handling, skip if file cannot be opened

    do {
        //skip current folder(".") and parent folder ("..")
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

int main() {
    static char doc_names[MAX_DOCUMENTS + 1][MAX_PATH];
    char folder_path[MAX_PATH];
    int total_docs = 0;
    int max_doc_id = 0;

    printf("Enter folder's path: ");
    if (fgets(folder_path, sizeof(folder_path), stdin) == NULL) {
        return 1;
    }
    folder_path[strcspn(folder_path, "\r\n")] = '\0';

    size_t path_len = strlen(folder_path);
    while (path_len > 1 && (folder_path[path_len - 1] == '\\' || folder_path[path_len - 1] == '/')) {
        folder_path[--path_len] = '\0';
    }

    traverse_directory(folder_path, doc_names, &max_doc_id, &total_docs);

    printf("\nTotal file .txt found: %d (max_doc_id: %d)\n", total_docs, max_doc_id);
    for (int i = 1; i <= total_docs; i++) {
        printf("[%d] %s\n", i, doc_names[i]);
    }

    return 0;
}