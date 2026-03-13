#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include "log_processor.h"

static int load_lines(const char *filename, char ***lines_out, size_t *line_count_out) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening log file");
        return 0;
    }

    char **lines = NULL;
    size_t count = 0;
    size_t capacity = 0;

    char *line = NULL;
    size_t len = 0;
    ssize_t read_size;

    while ((read_size = getline(&line, &len, file)) != -1) {
        if (count == capacity) {
            size_t new_capacity = (capacity == 0) ? 128 : capacity * 2;
            char **temp = realloc(lines, new_capacity * sizeof(char *));
            if (temp == NULL) {
                perror("Error reserving memory for lines");
                free(line);
                free_lines(lines, count);
                fclose(file);
                return 0;
            }
            lines = temp;
            capacity = new_capacity;
        }

        lines[count] = malloc((size_t)read_size + 1);
        if (lines[count] == NULL) {
            perror("Error reserving memory for one line");
            free(line);
            free_lines(lines, count);
            fclose(file);
            return 0;
        }

        memcpy(lines[count], line, (size_t)read_size + 1);
        count++;
    }

    free(line);
    fclose(file);

    *lines_out = lines;
    *line_count_out = count;
    return 1;
}

static void free_thread_results(ThreadTask *tasks, int thread_count) {
    if (tasks == NULL) {
        return;
    }

    for (int i = 0; i < thread_count; i++) {
        free_thread_result(&tasks[i].result);
    }
}

static double diff_seconds(struct timespec start, struct timespec end) {
    double seconds = (double)(end.tv_sec - start.tv_sec);
    double nanoseconds = (double)(end.tv_nsec - start.tv_nsec) / 1000000000.0;
    return seconds + nanoseconds;
}

static int analyze_with_threads(char **lines, size_t line_count, int thread_count,
                                ThreadResult *final_result, double *elapsed_seconds,
                                ThreadReport **reports_out, int *reports_count_out) {
    if (thread_count < 1) {
        thread_count = 1;
    }

    if (line_count > 0 && (size_t)thread_count > line_count) {
        thread_count = (int)line_count;
    }

    if (thread_count == 0) {
        thread_count = 1;
    }

    pthread_t *threads = malloc((size_t)thread_count * sizeof(pthread_t));
    ThreadTask *tasks = calloc((size_t)thread_count, sizeof(ThreadTask));
    if (threads == NULL || tasks == NULL) {
        perror("Error reserving memory for threads");
        free(threads);
        free(tasks);
        return 0;
    }

    init_thread_result(final_result);

    size_t base = line_count / (size_t)thread_count;
    size_t extra = line_count % (size_t)thread_count;
    size_t current_start = 0;

    struct timespec start_time;
    struct timespec end_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);

    for (int i = 0; i < thread_count; i++) {
        size_t chunk_size = base + ((size_t)i < extra ? 1 : 0);

        tasks[i].lines = lines;
        tasks[i].start = current_start;
        tasks[i].end = current_start + chunk_size;
        tasks[i].thread_index = i;
        init_thread_result(&tasks[i].result);

        if (pthread_create(&threads[i], NULL, process_chunk, &tasks[i]) != 0) {
            fprintf(stderr, "Error creating thread %d\n", i);
            free_thread_results(tasks, thread_count);
            free(threads);
            free(tasks);
            free_thread_result(final_result);
            return 0;
        }

        current_start += chunk_size;
    }

    for (int i = 0; i < thread_count; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            fprintf(stderr, "Error joining thread %d\n", i);
            free_thread_results(tasks, thread_count);
            free(threads);
            free(tasks);
            free_thread_result(final_result);
            return 0;
        }

        if (!merge_thread_result(final_result, &tasks[i].result)) {
            fprintf(stderr, "Error merging results from thread %d\n", i);
            free_thread_results(tasks, thread_count);
            free(threads);
            free(tasks);
            free_thread_result(final_result);
            return 0;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end_time);
    *elapsed_seconds = diff_seconds(start_time, end_time);

    if (reports_out != NULL && reports_count_out != NULL) {
        ThreadReport *reports = malloc((size_t)thread_count * sizeof(ThreadReport));
        if (reports == NULL) {
            perror("Error reserving memory for thread reports");
            free_thread_results(tasks, thread_count);
            free(threads);
            free(tasks);
            free_thread_result(final_result);
            return 0;
        }

        for (int i = 0; i < thread_count; i++) {
            reports[i] = tasks[i].report;
        }

        *reports_out = reports;
        *reports_count_out = thread_count;
    }

    free_thread_results(tasks, thread_count);
    free(threads);
    free(tasks);
    return 1;
}

