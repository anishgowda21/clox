#ifndef clox_table_h
#define clox_table_h

#include "value.h"
#include <stdint.h>
// Functions and classes go in the value slot, not the key. The key is just the
// name you use to look them up, and names are always strings.

typedef struct {
  ObjString *key;
  Value value;
} Entry;

typedef struct {
  int count;
  int capacity;
  Entry *entries;
} Table;

void initTable(Table *table);
void freeTable(Table *table);
bool tableSet(Table *table, ObjString *key, Value value);
bool tableGet(Table *table, ObjString *key, Value *value);
bool tableDelete(Table *table, ObjString *key);
void tableAddAll(Table *from, Table *to);
ObjString *tableFindString(Table *table, const char *chars, int length,
                           uint32_t hash);
void tableRemoveWhite(Table *table);
void markTable(Table *table);
#endif