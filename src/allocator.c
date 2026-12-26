#include "allocator.h"

#include <stdbool.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>
#include <stdint.h>
#include <pthread.h>


static MemoryBlock* head_block = NULL;
static MemoryBlock* tail_block = NULL;
static MemoryRegion* head_region = NULL;

static pthread_mutex_t heap_mutex = PTHREAD_MUTEX_INITIALIZER;


//------------------------------------------------ HELPER FUNCTIONS DECLARATIONS -------------------------------------------------

static MemoryBlock* requestMemory(size_t size);

static size_t alignSize(size_t size);

static MemoryBlock* findFreeBlock(size_t requested_size);

static void splitLargeBlock(size_t requested_size, MemoryBlock* large_block);

static bool validateUserPointer(void* user_pointer);

static void mergeBlocks(MemoryBlock* block_1, MemoryBlock* block_2);

static bool validateForMerge(MemoryBlock* block_1, MemoryBlock* block_2);

static MemoryBlock* coalesceBlocks(MemoryBlock* block);

static void releaseEmptyRegion(MemoryBlock* block);

static bool isRegionFree(MemoryBlock* block);

static void removeBlockFromList(MemoryBlock* block);

static void removeRegionFromList(MemoryRegion* region);

void restoreBlockAndRegion(MemoryBlock* block);

//--------------------------------------------------------------------------------------------------------------------------------


void* custom_malloc(size_t requested_size)
{
    size_t aligned_requested_size = alignSize(requested_size);
    if (aligned_requested_size == 0)
    {
        return NULL;
    }

    pthread_mutex_lock(&heap_mutex);                                // lock mutex

    MemoryBlock* mem_block = findFreeBlock(aligned_requested_size);
    if (mem_block == NULL)
    {
        mem_block = requestMemory(aligned_requested_size);
    }


    if (mem_block == NULL)
    {
        pthread_mutex_unlock(&heap_mutex);          // unlock mutex
        return NULL;
    }

    splitLargeBlock(aligned_requested_size, mem_block);


    mem_block->is_free_ = false;

    pthread_mutex_unlock(&heap_mutex);                              // unlock mutex

    void* user_pointer = (char*)mem_block + MEM_BLOCK_SIZE;
    return user_pointer;

}


void custom_free(void* user_pointer)
{
    if (user_pointer == NULL)
    {
        return;
    }

    pthread_mutex_lock(&heap_mutex);                                // lock mutex

    if (validateUserPointer(user_pointer) == false)
    {
        pthread_mutex_unlock(&heap_mutex);          // unlock mutex
        return;
    }

    char* memory_block_address = (char*)user_pointer - MEM_BLOCK_SIZE;
    MemoryBlock* memory_block = (MemoryBlock*)memory_block_address;


    if (memory_block->is_free_ == true)
    {
        pthread_mutex_unlock(&heap_mutex);          // unlock mutex
        return;
    }

    memory_block->is_free_ = true;
    memory_block = coalesceBlocks(memory_block);

    releaseEmptyRegion(memory_block);

    pthread_mutex_unlock(&heap_mutex);                              // unlock mutex


}


//------------------------------------------------------- HELPER FUNCTIONS ------------------------------------------------------


// creates and returns a new MemoryBlock of the suitable size
// @param size requested amount of memory
// @return - address of the newly created MemoryBlock on success, otherwise NULL
static MemoryBlock* requestMemory(size_t size) 
{
    long page_size = sysconf(_SC_PAGE_SIZE);    // one page is 4096 bytes (2 power 12)

    if (page_size == -1)
    {
        return NULL;
    }

    if (size > SIZE_MAX - MEM_BLOCK_SIZE - MEM_REGION_SIZE)       // check for integer overflow
    {
        return NULL;        
    }

    size_t required_region_size = size + MEM_BLOCK_SIZE + MEM_REGION_SIZE;

    size_t region_size = MIN_MEM_REGION_SIZE;

    if (required_region_size > MIN_MEM_REGION_SIZE)
    {
        region_size = required_region_size;
    }

    if (region_size > SIZE_MAX - (page_size - 1))
    {
        return NULL;
    }
    
    region_size = ((region_size + (page_size - 1)) / (page_size))* page_size;

    void* region_pointer = mmap(NULL, region_size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);

    if (region_pointer == MAP_FAILED)
    {
        return NULL;
    }

    MemoryRegion* new_region = (MemoryRegion*)region_pointer;
    new_region->size_ = region_size;
    new_region->next_ = head_region;
    new_region->previous_ = NULL;

    if (head_region != NULL)
    {
        head_region->previous_ = new_region;
    }
    head_region = new_region;

    char* new_block_address = (char*)region_pointer + MEM_REGION_SIZE;

    MemoryBlock* new_block = (MemoryBlock*)new_block_address;
    new_block->is_free_ = true;
    new_block->size_ = region_size - MEM_BLOCK_SIZE - MEM_REGION_SIZE;
    new_block->next_ = NULL;
    new_block->previous_ = NULL;
    new_block->region_ = new_region;

    if (head_block == NULL) 
    {
        head_block = new_block;
    }
    else
    {
        tail_block->next_ = new_block;
        new_block->previous_ = tail_block;
    }

    tail_block = new_block;

    return new_block;
}


