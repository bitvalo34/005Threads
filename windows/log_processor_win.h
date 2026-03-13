#ifndef LOG_PROCESSOR_WIN_H
#define LOG_PROCESSOR_WIN_H

#include <windows.h>

#define MAX_LINES 200000
#define MAX_LINE_LENGTH 512

// struc con los datos extraidos del archivo de logs para cada thread
typedef struct {

    char (*lines)[MAX_LINE_LENGTH];
    int start;
    int end;

} ThreadData;

// funcion para el procesamiento de logs, utilizando el formato que necesita winapi
DWORD WINAPI process_logs(LPVOID arg);

#endif