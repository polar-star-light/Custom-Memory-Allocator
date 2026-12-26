#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stdbool.h>
#include <stddef.h>


#define MIN_MEM_REGION_SIZE 8 * 1024            // 8 KB
#define MEM_BLOCK_SIZE (((sizeof(MemoryBlock) + (ALIGNMENT - 1)) / ALIGNMENT) * ALIGNMENT)      // Size: 40 B, Alignment: 8 B
#define ALIGNMENT (_Alignof(max_align_t))       // 16 B
#define MEM_REGION_SIZE (((sizeof(MemoryRegion) + (ALIGNMENT - 1)) / ALIGNMENT) * ALIGNMENT) 


typedef struct MemoryRegion
{
    size_t size_;
    struct MemoryRegion* next_;
    struct MemoryRegion* previous_;
} MemoryRegion;


typedef struct MemoryBlock 
{
    size_t size_;
    bool is_free_;
    struct MemoryBlock* next_;
    struct MemoryBlock* previous_;
    MemoryRegion* region_;
} MemoryBlock;


//--------------------------------------------------------------------------------------------------------------------------------


void* custom_malloc(size_t requested_size);

void custom_free(void* user_pointer);

    

#endif // ALLOCATOR_H