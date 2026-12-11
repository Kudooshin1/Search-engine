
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