// Rounds the requested size of payload up to ALIGNMENT
// @param size requested size of payload
// @return aligned size of payload, 0 on overflow
static size_t alignSize(size_t size)
{
    if (size > SIZE_MAX - (ALIGNMENT - 1))
    {
        return 0;
    }

    return ((size + (ALIGNMENT - 1)) / ALIGNMENT) * ALIGNMENT;
}


// Searches the linked list of MemoryBlocks for a free block of the suitable size
// @param requested_size minimum size of the block
// @return address of the MemoryBlock if one was found, otherwise NULL
static MemoryBlock* findFreeBlock(size_t requested_size)
{
    MemoryBlock* current_block = head_block;

    while (current_block != NULL)
    {
        if (current_block->is_free_ == true && current_block->size_ >= requested_size)
        {
            return current_block;
        }

        current_block = current_block->next_;
    }

    return NULL;
}


// Splits the free block into 2 if the block is larger than requested
// @param requested_size aligned requested payload size
// @param large_block address of the free block 
// @return nothing
static void splitLargeBlock(size_t requested_size, MemoryBlock* large_block)
{
    size_t min_remaining_block_size = MEM_BLOCK_SIZE + ALIGNMENT;

    if (requested_size > large_block->size_)
    {
        return;
    }

    if (large_block->size_ - requested_size < min_remaining_block_size)
    {
        return;
    }

    char* new_block_address = (char*)large_block + requested_size + MEM_BLOCK_SIZE;
    MemoryBlock* new_block = (MemoryBlock*)new_block_address;

    new_block->size_ = large_block->size_ - requested_size - MEM_BLOCK_SIZE;
    new_block->is_free_ = true;
    new_block->previous_ = large_block;
    new_block->next_ = large_block->next_;
    new_block->region_ = large_block->region_;

    large_block->next_ = new_block;
    large_block->size_ = requested_size;

    if (new_block->next_ != NULL)
    {
        new_block->next_->previous_ = new_block;
    }
    else
    {
        tail_block = new_block;
    }

}


// Checks whether the received pointer corresponds to an address of a MemoryBlock without metadata
// @param user_pointer pointer to validate
// @return true if valid pointer, otherwise false
static bool validateUserPointer(void* user_pointer)
{
    MemoryBlock* current_block = head_block;

    while (current_block != NULL)
    {
        void* correct_pointer = (char*)current_block + MEM_BLOCK_SIZE;

        if (user_pointer == correct_pointer)
        {
            return true;
        }
        current_block = current_block->next_;
    }
    return false;
}


// Merges two neighbour MemoryBlocks of the same MemoryRegion into one
// @param block_ 1 first MemoryBlock
// @param block_2 second MemoryBlock
// @return nothing
static void mergeBlocks(MemoryBlock* block_1, MemoryBlock* block_2)
{
    if (validateForMerge(block_1, block_2) == false)
    {
        return;
    }

    block_1->size_ = block_1->size_ + block_2->size_ + MEM_BLOCK_SIZE;
    block_1->next_ = block_2->next_;

    if (block_2->next_ != NULL)
    {
        block_2->next_->previous_ = block_1;
    }
    else
    {
        tail_block = block_1;
    }
    
}