static void print_summary(const ThreadResult *result) {
    CounterEntry most_visited = find_most_visited_url(result);

    printf("Total Unique IPs: %zu\n", get_unique_ip_count(result));

    if (most_visited.key != NULL) {
        printf("Most Visited URL: %s (%d times)\n", most_visited.key, most_visited.count);
    } else {
        printf("Most Visited URL: N/A (0 times)\n");
    }

    printf("HTTP Errors: %d\n", result->http_errors);
}

static void print_performance(double single_time, double multi_time, int threads_used) {
    double speedup = 0.0;
    double efficiency = 0.0;

    if (multi_time > 0.0) {
        speedup = single_time / multi_time;
    }

    if (threads_used > 0) {
        efficiency = (speedup / (double)threads_used) * 100.0;
    }

    printf("\nPerformance Report\n");
    printf("Single-thread time: %.6f seconds\n", single_time);
    printf("%d-thread time: %.6f seconds\n", threads_used, multi_time);
    printf("Speedup: %.2fx\n", speedup);
    printf("Efficiency: %.2f%%\n", efficiency);
}

static void print_thread_reports(const ThreadReport *reports, int report_count) {
    if (reports == NULL || report_count <= 0) {
        return;
    }

    printf("\nThread Workload Report\n");
    for (int i = 0; i < report_count; i++) {
        printf("Thread %d -> lines: %zu, range: [%zu, %zu), local IPs: %zu, local URLs: %zu, local errors: %d, time: %.6f s\n",
               reports[i].thread_index,
               reports[i].lines_processed,
               reports[i].start,
               reports[i].end,
               reports[i].local_unique_ips,
               reports[i].local_unique_urls,
               reports[i].local_http_errors,
               reports[i].elapsed_seconds);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s <log_file> [threads]\n", argv[0]);
        return 1;
    }

    const char *filename = argv[1];
    int requested_threads = 4;
    int final_threads_used = 1;

    if (argc == 3) {
        requested_threads = atoi(argv[2]);
        if (requested_threads < 1) {
            requested_threads = 1;
        }
    }

    char **lines = NULL;
    size_t line_count = 0;
    if (!load_lines(filename, &lines, &line_count)) {
        return 1;
    }

    if (line_count == 0) {
        fprintf(stderr, "The log file is empty.\n");
        free_lines(lines, line_count);
        return 1;
    }

    ThreadResult single_result;
    ThreadResult final_result;
    double single_time = 0.0;
    double final_time = 0.0;
    ThreadReport *thread_reports = NULL;
    int report_count = 0;

    if (!analyze_with_threads(lines, line_count, 1, &single_result, &single_time, NULL, NULL)) {
        free_lines(lines, line_count);
        return 1;
    }

    if (requested_threads > (int)line_count) {
        final_threads_used = (int)line_count;
    } else {
        final_threads_used = requested_threads;
    }

    if (final_threads_used < 1) {
        final_threads_used = 1;
    }

    if (final_threads_used == 1) {
        final_result = single_result;
        final_time = single_time;
    } else {
        if (!analyze_with_threads(lines, line_count, final_threads_used,
                                  &final_result, &final_time,
                                  &thread_reports, &report_count)) {
            free_thread_result(&single_result);
            free_lines(lines, line_count);
            return 1;
        }
    }

    print_summary(&final_result);
    printf("Processed lines: %zu\n", line_count);

    if (final_threads_used > 1) {
        print_performance(single_time, final_time, final_threads_used);
        print_thread_reports(thread_reports, report_count);

        if (compare_thread_results(&single_result, &final_result)) {
            printf("\nValidation: single-thread and multi-thread results match completely.\n");
        } else {
            printf("\nValidation: results do not match, so review the code.\n");
        }
    } else {
        printf("Single-thread time: %.6f seconds\n", single_time);
    }

    free_thread_result(&single_result);

    if (final_threads_used > 1) {
        free_thread_result(&final_result);
    }

    free(thread_reports);
    free_lines(lines, line_count);
    return 0;
}