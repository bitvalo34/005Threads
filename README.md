# Lab005 Threads — Multi-Threaded Web Log Analyzer

## Team Members
- Erwin Arevalo
- Adrian Romero

## General Description

This lab develops a multi-threaded web log analyzer whose purpose is to process large log files more efficiently. The assignment requires counting requests per unique IP, identifying the most visited URL, tallying HTTP errors between 400 and 599, and comparing single-thread versus multi-thread execution.

The implementation documented in detail in this README corresponds to the Linux/WSL version developed with `pthread`, `Makefile`, and `run.sh`. The Windows section is reserved to be completed by Adrian, who is in charge of that part of the lab.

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
├── main_linux.c
├── main_windows.c
├── log_processor.h
├── log_processor.c
├── Makefile
├── run.sh
├── run.bat
└── access.log
```

## Solution Approach

The implementation followed a progressive order to facilitate testing and explanation:

1. Correctly parse a single log line.
2. Validate the logic with a baseline single-thread run.
3. Split the entire file into blocks of lines.
4. Assign a range to each thread.
5. Process each block with local results.
6. Merge all results at the end.
7. Print the summary and compare times.

This approach helps separate parsing errors from concurrency errors.

## General Operation of the Linux Version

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

## Main Files and Their Responsibilities

### `main_linux.c`
Controls the overall program flow. This is where file reading, thread creation, waiting with `pthread_join()`, result merging, and final output take place.

### `log_processor.h`
Defines the main structures and prototypes for the processing functions.

### `log_processor.c`
Contains the core lab logic: parser, counting, per-thread worker, and partial result merging.

### `Makefile`
Automates compilation of the Linux version.

### `run.sh`
Facilitates quick execution of the lab with default arguments.

## Compilation and Execution

### Compile

```bash
make
```

### Run with the Script

```bash
chmod +x run.sh
./run.sh
```

### Run Manually

```bash
./log_analyzer access.log 4
```

By default, `run.sh` uses:

- `access.log`
- `4` threads

## Testing Strategy

### Small Log
Used to verify correctness:

- correct parsing
- correct counting
- correct merging
- output consistent with the guide's example

### Large Log
Used to better observe the effect of parallelism. When the file is very small, the cost of creating threads can make the time difference barely noticeable.

## Relevant Technical Decisions

### Load First, Distribute Later
Instead of performing concurrent reads directly from the file, all lines are loaded first and then distributed by ranges. This simplifies explanation and work control.

### One Local Result per Thread
This decision reduces the risk of conflicts during processing.

### Keep the Parser Focused
Only the fields necessary to fulfill the guide are extracted.

### Validate with a Single-Thread Baseline
Allows comparison of both correctness and time.

## Limitations and Future Improvements

- Replace dynamic arrays with hash tables to speed up lookups
- Add a more detailed per-thread report
- Generate more comprehensive benchmarks
- Complete and integrate the Windows version

## Section Reserved for Windows

> This part is intentionally left open for Adrian to document the Windows version.

### Planned Files
- `main_windows.c`
- `run.bat`

### Items to Complete
- Thread creation on Windows
- Equivalent synchronization mechanism
- Compilation and execution process on that platform
- Comparison between both implementations if applicable

## Final Remarks

The value of this lab is not solely in creating threads, but in distributing the workload well, keeping partial results independent, and reconstructing a correct answer at the end. This workflow makes the program easier to test, explain, and defend during the presentation.