// Checks whether two MemoryBlocks can be merged into one
// @param block_ 1 first MemoryBlock
// @param block_2 second MemoryBlock
// @return true or false
static bool validateForMerge(MemoryBlock* block_1, MemoryBlock* block_2)
{
    if (block_1 == NULL || block_2 == NULL)
    {
        return false;
    }

    if (block_1->is_free_ == false || block_2->is_free_ == false)
    {
        return false;
    }

    if (block_1->region_ != block_2->region_)
    {
        return false;
    }

    char* valid_address = (char*)block_1 + block_1->size_ + MEM_BLOCK_SIZE;

    if ((char*)block_2 != valid_address)
    {
        return false;
    }

    if (block_1->next_ != block_2)
    {
        return false;
    }

    return true;

}


// Performs the coalescing of MemoryBlocks around the newly freed block
// @param block newly freed MemoryBlock
// @return address of the new larger MemoryBlock
static MemoryBlock* coalesceBlocks(MemoryBlock* block)
{
    MemoryBlock* current_block = block;

    while (current_block != NULL && validateForMerge(current_block->previous_, current_block))
    {
        MemoryBlock* previous_block = current_block->previous_;
        mergeBlocks(previous_block, current_block);
        current_block = previous_block;
    }

    while (current_block != NULL && validateForMerge(current_block, current_block->next_))
    {
        mergeBlocks(current_block, current_block->next_);
    }


    return current_block;
}


// Unmaps empty memory regions
static void releaseEmptyRegion(MemoryBlock* block)
{
    if (isRegionFree(block) == false)
    {
        return;
    }

    MemoryRegion* region = block->region_;

    size_t region_size = region->size_;

    removeBlockFromList(block);
    removeRegionFromList(region);

    int munmap_result = munmap(region, region_size);

    if (munmap_result == -1)
    {
        restoreBlockAndRegion(block);
    }
}


// Checks whether the whole region of the MemoryBlock is free
// @param block MemoryBlock
// @return true or false
static bool isRegionFree(MemoryBlock* block)
{
    if (block == NULL || block->region_ == NULL)
    {
        return false;
    }

    if (block->is_free_ == false)
    {
        return false;
    }

    MemoryRegion* region = block->region_;

    char* correct_address = (char*)region + MEM_REGION_SIZE;
    if ((char*)block != correct_address)
    {
        return false;
    }

    size_t correct_size = region->size_ - MEM_BLOCK_SIZE - MEM_REGION_SIZE;

    if (block->size_ != correct_size)
    {
        return false;
    }

    return true;
}


// Removes MemoryBlock from the linked list of blocks
// @param block MemoryBlock
// @return nothing
static void removeBlockFromList(MemoryBlock* block)
{
    if (block == NULL)
    {
        return;
    }

    MemoryBlock* previous_block = block->previous_;
    MemoryBlock* next_block = block->next_;

    if (previous_block != NULL)
    {
        previous_block->next_ = next_block;
    }   
    else
    {
        head_block = next_block;
    }

    if (next_block != NULL)
    {
        next_block->previous_ = previous_block;
    }
    else
    {
        tail_block = previous_block;
    }
}


// Removes region from the linked list of regions
// @param region MemoryRegion
// @return nothing
static void removeRegionFromList(MemoryRegion* region)
{
    if (region == NULL)
    {
        return;
    }    

    MemoryRegion* previous_region = region->previous_;
    MemoryRegion* next_region = region->next_;

    if (previous_region != NULL)
    {
        previous_region->next_ = next_region;
    }
    else
    {
        head_region = next_region;
    }

    if (next_region != NULL)
    {
        next_region->previous_ = previous_region;
    }
}


// Inserts previously removed MemoryBlock and the corresponding MemoryRegion into both linked lists.
// Used after failed munmap()
// @param block MemoryBlock
// @return nothing
void restoreBlockAndRegion(MemoryBlock* block)
{
    if (block == NULL || block->region_ == NULL)
    {
        return;
    }

    MemoryRegion* region = block->region_;

    MemoryBlock* previous_block = block->previous_;
    MemoryBlock* next_block = block->next_;

    if (previous_block != NULL)
    {
        previous_block->next_ = block;
    }
    else
    {
        head_block = block;
    }

    if (next_block != NULL)
    {
        next_block->previous_ = block;
    }
    else
    {
        tail_block = block;
    }
    
    MemoryRegion* previous_region = region->previous_;
    MemoryRegion* next_region = region->next_;

    if (previous_region != NULL)
    {
        previous_region->next_ = region;
    }
    else
    {
        head_region = region;
    }

    if (next_region != NULL)
    {
        next_region->previous_ = region;
    }
}