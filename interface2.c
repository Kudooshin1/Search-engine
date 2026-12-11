#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_INPUT 256
#define MAX_PATH 256

//read a line of text and remove the newline at theend
void read_line(char *buffer, int size) {
    if (fgets(buffer, size, stdin) != NULL) {
        buffer[strcspn(buffer, "\r\n")] = '\0';
    }
}

// safely read an integer choice to avoid infinite loop
int read_int_choice() {
    char buf[64];
    read_line(buf, sizeof(buf));
    return atoi(buf); 
}


// 1. search keyword and compare index with linear scan speed
void handle_search_query() {
    char query[MAX_INPUT];
    printf("\nEnter search query: ");
    read_line(query, sizeof(query));

// check for empty input
    if (strlen(query) == 0) {
        printf("[Error] Query cannot be empty.\n");
        return;
    }

    // measure inverted index search time in millisenconds
    clock_t start_idx = clock();
    
    clock_t end_idx = clock();
    double time_idx = ((double)(end_idx - start_idx) / CLOCKS_PER_SEC) * 1000.0;

    //measure linear scan time fpor comparison
    clock_t start_lin = clock();
    
    clock_t end_lin = clock();
    double time_lin = ((double)(end_lin - start_lin) / CLOCKS_PER_SEC) * 1000.0;

    printf("\n--- Performance Comparison ---\n");
    printf("Inverted Index Time : %.3f ms\n", time_idx);
    printf("Linear Scan Time    : %.3f ms\n", time_lin);
}

// 2. display total documents,unique terms and tokens
void handle_show_statistics() {
    printf("\n==================================================\n");
    printf("             Comprehensive Statistics             \n");
    printf("==================================================\n");
    
    printf("Total Documents Indexed : %d\n", 0);
    printf("Total Unique Terms      : %d\n", 0);
    printf("Total Tokens Processed  : %d\n", 0);
    printf("==================================================\n");
}

// 3. display the full text of a document by its id
void handle_view_document() {
    printf("\nEnter Document ID to view: ");
    int doc_id = read_int_choice();

    if (doc_id <= 0) {
        printf("[Error] Invalid Document ID.\n");
        return;
    }

    
    printf("\n--- Document #%d Content ---\n", doc_id);
    printf("[Placeholder] Call your file-reading function for doc_id = %d here.\n", doc_id);
    printf("----------------------------\n");
}

// 4. save summary statisticcs or results to report.txt
void handle_save_report() {
    FILE *fp = fopen("report.txt", "w");
    if (fp == NULL) {
        printf("[Error] Could not create 'report.txt'.\n");
        return;
    }

    fprintf(fp, "========== Search Engine Report ==========\n");
    fprintf(fp, "Total Documents: %d\n", 0);
    fprintf(fp, "Total Unique Terms: %d\n", 0);
    fprintf(fp, "==========================================\n");

    fclose(fp);
    printf("[Success] Report has been saved to 'report.txt'.\n");
}

// 5. clear old index and rebuild from a given folder
void handle_rebuild_index() {
    char folder_path[MAX_PATH];
    printf("\nEnter folder path to index (e.g., ./docs): ");
    read_line(folder_path, sizeof(folder_path));

    if (strlen(folder_path) == 0) {
        printf("[Error] Folder path cannot be empty.\n");
        return;
    }

    printf("Rebuilding index from '%s'...\n", folder_path);
    
    printf("[Success] Index rebuilt successfully.\n");
}

// main menu loop
void run_menu() {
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
                printf("Exiting Search Engine. Goodbye!\n");
                
                return;
            default:
                printf("[Invalid] Please enter a number between 1 and 6.\n");
                break;
        }
    }
}

int main() {
    //load the default folder index on startup
    run_menu();
    return 0;
}
