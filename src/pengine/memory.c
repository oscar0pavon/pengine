#include "memory.h"
#include <stdlib.h>
#include <string.h>
#include "log.h"

#include <stdbool.h>

bool memory_lock;

int memory_used;
int memory_marker;
int previous_marker;
int actual_free_memory;
int engine_memory_capacity;

void* engine_memory;


StackMemory vertex_memory;
StackMemory engine_stack_memory;

PoolMemory arrays_memory;

// VERY IMPORTANT
bool pe_init_memory(int size_bytes){
    if(size_bytes <= 0){
        LOG("ERROR pe_init_memory: size_bytes must be > 0\n");
        return false;
    }
    engine_memory = malloc(size_bytes);
    if(engine_memory == NULL){
        LOG("ERROR pe_init_memory: can not allocate %i bytes\n", size_bytes);
        return false;
    }
    memset(engine_memory,0,size_bytes);
    engine_memory_capacity = size_bytes;
    actual_free_memory = size_bytes;
    memory_marker = 0;
    memory_used = 0;
    return true;
}


void* allocate_stack_memory(StackMemory* stack, int bytes_size){
    if(stack->available > bytes_size){

        int expanded_size_bytes = bytes_size + 16;
        unsigned long int raw_memory = (unsigned long int)(stack->memory + stack->marker);

        int mask = (16 - 1);
        unsigned long int misalignment = (raw_memory & mask);
        unsigned long int adjustment = 16 - misalignment;

        unsigned long int aligned_adress = raw_memory + adjustment;

        stack->used += expanded_size_bytes;
        stack->available -= expanded_size_bytes;
        //void* allocated_memory = &stack->memory[stack->marker];
        stack->previous_marker = stack->marker;
        stack->marker += expanded_size_bytes;
        return (void*)aligned_adress;
    }   
    LOG("ERROR allocating stack memory\n");
    return NULL;
}



void free_stack_to_market(StackMemory* stack){
    stack->used += stack->marker;
    stack->available += stack->marker;
    stack->used -= stack->marker;
}

void* allocate_memory(int size){
    if(memory_lock==true){
        LOG("Memory locket\n");
    }
    while(memory_lock){}

    memory_lock = true;
    if(actual_free_memory > size){
        memory_used += size;
        actual_free_memory -= size;
        void* allocated_memory = (engine_memory + memory_marker);
        previous_marker = memory_marker;
        memory_marker += size;
        memory_lock = false;
        return allocated_memory;
    }   
    LOG("ERROR engine memory\n");
   
    return NULL;
}

void* allocate_stack_memory_alignmed(int bytes_size, int alignment){
    int expanded_size_bytes = bytes_size + alignment;
    void* allocated = allocate_memory(expanded_size_bytes);

    //INFO out of memory has to come back out as NULL. aligning a NULL return
    //instead produced (void*)alignment - a small non-NULL address that every
    //caller's null check waved through and then wrote to
    if(allocated == NULL)
        return NULL;

    unsigned long int raw_memory = (unsigned long int)allocated;

    int mask = (alignment - 1);
    unsigned long int misalignment = (raw_memory & mask);
    unsigned long int adjustment = alignment - misalignment;

    unsigned long int aligned_adress = raw_memory + adjustment;
    return (void*)aligned_adress;
}

void clear_engine_memory(){
    free(engine_memory);
}

void engine_memory_free_to_marker(int marker){
    memory_used += memory_marker - marker;
    actual_free_memory += memory_marker - marker;
    memory_marker -= memory_marker - marker;
}   

int engine_memory_mark(){
    return memory_marker;
}
