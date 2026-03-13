#define _POSIX_C_SOURCE 199309L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "log_processor.h"

#define INITIAL_BUCKET_COUNT 1024
#define LOAD_FACTOR_NUMERATOR 3
#define LOAD_FACTOR_DENOMINATOR 4

static unsigned long hash_string(const char *str) {
    unsigned long hash = 5381;
    int ch;

    while ((ch = (unsigned char)*str++) != 0) {
        hash = ((hash << 5) + hash) + (unsigned long)ch;
    }

    return hash;
}

static double diff_seconds(struct timespec start, struct timespec end) {
    double seconds = (double)(end.tv_sec - start.tv_sec);
    double nanoseconds = (double)(end.tv_nsec - start.tv_nsec) / 1000000000.0;
    return seconds + nanoseconds;
}

static int init_hash_table(HashTable *table, size_t bucket_count) {
    table->buckets = calloc(bucket_count, sizeof(HashNode *));
    if (table->buckets == NULL) {
        return 0;
    }

    table->bucket_count = bucket_count;
    table->size = 0;
    return 1;
}

static void free_hash_table(HashTable *table) {
    if (table == NULL || table->buckets == NULL) {
        return;
    }

    for (size_t i = 0; i < table->bucket_count; i++) {
        HashNode *current = table->buckets[i];
        while (current != NULL) {
            HashNode *next = current->next;
            free(current->key);
            free(current);
            current = next;
        }
    }

    free(table->buckets);
    table->buckets = NULL;
    table->bucket_count = 0;
    table->size = 0;
}

static HashNode *find_node(const HashTable *table, const char *key) {
    if (table == NULL || table->buckets == NULL || table->bucket_count == 0) {
        return NULL;
    }

    unsigned long hash = hash_string(key);
    size_t index = (size_t)(hash % table->bucket_count);
    HashNode *current = table->buckets[index];

    while (current != NULL) {
        if (strcmp(current->key, key) == 0) {
            return current;
        }
        current = current->next;
    }

    return NULL;
}

static int resize_hash_table(HashTable *table, size_t new_bucket_count) {
    HashNode **new_buckets = calloc(new_bucket_count, sizeof(HashNode *));
    if (new_buckets == NULL) {
        return 0;
    }

    for (size_t i = 0; i < table->bucket_count; i++) {
        HashNode *current = table->buckets[i];
        while (current != NULL) {
            HashNode *next = current->next;
            size_t new_index = (size_t)(hash_string(current->key) % new_bucket_count);
            current->next = new_buckets[new_index];
            new_buckets[new_index] = current;
            current = next;
        }
    }

    free(table->buckets);
    table->buckets = new_buckets;
    table->bucket_count = new_bucket_count;
    return 1;
}

static int maybe_grow_table(HashTable *table) {
    if (table->size * LOAD_FACTOR_DENOMINATOR < table->bucket_count * LOAD_FACTOR_NUMERATOR) {
        return 1;
    }

    size_t new_bucket_count = table->bucket_count * 2;
    if (new_bucket_count < INITIAL_BUCKET_COUNT) {
        new_bucket_count = INITIAL_BUCKET_COUNT;
    }

    return resize_hash_table(table, new_bucket_count);
}

static int hash_table_add(HashTable *table, const char *key, int amount) {
    HashNode *existing = find_node(table, key);
    if (existing != NULL) {
        existing->count += amount;
        return 1;
    }

    if (!maybe_grow_table(table)) {
        return 0;
    }

    size_t index = (size_t)(hash_string(key) % table->bucket_count);
    HashNode *new_node = malloc(sizeof(HashNode));
    if (new_node == NULL) {
        return 0;
    }

    new_node->key = malloc(strlen(key) + 1);
    if (new_node->key == NULL) {
        free(new_node);
        return 0;
    }

    strcpy(new_node->key, key);
    new_node->count = amount;
    new_node->next = table->buckets[index];
    table->buckets[index] = new_node;
    table->size++;
    return 1;
}

void init_thread_result(ThreadResult *result) {
    result->http_errors = 0;

    if (!init_hash_table(&result->ips, INITIAL_BUCKET_COUNT)) {
        result->ips.buckets = NULL;
        result->ips.bucket_count = 0;
        result->ips.size = 0;
    }

    if (!init_hash_table(&result->urls, INITIAL_BUCKET_COUNT)) {
        result->urls.buckets = NULL;
        result->urls.bucket_count = 0;
        result->urls.size = 0;
    }
}

void free_thread_result(ThreadResult *result) {
    if (result == NULL) {
        return;
    }

    free_hash_table(&result->ips);
    free_hash_table(&result->urls);
    result->http_errors = 0;
}

void free_lines(char **lines, size_t count) {
    if (lines == NULL) {
        return;
    }

    for (size_t i = 0; i < count; i++) {
        free(lines[i]);
    }

    free(lines);
}

