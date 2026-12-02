#include "object.h"
#include "chunk.h"
#include "common.h"
#include "memory.h"
#include "table.h"
#include "value.h"
#include "vm.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*
This macro may look unnessary and yes code will work if we pass the size
directly to allocateObject, But this macro does 2 things for us

1) Avoids the repetition of the type name

ObjString* string = (ObjString*)allocateObject(sizeof(ObjString), OBJ_STRING);
                                |
                                v
ObjString* string = ALLOCATE_OBJ(ObjString, OBJ_STRING);


2) It handles the cast for you
allocateObject returns a plain Obj*, because it’s one function serving every
object type. To use the result as an ObjString* you have to cast it. The macro
does (type *) automatically, so you can’t forget it or cast to the wrong type.

ObjFunction* function = ALLOCATE_OBJ(ObjFunction, OBJ_FUNCTION);
ObjClosure*  closure  = ALLOCATE_OBJ(ObjClosure,  OBJ_CLOSURE);
ObjInstance* instance = ALLOCATE_OBJ(ObjInstance, OBJ_INSTANCE);


copyString allocates a heap buffer for the characters (length + 1 bytes, the
extra one for '\0'), copies the text in, and adds the terminator.

allocateString gets that buffer’s address and the length.

allocateObject allocates one block the size of a whole ObjString, sets type =
OBJ_STRING in the header part, and returns it as an Obj*.

The ALLOCATE_OBJ macro casts that Obj* to ObjString*.Same address, now viewed as
the bigger struct.

allocateString fills in length and chars, then returns the string.

there’s no separate “Obj with type OBJ_STRING” that gets enlarged. It’s a single
block the size of ObjString. allocateObject just happens to only look at the
first part (the Obj header) when it sets type. The rest of the block is
allocated but not yet filled in until allocateString does it.

ObjString block                 char buffer
┌──────┬────────┬────────┐      ┌───┬───┬───┬───┬────┐
│ type │ length │ chars ─┼────► │ h │ i │ ! │...│ \0 │
└──────┴────────┴────────┘      └───┴───┴───┴───┴────┘
 (fixed size)                    (length + 1 bytes)

*/
#define ALLOCATE_OBJ(type, ObjectType)                                         \
  (type *)allocateObject(sizeof(type), ObjectType)

static Obj *allocateObject(size_t size, ObjType type) {
  Obj *object = (Obj *)reallocate(NULL, 0, size);
  object->type = type;
  object->isMarked = false;
  object->next = vm.objects;
  vm.objects = object;
#ifdef DEBUG_LOG_GC
  printf("%p allocate %zu for %d\n", (void *)object, size, type);
#endif
  return object;
}

ObjBoundMethod *newBoundMethod(Value receiver, ObjClosure *method) {
  ObjBoundMethod *bound = ALLOCATE_OBJ(ObjBoundMethod, OBJ_BOUND_METHOD);
  bound->receiver = receiver;
  bound->method = method;
  return bound;
}

ObjClass *newClass(ObjString *name) {
  ObjClass *klass = ALLOCATE_OBJ(ObjClass, OBJ_CLASS);
  klass->name = name;
  initTable(&klass->methods);
  return klass;
}

ObjClosure *newClosure(ObjFunction *function) {
  ObjUpvalue **upvalues = ALLOCATE(ObjUpvalue *, function->upvalueCount);
  for (int i = 0; i < function->upvalueCount; i++) {
    upvalues[i] = NULL;
  }
  ObjClosure *closure = ALLOCATE_OBJ(ObjClosure, OBJ_CLOSURE);
  closure->function = function;
  closure->upvalues = upvalues;
  closure->upvalueCount = function->upvalueCount;
  return closure;
}

ObjFunction *newFunction() {
  ObjFunction *function = ALLOCATE_OBJ(ObjFunction, OBJ_FUNCTION);
  function->arity = 0;
  function->upvalueCount = 0;
  function->name = NULL;
  initChunk(&function->chunk);
  return function;
}

ObjInstance *newInstance(ObjClass *klass) {
  ObjInstance *instance = ALLOCATE_OBJ(ObjInstance, OBJ_INSTANCE);
  instance->klass = klass;
  initTable(&instance->fields);
  return instance;
}

ObjNative *newNative(NativeFn function) {
  ObjNative *native = ALLOCATE_OBJ(ObjNative, OBJ_NATIVE);
  native->function = function;
  return native;
}

// Allocating the string obj
static ObjString *allocateString(char *chars, int length, uint32_t hash) {
  ObjString *string = ALLOCATE_OBJ(ObjString, OBJ_STRING);
  string->length = length;
  string->chars = chars;
  string->hash = hash;
  push(OBJ_VAL(string));
  tableSet(&vm.strings, string, NIL_VAL);
  pop();
  return string;
}

// FNV-1a
static uint32_t hashString(const char *key, int length) {
  uint32_t hash = 2166136261u;
  for (int i = 0; i < length; i++) {
    hash ^= (uint8_t)key[i];
    hash *= 16777619;
  }
  return hash;
}

// We just take the allocated string and pass along
ObjString *takeString(char *chars, int length) {
  uint32_t hash = hashString(chars, length);
  ObjString *interned = tableFindString(&vm.strings, chars, length, hash);
  if (interned != NULL) {
    FREE_ARRAY(char, chars, length + 1);
    return interned;
  }
  return allocateString(chars, length, hash);
}

ObjString *copyString(const char *chars, int length) {
  uint32_t hash = hashString(chars, length);
  ObjString *interned = tableFindString(&vm.strings, chars, length, hash);
  if (interned != NULL)
    return interned;
  char *heapChars = ALLOCATE(char, length + 1);
  memcpy(heapChars, chars, length);
  heapChars[length] = '\0';
  return allocateString(heapChars, length, hash);
}

ObjUpvalue *newUpvalue(Value *slot) {
  ObjUpvalue *upvalue = ALLOCATE_OBJ(ObjUpvalue, OBJ_UPVALUE);
  upvalue->location = slot;
  upvalue->closed = NIL_VAL;
  upvalue->next = NULL;
  return upvalue;
}

static void printFunction(ObjFunction *function) {
  if (function->name == NULL) {
    printf("<script>");
    return;
  }
  printf("<fn %s>", function->name->chars);
}

void printObject(Value value) {
  switch (OBJ_TYPE(value)) {
  case OBJ_BOUND_METHOD:
    printFunction(AS_BOUND_METHOD(value)->method->function);
    break;
  case OBJ_CLASS:
    printf("%s", AS_CLASS(value)->name->chars);
    break;
  case OBJ_CLOSURE:
    printFunction(AS_CLOSURE(value)->function);
    break;
  case OBJ_FUNCTION:
    printFunction(AS_FUNCTION(value));
    break;
  case OBJ_INSTANCE:
    printf("%s instance", AS_INSTANCE(value)->klass->name->chars);
    break;
  case OBJ_NATIVE:
    printf("<native fn>");
    break;
  case OBJ_STRING:
    printf("%s", AS_CSTRING(value));
    break;
  case OBJ_UPVALUE:
    printf("upvalue");
    break;
  }
}