# Lab005 Threads — Multi-Threaded Web Log Analyzer

## Team Members
- Erwin Arevalo
- Adrian Romero

## General Description

This lab develops a multi-threaded web log analyzer whose purpose is to process large log files more efficiently. The assignment requires counting requests per unique IP, identifying the most visited URL, tallying HTTP errors between 400 and 599, and comparing single-thread versus multi-thread execution.

The project includes two implementations:

- **Linux/WSL version** (by Erwin): uses `pthread` for threading, with local results per thread and a merge step. Compiled with `gcc` via `Makefile`.
- **Windows version** (by Adrian): uses the Win32 API (`CreateThread`, `CRITICAL_SECTION`) for threading, with shared global hash tables protected by a critical section. Can be compiled natively on Windows or cross-compiled from WSL using MinGW.

## Objective

The main objective of the lab is to understand how to divide a workload across multiple threads, process parts of the log in parallel, and then correctly merge the results. Beyond obtaining the final output, the lab aims to demonstrate the practical benefit of parallelism as the file size grows.

## Assignment Requirements

According to the lab guide, the solution must:

1. Count requests made by each unique IP address.
2. Identify the URL with the highest number of visits.
3. Tally HTTP errors with status codes between 400 and 599.
4. Divide the work among multiple threads.
5. Merge the partial results.
6. Test with small and large logs.
7. Compare execution time between a single-thread run and a multi-thread run.

## Project Structure

```text
.
├── main_linux.c            # Linux entry point (Erwin)
├── log_processor.h         # Linux structures and prototypes
├── log_processor.c         # Linux core logic
├── windows/
│   ├── main_windows.c      # Windows entry point (Adrian)
│   ├── log_processor_win.h # Windows thread data structures
│   ├── log_processor_win.c # Windows log processing worker
│   ├── hash_table.h        # Hash table interface
│   └── hash_table.c        # Hash table implementation
├── Makefile                # Builds Linux and Windows targets
├── run.sh                  # Execution script for both versions
├── run.bat                 # Native Windows execution script
├── access.log              # Small test log (5 lines)
└── logs/                   # Generated test logs
    ├── small.log           # 100 lines
    ├── medium.log          # 1,000 lines
    ├── large.log           # 10,000 lines
    └── xlarge.log          # 100,000 lines
```

## Solution Approach

Both implementations follow the same general approach:

1. Load the log file into memory.
2. Divide the lines among the available threads.
3. Each thread parses its assigned lines and extracts IP, URL, and status code.
4. Combine the results.
5. Print unique IPs, the most visited URL, and total HTTP errors.

The key difference lies in how each version handles concurrency and data aggregation.

## Linux Version (Erwin)

### 1. Loading the File into Memory

In `main_linux.c`, the file is opened with `fopen()` and read line by line with `getline()`. Each line is copied to dynamic memory and stored in an array of strings.

This decision simplifies work distribution among threads, since after loading the entire file, clear line ranges can be assigned to each thread.

### 2. Parsing a Line

In `log_processor.c`, the `parse_log_line()` function extracts only the three fields needed for the lab:

- IP address
- requested URL
- HTTP status code

The parser was kept deliberately simple, since the lab's goal is not to reconstruct the entire record but to obtain the minimum fields for analysis.

### 3. Baseline Single-Thread Run

Before running the multi-thread version, the program processes the same log with a single thread. This run serves as a correctness reference and also as a comparison point for execution time.

### 4. Work Division

The `analyze_with_threads()` function distributes the total lines among the available threads using a balanced distribution:

- `base = total_lines / thread_count`
- `extra = total_lines % thread_count`

The first threads receive one extra line when the division is not exact. This avoids leaving highly unbalanced blocks.

### 5. Local Results per Thread

Each thread receives a `ThreadTask` structure with:

- reference to the line array
- start index
- end index
- thread identifier
- local results structure

Each thread executes `process_chunk()` and works only on its range. This prevents all threads from writing to a global structure at the same time.

### 6. IP, URL, and Error Counting

The `ThreadResult` structure stores dynamic arrays for IPs and URLs, along with their counters and an HTTP error accumulator. When a key already exists, its counter is incremented; if it does not exist, a new entry is added.

In the current version, this solution relies on dynamic arrays and linear search. It works correctly for the lab workflow, although a natural future improvement would be migrating to hash tables to fully meet the optimization suggested by the guide.

### 7. Result Merging

After each thread finishes, the main thread uses `pthread_join()` to wait for its completion. It then merges each local `ThreadResult` into a global result using `merge_thread_result()`.

### 8. Final Output and Validation

Upon completion, the program prints:

- total unique IPs
- most visited URL
- total HTTP errors
- lines processed
- single-thread time
- multi-thread time

Additionally, it compares the summary from the baseline run with the multi-thread run to verify that both results agree on the main points.

## Windows Version (Adrian)

### 1. Loading the File into Memory

In `main_windows.c`, the file is opened with `fopen()` and read line by line with `fgets()` into a statically allocated 2D array (`char lines[MAX_LINES][MAX_LINE_LENGTH]`). The constants `MAX_LINES` (200,000) and `MAX_LINE_LENGTH` (512) are defined in `log_processor_win.h`.

### 2. Data Structures — Hash Table

The Windows version uses a dedicated hash table implementation (`hash_table.c` / `hash_table.h`) for counting IPs and URLs. The hash table uses separate chaining for collision handling with a table size of 10,007 buckets. Two global `HashTable` instances are used: one for IPs and one for URLs. Key operations:

- `init_table()` — initializes all buckets to NULL
- `insert()` — inserts a key or increments its count if it already exists
- `find_max()` — scans the entire table to find the key with the highest count

