# Custom Memory Allocator

A custom thread-safe memory allocator implemented from scratch in C. The implementation provides custom `malloc()` and custom `free()`.
The allocator manages memory directly through Linux system calls (`mmap()` and `munmap()`) and implements block splitting, coalescing, memory alignment and dynamic memory region management.

[![Architecture diagram](https://gitdiagram.com/diagram-badge.svg)](https://gitdiagram.com/polar-star-light/custom-memory-allocator?utm_source=readme&utm_medium=badge)


## Features

- `custom_malloc()` and `custom_free()` implementations
-  Dynamic memory allocation using `mmap()`
-  Memory release using `munmap()`
-  Memory alignment
-  Block splitting and coalescing
-  Memory region tracking
-  Doubly linked lists for memory blocks and memory regions
-  Pointer validation
-  Integer overflow protection
-  Thread-safety using a global POSIX mutex
-  Performance benchmarking against standard `malloc()` and `free()`

## Technologies

- C17
- Ubuntu (Linux)
- pthread
- GCC
- GNU Make

## Build and Run 

Compile the project: 

  `make` 
  
Run the allocator demo:

  `make run`
  
Run performance benchmark:

  `make bench`
  
Remove compiled executables:

  `make clean`

## Benchmark Configuration

- 1000 iterations
- 1000 allocations per iteration
- 1000 deallocations per iteration 
- Allocation size: 64 bytes
- Execution time measured using CLOCK_MONOTONIC
- Compiler optimization: -O2

### Results

Average execution times across 10 benchmark runs:

|  | Runtime Average |
|---|---:|
| Custom allocator | 2.045489 |
| Standard allocator | 0.019587 |
| Relative runtime | 104.43 |

  

The current implementation focuses on educational value over performance. 

## Project Background

Developed independently as a personal programming project to deepen my understanding of dynamic memory management and low-level programming. 






  
