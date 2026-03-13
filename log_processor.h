#ifndef LOG_PROCESSOR_H
#define LOG_PROCESSOR_H

#include <stddef.h>

typedef struct HashNode {
    char *key;
    int count;
    struct HashNode *next;
} HashNode;

typedef struct {
    HashNode **buckets;
    size_t bucket_count;
    size_t size;
} HashTable;

typedef struct {
    const char *key;
    int count;
} CounterEntry;

typedef struct {
    HashTable ips;
    HashTable urls;
    int http_errors;
} ThreadResult;

typedef struct {
    int thread_index;
    size_t start;
    size_t end;
    size_t lines_processed;
    size_t local_unique_ips;
    size_t local_unique_urls;
    int local_http_errors;
    double elapsed_seconds;
} ThreadReport;

typedef struct {
    char **lines;
    size_t start;
    size_t end;
    int thread_index;
    ThreadResult result;
    ThreadReport report;
} ThreadTask;

void init_thread_result(ThreadResult *result);
void free_thread_result(ThreadResult *result);
void free_lines(char **lines, size_t count);

int parse_log_line(const char *line, char *ip, size_t ip_size,
                   char *url, size_t url_size, int *status_code);

int merge_thread_result(ThreadResult *global, const ThreadResult *local);
CounterEntry find_most_visited_url(const ThreadResult *result);
size_t get_unique_ip_count(const ThreadResult *result);
size_t get_unique_url_count(const ThreadResult *result);
int compare_thread_results(const ThreadResult *a, const ThreadResult *b);

void process_line_into_result(const char *line, ThreadResult *result);
void *process_chunk(void *arg);

#endif