int parse_log_line(const char *line, char *ip, size_t ip_size,
                   char *url, size_t url_size, int *status_code) {
    if (sscanf(line, "%63s", ip) != 1) {
        return 0;
    }

    if (ip_size > 0) {
        ip[ip_size - 1] = '\0';
    }

    const char *first_quote = strchr(line, '"');
    if (first_quote == NULL) {
        return 0;
    }

    const char *second_quote = strchr(first_quote + 1, '"');
    if (second_quote == NULL) {
        return 0;
    }

    char request[512];
    size_t request_len = (size_t)(second_quote - first_quote - 1);
    if (request_len >= sizeof(request)) {
        request_len = sizeof(request) - 1;
    }

    memcpy(request, first_quote + 1, request_len);
    request[request_len] = '\0';

    char method[32];
    if (sscanf(request, "%31s %255s", method, url) < 2) {
        return 0;
    }

    if (url_size > 0) {
        url[url_size - 1] = '\0';
    }

    if (sscanf(second_quote + 1, "%d", status_code) != 1) {
        return 0;
    }

    return 1;
}

void process_line_into_result(const char *line, ThreadResult *result) {
    char ip[64];
    char url[256];
    int status_code = 0;

    if (!parse_log_line(line, ip, sizeof(ip), url, sizeof(url), &status_code)) {
        return;
    }

    if (!hash_table_add(&result->ips, ip, 1)) {
        fprintf(stderr, "Error storing IP data\n");
        return;
    }

    if (!hash_table_add(&result->urls, url, 1)) {
        fprintf(stderr, "Error storing URL data\n");
        return;
    }

    if (status_code >= 400 && status_code <= 599) {
        result->http_errors++;
    }
}

void *process_chunk(void *arg) {
    ThreadTask *task = (ThreadTask *)arg;
    struct timespec start_time;
    struct timespec end_time;

    clock_gettime(CLOCK_MONOTONIC, &start_time);

    for (size_t i = task->start; i < task->end; i++) {
        process_line_into_result(task->lines[i], &task->result);
    }

    clock_gettime(CLOCK_MONOTONIC, &end_time);

    task->report.thread_index = task->thread_index;
    task->report.start = task->start;
    task->report.end = task->end;
    task->report.lines_processed = task->end - task->start;
    task->report.local_unique_ips = task->result.ips.size;
    task->report.local_unique_urls = task->result.urls.size;
    task->report.local_http_errors = task->result.http_errors;
    task->report.elapsed_seconds = diff_seconds(start_time, end_time);

    return NULL;
}

int merge_thread_result(ThreadResult *global, const ThreadResult *local) {
    for (size_t i = 0; i < local->ips.bucket_count; i++) {
        HashNode *current = local->ips.buckets[i];
        while (current != NULL) {
            if (!hash_table_add(&global->ips, current->key, current->count)) {
                return 0;
            }
            current = current->next;
        }
    }

    for (size_t i = 0; i < local->urls.bucket_count; i++) {
        HashNode *current = local->urls.buckets[i];
        while (current != NULL) {
            if (!hash_table_add(&global->urls, current->key, current->count)) {
                return 0;
            }
            current = current->next;
        }
    }

    global->http_errors += local->http_errors;
    return 1;
}

CounterEntry find_most_visited_url(const ThreadResult *result) {
    CounterEntry best;
    best.key = NULL;
    best.count = 0;

    for (size_t i = 0; i < result->urls.bucket_count; i++) {
        HashNode *current = result->urls.buckets[i];
        while (current != NULL) {
            if (best.key == NULL || current->count > best.count) {
                best.key = current->key;
                best.count = current->count;
            }
            current = current->next;
        }
    }

    return best;
}

size_t get_unique_ip_count(const ThreadResult *result) {
    return result->ips.size;
}

size_t get_unique_url_count(const ThreadResult *result) {
    return result->urls.size;
}

int compare_thread_results(const ThreadResult *a, const ThreadResult *b) {
    if (a->http_errors != b->http_errors) {
        return 0;
    }

    if (a->ips.size != b->ips.size || a->urls.size != b->urls.size) {
        return 0;
    }

    for (size_t i = 0; i < a->ips.bucket_count; i++) {
        HashNode *current = a->ips.buckets[i];
        while (current != NULL) {
            HashNode *other = find_node(&b->ips, current->key);
            if (other == NULL || other->count != current->count) {
                return 0;
            }
            current = current->next;
        }
    }

    for (size_t i = 0; i < a->urls.bucket_count; i++) {
        HashNode *current = a->urls.buckets[i];
        while (current != NULL) {
            HashNode *other = find_node(&b->urls, current->key);
            if (other == NULL || other->count != current->count) {
                return 0;
            }
            current = current->next;
        }
    }

    return 1;
}