// ============================================================================
// [1] BENCHMARKING — Teammate's linear_scan_count_matches() & benchmark_comparison()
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

// Measures execution time of Inverted Index search vs. Linear Scan and prints the speedup factor
void benchmark_comparison(
    TermNode *index_head,
    const char *raw_query,
    int total_docs,
    int max_doc_id,
    char doc_names[][MAX_PATH],
    const int doc_lengths[],
    SearchResult *results,
    int *out_matches,
    SystemStats *stats
) {
    char q_tokens[MAX_QUERY_TOKENS][MAX_WORD_LEN];
    int q_count = 0;

    // 1. Measure Inverted Index search latency (in-memory lookup + TF-IDF scoring)
    clock_t idx_start = clock(); // Record start CPU clock ticks
    *out_matches = search_inverted_index(index_head, raw_query, total_docs, max_doc_id,
                                         doc_names, doc_lengths, results, q_tokens, &q_count);
    clock_t idx_end = clock(); // Record end CPU clock ticks
    double index_ms = ((double)(idx_end - idx_start)) / CLOCKS_PER_SEC * 1000.0; // Convert ticks to milliseconds

    // 2. Measure Linear Scan latency (sequential disk I/O + tokenization across all files)
    clock_t lin_start = clock(); // Record start CPU clock ticks
    int linear_matches = linear_scan_count_matches(raw_query, max_doc_id, doc_names);
    clock_t lin_end = clock(); // Record end CPU clock ticks
    double linear_ms = ((double)(lin_end - lin_start)) / CLOCKS_PER_SEC * 1000.0; // Convert ticks to milliseconds

    // Store benchmarking results in the SystemStats structure for later reference
    strcpy(stats->last_query, raw_query);
    stats->last_index_search_ms = index_ms;
    stats->last_linear_search_ms = linear_ms;

    // Print benchmarking results to the console for user visibility
    printf("\n=========================================\n");
    printf("      BENCHMARK: INDEX VS LINEAR SCAN     \n");
    printf("=========================================\n");
    printf("Inverted Index Latency : %.4f ms (%d matching docs)\n", index_ms, *out_matches); // Print Inverted Index search time and number of matching documents
    printf("Linear Scan Latency    : %.4f ms (%d matching docs)\n", linear_ms, linear_matches); // Print Linear Scan search time and number of matching documents
    if (index_ms > 0.0001) { // Avoid division by zero or near-zero values
        printf("Speedup Factor         : %.2fx\n", linear_ms / index_ms);
    }
    printf("=========================================\n");
}