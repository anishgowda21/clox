#ifndef clox_chunk_h
#define clox_chunk_h

#include "value.h"
#include <stdint.h>

typedef enum {
  OP_CONSTANT,
  OP_RETURN,
} OpCode;

typedef struct {
  int count;
  int capacity;
  uint8_t *code;
  ValueArray constants;
} Chunk;
// EG:  [ OP_CONSTANT, 0, OP_CONSTANT, 1, OP_ADD, OP_PRINT, OP_RETURN ]
// Where 0 and 1 means is go to slot 0 of the constants array and load that
// value.

void initChunk(Chunk *chunk);
void freeChunk(Chunk *chunk);
void writeChunk(Chunk *chunk, uint8_t byte);
int addConstant(Chunk *chunk, Value value);
#endif