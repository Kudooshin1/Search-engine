typedef struct {
    int total_docs;               // Number of valid files loaded 
    long total_tokens;            // frequency of word appear in doc
    int unique_terms;             //(TermNodes)
    long total_postings;          // (PostingNodes)
    double build_time_ms;         // Milliseconds taken to build or load the index
    char last_query[256];         // Remembers the user's latest search query for report.txt
    double last_index_search_ms;  // Search speed using our fast Inverted Index
    double last_linear_search_ms; // Search speed using the slow Linear Scan (for comparison)
} SystemStats;
