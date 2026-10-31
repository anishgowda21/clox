
#include "table.h"
#include "memory.h"
#include "object.h" // IWYU pragma: keep
#include <stdint.h>

#define TABLE_MAX_LOAD 0.75

void initTable(Table *table) {
  table->count = 0;
  table->capacity = 0;
  table->entries = NULL;
}

/*
This function is the real core of the hash table. It’s responsible for taking a
key and an array of buckets, and figuring out which bucket the entry belongs in.

We’ll use findEntry() both to look up existing entries in the hash
table and to decide where to insert new ones.
*/
static Entry *findEntry(Entry *entries, int capacity, ObjString *key) {
  /*
    First, we use modulo to map the key’s hash
    code to an index within the array’s bounds. That gives us a bucket index
    where, ideally, we’ll be able to find or place the entry.
  */
  uint32_t index = key->hash % capacity;
  for (;;) {
    Entry *entry = &entries[index];
    if (entry->key == key || entry->key == NULL) {
      return entry;
    }

    index = (index + 1) % capacity;
  }
}

static void adjustCapacity(Table *table, int capacity) {
  Entry *entries = ALLOCATE(Entry, capacity);
  for (int i = 0; i < capacity; i++) {
    /*
    entries[i]->key same as (*(entries + i)).key

    entries + i doesn’t mean “address plus i bytes”. It means “address plus i
    Entries”. The compiler multiplies by sizeof(Entry) for you.
    address of entries[i] = base + i * sizeof(Entry)

    typedef struct {
    ObjString *key;   // pointer: 8 bytes on 64-bit
    Value value;      // type tag + union payload: 16 bytes
    } Entry;

    If the array starts at 3000, the slots sit at:
    entries[0] -> 3000   (bytes 3000..3023)
    entries[1] -> 3024   (bytes 3024..3047)
    entries[2] -> 3048   (bytes 3048..3071)
...
    */

    entries[i].key = NULL;
    entries[i].value = NIL_VAL;
  }

  // We walk through the old array front to back. Any time we find a non-empty
  // bucket, we insert that entry into the new array.(more down in file bottom)
  for (int i = 0; i < table->capacity; i++) {
    Entry *entry = &table->entries[i];
    if (entry->key == NULL)
      continue;

    Entry *dest = findEntry(entries, capacity, entry->key);
    dest->key = entry->key;
    dest->value = entry->value;
  }
  FREE_ARRAY(Entry, table->entries, table->capacity);
  table->entries = entries;
  table->capacity = capacity;
}

bool tableSet(Table *table, ObjString *key, Value value) {
  /*
    This is how we manage the table’s load factor. We don’t
    grow when the capacity is completely full. Instead, we grow the array before
    then, when the array becomes at least 75% full.
  */

  if (table->count + 1 > table->capacity * TABLE_MAX_LOAD) {
    int capacity = GROW_CAPACITY(table->capacity);
    adjustCapacity(table, capacity);
  }

  Entry *entry = findEntry(table->entries, table->capacity, key);
  bool isNewKey = entry->key == NULL;
  if (isNewKey)
    table->count++;

  entry->key = key;
  entry->value = value;
  return isNewKey;
}

bool tableGet(Table *table, ObjString *key, Value *value) {
  if (table->count == 0)
    return false;

  Entry *entry = findEntry(table->entries, table->capacity, key);
  if (entry->key == NULL)
    return false;

  *value = entry->value;
  return true;
}

void tableAddAll(Table *from, Table *to) {
  for (int i = 0; i < from->capacity; i++) {
    Entry *entry = &from->entries[i];
    if (entry->key != NULL) {
      tableSet(to, entry->key, entry->value);
    }
  }
}

void freeTable(Table *table) {
  /*
  freeTable only frees the array of Entry structs. It doesn’t touch the
  ObjStrings or the heap objects inside Values

  entries array              heap objects
┌────────────────────┐
│ key ───────────────┼──► ObjString "x"      (also on vm.objects list)
│ value (obj ptr) ───┼──► ObjFunction ...    (also on vm.objects list)
└────────────────────┘

Every ObjString and every other heap object was linked into vm.objects when it
was created by allocateObject. Ownership belongs to that list, and freeObjects()
frees each one exactly once at shutdown.

What freeTable does own

Only the entries array itself, the block that adjustCapacity allocated with
ALLOCATE(Entry, capacity). So it frees exactly that block, using the capacity as
the old size, and then resets the table to an empty state with initTable so it’s
safe to reuse or free again.
  */
  FREE_ARRAY(Entry, table->entries, table->capacity);
  initTable(table);
}

/*
Back when we were doing a dynamic array, we could just use realloc() and let
the C standard library copy everything over. That doesn’t work for a hash table.
Remember that to choose the bucket for each entry, we take its hash key modulo
the array size. That means that when the array size changes, entries may end up
in different buckets.
*/