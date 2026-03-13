#include <stdio.h>
#include <windows.h>
#include <string.h>

#include "log_processor_win.h"
#include "hash_table.h"

#define THREAD_COUNT 4

char lines[MAX_LINES][MAX_LINE_LENGTH];
int line_count = 0;

HashTable ip_table;
HashTable url_table;

int http_errors = 0;

CRITICAL_SECTION lock;

int main() {
    FILE *file = fopen("access.log", "r");

    if(!file) {
        printf("Error opening log\n");
        return 1;
    }

    while(fgets(lines[line_count], sizeof(lines[0]), file)) {
        line_count++;
    }

    fclose(file);

    init_table(&ip_table);
    init_table(&url_table);

    InitializeCriticalSection(&lock);

    HANDLE threads[THREAD_COUNT];
    ThreadData data[THREAD_COUNT];

    int chunk = line_count / THREAD_COUNT;

    for(int i = 0; i < THREAD_COUNT; i++) {
        data[i].lines = lines;
        data[i].start = i * chunk;

        if(i == THREAD_COUNT - 1)
            data[i].end = line_count;
        else
            data[i].end = (i + 1) * chunk;

        threads[i] = CreateThread(
            NULL,
            0,
            process_logs,
            &data[i],
            0,
            NULL
        );
    }

    WaitForMultipleObjects(THREAD_COUNT, threads, TRUE, INFINITE);

    char most_url[256];
    int max_count;

    find_max(&url_table, most_url, &max_count);

    int unique_ips = 0;

    for(int i = 0; i < TABLE_SIZE; i++) {
        HashNode *node = ip_table.table[i];

        while(node) {
            unique_ips++;
            node = node->next;
        }
    }

    printf("Total Unique IPs: %d\n", unique_ips);
    printf("Most Visited URL: %s (%d times)\n", most_url, max_count);
    printf("HTTP Errors: %d\n", http_errors);

    DeleteCriticalSection(&lock);

    return 0;
}