### 3. Threading with the Win32 API

Instead of `pthread`, the Windows version uses the Win32 threading API:

- **`CreateThread()`** — creates each worker thread
- **`WaitForMultipleObjects()`** — waits for all threads to finish (equivalent to calling `pthread_join()` on each thread)

The thread count is fixed at 4 (`#define THREAD_COUNT 4`). Lines are divided into equal chunks, with the last thread taking any remainder.

### 4. Synchronization

The Windows version uses a **`CRITICAL_SECTION`** to protect access to the shared global hash tables and the error counter. Each thread locks the critical section before inserting into the IP/URL tables or incrementing the error count, and unlocks it immediately after.

This is a different strategy from the Linux version, which avoids locks entirely by giving each thread its own local result set.

### 5. Log Parsing

In `log_processor_win.c`, parsing is done inline with `sscanf()`:

```c
sscanf(data->lines[i], "%63s - - [%*[^]]] \"%*s %255[^\"]\" %d", ip, url, &status);
```

This extracts the IP, URL, and status code in a single call. Lines that don't match the expected format are skipped.

### 6. Final Output

After all threads complete, the program prints:

- total unique IPs (counted by traversing the IP hash table)
- most visited URL (found via `find_max()`)
- total HTTP errors

### Comparison Between Linux and Windows Approaches

| Aspect | Linux (Erwin) | Windows (Adrian) |
|---|---|---|
| Threading API | `pthread_create` / `pthread_join` | `CreateThread` / `WaitForMultipleObjects` |
| Data sharing | Local results per thread, merged at end | Shared global hash tables with lock |
| Synchronization | None needed (local data) | `CRITICAL_SECTION` around shared writes |
| Data structure | Dynamic arrays with linear search | Hash table with separate chaining |
| Thread count | Configurable via CLI argument | Fixed at 4 |
| Timing | Compares single-thread vs multi-thread | Not measured |

## Main Files and Their Responsibilities

### `main_linux.c`
Controls the overall program flow for Linux. File reading, thread creation, waiting with `pthread_join()`, result merging, and final output.

### `log_processor.h` / `log_processor.c`
Linux core logic: parser, counting, per-thread worker, and partial result merging.

### `windows/main_windows.c`
Controls the overall program flow for Windows. File reading, thread creation with `CreateThread`, waiting with `WaitForMultipleObjects`, and final output.

### `windows/log_processor_win.h` / `windows/log_processor_win.c`
Windows thread data structure and the `process_logs` worker function.

### `windows/hash_table.h` / `windows/hash_table.c`
Hash table implementation used by the Windows version for IP and URL counting.

### `Makefile`
Automates compilation of both linux and Windows (cross-compiled) versions. All build artifacts go to the `build/` directory.

### `run.sh`
Execution script that supports both versions with a `--windows` flag.

### `run.bat`
Native Windows compilation and execution script for use in Command Prompt.

## Compilation and Execution

### Linux — Compile and Run

```bash
make                    # compile release
make run                # compile + run (access.log, 4 threads)
make run LOG=logs/large.log THREADS=8
make run1               # single-thread run
make benchmark          # compare 1, 2, 4, 8 threads
make benchmark LOG=logs/xlarge.log
```

### Linux — Run Manually

```bash
./build/log_analyzer access.log 4
./build/log_analyzer logs/large.log 8
```

### Windows (cross-compiled from WSL)

Requires MinGW: `sudo apt install gcc-mingw-w64-x86-64`

```bash
make windows            # cross-compile .exe
make run-win            # cross-compile + run
make run-win LOG=logs/large.log
```

### Windows (native, using run.bat)

On a Windows machine with `gcc` installed (MinGW/MSYS2), place all Windows source files in the same directory as `access.log` and run:

```cmd
run.bat
```

### Other Make Targets

```bash
make debug              # compile with debug symbols
make clean              # remove build/ directory
make rebuild            # clean + compile
make help               # show all targets
```

## Test Logs

| File | Lines | Size | Purpose |
|---|---|---|---|
| `access.log` | 5 | ~300 B | Verify basic parsing and correctness |
| `logs/small.log` | 100 | ~6 KB | Quick correctness check with more variety |
| `logs/medium.log` | 1,000 | ~59 KB | Moderate test |
| `logs/large.log` | 10,000 | ~584 KB | Observe parallelism benefits |
| `logs/xlarge.log` | 100,000 | ~5.7 MB | Clearly measure single vs multi-thread performance |

## Relevant Technical Decisions

### Load First, Distribute Later
Both versions load the entire file before distributing work. This simplifies thread assignment and avoids concurrent file I/O.

### Linux: One Local Result per Thread
Eliminates the need for locks during processing. Results are merged once after all threads finish.

### Windows: Shared Hash Tables with Critical Section
Simpler code structure, but threads must synchronize on every insertion. The critical section is lightweight compared to a full mutex.

### Keep the Parser Focused
Both versions extract only the IP, URL, and status code — the minimum fields required by the assignment.

## Limitations and Future Improvements

- The Linux version could replace dynamic arrays with hash tables to speed up lookups
- The Windows version could use local results per thread to reduce lock contention
- Add timing to the Windows version for a direct performance comparison
- Make the Windows thread count configurable via command-line arguments
- Generate more comprehensive benchmarks across both platforms

## Final Remarks

The value of this lab is not solely in creating threads, but in distributing the workload well, keeping partial results independent, and reconstructing a correct answer at the end. Both implementations achieve the same goal using different platform APIs and synchronization strategies, demonstrating that the core concepts of parallel processing apply regardless of the operating system.
