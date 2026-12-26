#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <assert.h>

#include "allocator.h"


static void* routine_function(void* argument)
{
    int thread_id = *(int*)argument;

    for (size_t i = 0; i < 100; i++)
    {
        int* number = custom_malloc(sizeof(int));
        assert(number != NULL);

        *number = thread_id;

        assert(*number == thread_id);

        custom_free(number);
    }

    printf("Thread %d finished successfully.\n", thread_id);

    return NULL;
}


int main(void)
{
    int* number = custom_malloc(sizeof(int));       // allocate memory for an integer

    if (number == NULL)
    {
        return 1;
    }

    *number = 17;
    printf("Stored integer: %d\n", *number);

    char* text = custom_malloc(64);                // allocate memory for a string

    if (text == NULL)
    {
        custom_free(number);
        return 1;
    }

    strcpy(text, "This text is stored in a custom allocated string.");
    printf("Stored string: %s\n", text);

    custom_free(number);
    custom_free(text);

    printf("Memory freed.\n");

    int* array = custom_malloc(5 * sizeof(int));

    if (array == NULL)
    {
        return 1;
    }

    for (size_t i = 0; i < 5; i++)
    {
        array[i] = (i + 1) * 10;
        printf("array[%ld] = %d\n", i, array[i]);
    }
    printf("\n");

    custom_free(array);


    pthread_t threads[100];
    int thread_ids[100];

    for (int i = 0; i < 100; i++)
    {
        thread_ids[i] = i + 1;

        if (pthread_create(&threads[i], NULL, routine_function, &thread_ids[i]) != 0)
        {
            return 1;
        }
    }

    for (int i = 0; i < 100; i++)
    {
        if (pthread_join(threads[i], NULL) != 0)
        {
            return 1;
        }
    }

    printf("\nMultithreaded test completed.\n");
    return 0;
}