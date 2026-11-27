#ifndef clox_memory_h
#define clox_memory_h
#include "value.h"
#include <stddef.h>

// The reason for using macro insted of function in GROW_ARRAY is so we can pass
// the type in the case of GROW_CAPACITY its just convinience and it strictly
// need not be a macro

// when you pass NULL as the pointer, realloc(NULL, size) behaves exactly like
// malloc(size)
#define ALLOCATE(type, count) (type *)reallocate(NULL, 0, sizeof(type) * count)

#define GROW_CAPACITY(capacity) ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(type, pointer, oldCount, newCount)                          \
  (type *)reallocate(pointer, sizeof(type) * oldCount, sizeof(type) * newCount)

#define FREE(type, pointer) reallocate(pointer, sizeof(type), 0)

#define FREE_ARRAY(type, pointer, oldCount)                                    \
  reallocate(pointer, sizeof(type) * (oldCount), 0)

void collectGarbage();

void *reallocate(void *pointer, size_t oldSize, size_t newSize);
void markObject(Obj *object);
void markValue(Value value);

void freeObjects();

#endif