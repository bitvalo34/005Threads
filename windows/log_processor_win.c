#include <stdio.h>
#include <string.h>
#include "log_processor_win.h"
#include "hash_table.h"

// hash tables y varibable (globales) en las que se guardaran los IPs, URLs y status codes
extern HashTable ip_table;
extern HashTable url_table;
extern int http_errors;

// lock para la sincronizacion 
extern CRITICAL_SECTION lock;

// funcion que parsea las lineas asignadas a cada thread y se sincroniza el acceso a las variables y estructuras globales
DWORD WINAPI process_logs(LPVOID arg) {

    ThreadData *data = (ThreadData*) arg;

    for(int i = data->start; i < data->end; i++) {

        char ip[64];
        char url[256];
        int status;

        if(sscanf(data->lines[i],
                  "%63s - - [%*[^]]] \"%*s %255[^\"]\" %d",
                  ip, url, &status) != 3)
            continue;

        EnterCriticalSection(&lock);

        insert(&ip_table, ip);
        insert(&url_table, url);

        if(status >= 400 && status <= 599)
            http_errors++;

        LeaveCriticalSection(&lock);
    }

    return 0;
}