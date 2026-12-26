#include "allocator.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>


#define NUM_ALLOCATIONS 1000
#define NUM_ITERATIONS 1000
#define ALLOCATION_SIZE 64


static double benchmark(void* (*malloc_function)(size_t), void(*free_function)(void*))
{
    void* pointers[NUM_ALLOCATIONS];

    struct timespec start;
    struct timespec end;

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0)
    {
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < NUM_ITERATIONS; i++)
    {
        for (size_t j = 0; j < NUM_ALLOCATIONS; j++)
        {
            pointers[j] = malloc_function(ALLOCATION_SIZE);

            if (pointers[j] == NULL)
            {
                exit(EXIT_FAILURE);
            }

            volatile char* memory = pointers[j];
            memory[0] = 1;
        }

        for (size_t j = 0; j < NUM_ALLOCATIONS; j++)
        {
            free_function(pointers[j]);
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0)
    {
        exit(EXIT_FAILURE);
    }

    double elapsed_time = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1000000000.0;

    return elapsed_time;
}


int main(void)
{
    double custom_time = benchmark(custom_malloc, custom_free);
    double std_time = benchmark(malloc, free);

    printf("Custom allocator: %.6f seconds\n", custom_time);
    printf("Standard allocator: %.6f seconds\n", std_time);

    if (std_time > 0.0)
    {
        printf("Custom runtime / standard runtime: %.2fx\n", custom_time / std_time);
    }

    return 0;
}