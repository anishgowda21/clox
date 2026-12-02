
#include "table.h"
#include "memory.h"
#include "object.h" // IWYU pragma: keep
#include "value.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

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
  uint32_t index =
      key->hash & (capacity - 1); // CPU can process this more effiently then %
  Entry *tombstone = NULL;
  for (;;) {
    Entry *entry = &entries[index];
    if (entry->key == NULL) {
      if (IS_NIL(entry->value)) {
        /*
        If we reach a truly empty entry, then the key isn’t present. In that
        case, if we have passed a tombstone, we return its bucket instead of the
        later empty one. If we’re calling findEntry() in order to insert a node,
        that lets us treat the tombstone bucket as empty and reuse it for the
        new entry.
        */
        return tombstone != NULL ? tombstone : entry;
      } else {
        // The first time we pass a tombstone, we store it in this local
        // variable:
        if (tombstone == NULL)
          tombstone = entry;
      }
    } else if (entry->key == key) {
      return entry;
    }

    index = (index + 1) & (capacity - 1);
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

  /*
    When we resize the array, we allocate a new array and re-insert all of the
    existing entries into it. During that process, we don’t copy the tombstones
    over. They don’t add any value since we’re rebuilding the probe sequences
    anyway, and would just slow down lookups. That means we need to recalculate
    the count since it may change during a resize. So we clear it out:
  */
  table->count = 0;
  for (int i = 0; i < table->capacity; i++) {
    Entry *entry = &table->entries[i];
    if (entry->key == NULL)
      continue;

    Entry *dest = findEntry(entries, capacity, entry->key);
    dest->key = entry->key;
    dest->value = entry->value;
    // each time we find a non-tombstone entry, we increment it.
    table->count++;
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
  // we increment the count during insertion only if the new entry goes into an
  // entirely empty bucket. Reson being we do not reduce count on delete so we
  // are essently reusing the old space so no need to increse count
  if (isNewKey && IS_NIL(entry->value))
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

ObjString *tableFindString(Table *table, const char *chars, int length,
                           uint32_t hash) {
  if (table->count == 0)
    return NULL;

  uint32_t index = hash & (table->capacity - 1);
  for (;;) {
    Entry *entry = &table->entries[index];
    if (entry->key == NULL) {
      if (IS_NIL(entry->value))
        return NULL;
    } else if (entry->key->length == length && entry->key->hash == hash &&
               memcmp(entry->key->chars, chars, length) == 0) {
      return entry->key;
    }

    index = (index + 1) & (table->capacity - 1);
  }
}

bool tableDelete(Table *table, ObjString *key) {
  if (table->count == 0)
    return false;

  Entry *entry = findEntry(table->entries, table->capacity, key);
  if (entry->key == NULL)
    return false;

  entry->key = NULL;
  entry->value = BOOL_VAL(true);
  return true;
}

void markTable(Table *table) {
  for (int i = 0; i < table->capacity; i++) {
    Entry *entry = &table->entries[i];
    markObject((Obj *)entry->key);
    markValue(entry->value);
  }
}

void tableRemoveWhite(Table *table) {
  for (int i = 0; i < table->capacity; i++) {
    Entry *entry = &table->entries[i];
    if (entry->key != NULL && !entry->key->obj.isMarked) {
      tableDelete(table, entry->key);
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