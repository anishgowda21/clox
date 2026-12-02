#ifndef clox_object_h
#define clox_object_h
#include "chunk.h"
#include "table.h"
#include "value.h"
#include <stdint.h>

#define OBJ_TYPE(value) (AS_OBJ(value)->type)

#define IS_BOUND_METHOD(value) isObjType(value, OBJ_BOUND_METHOD)
#define IS_CLASS(value) isObjType(value, OBJ_CLASS)
#define IS_CLOSURE(value) isObjType(value, OBJ_CLOSURE)
#define IS_FUNCTION(value) isObjType(value, OBJ_FUNCTION)
#define IS_INSTANCE(value) isObjType(value, OBJ_INSTANCE)
#define IS_NATIVE(value) isObjType(value, OBJ_NATIVE)
#define IS_STRING(value) isObjType(value, OBJ_STRING)

#define AS_BOUND_METHOD(value) ((ObjBoundMethod *)AS_OBJ(value))
#define AS_CLASS(value) ((ObjClass *)AS_OBJ(value))
#define AS_CLOSURE(value) ((ObjClosure *)AS_OBJ(value))
#define AS_FUNCTION(value) ((ObjFunction *)AS_OBJ(value))
#define AS_INSTANCE(value) ((ObjInstance *)AS_OBJ(value))
#define AS_NATIVE(value) (((ObjNative *)AS_OBJ(value))->function)
#define AS_STRING(value) ((ObjString *)AS_OBJ(value)) // Explained below.

#define AS_CSTRING(value) (((ObjString *)AS_OBJ(value))->chars)

typedef enum {
  OBJ_BOUND_METHOD,
  OBJ_CLASS,
  OBJ_CLOSURE,
  OBJ_FUNCTION,
  OBJ_INSTANCE,
  OBJ_NATIVE,
  OBJ_STRING,
  OBJ_UPVALUE,
} ObjType;

struct Obj {
  ObjType type;
  bool isMarked;
  struct Obj *next;
};

typedef struct {
  Obj obj;
  int arity;
  int upvalueCount;
  Chunk chunk;
  ObjString *name;
} ObjFunction;

// NativeFn is a pointer (*) to a function that takes (int, Value*) and returns
// Value.

/*
Putting typedef in front turns NativeFn from a variable into a type name for
that kind of pointer.

A simpler example

typedef int (*BinaryOp)(int a, int b);

int add(int a, int b) { return a + b; }

BinaryOp op = add;     // op now points at add
int r = op(2, 3);      // calls add, r == 5
*/
typedef Value (*NativeFn)(int argCount, Value *args);

typedef struct {
  Obj obj;
  NativeFn function;
} ObjNative;

struct ObjString {
  Obj obj;
  int length;
  char *chars;
  uint32_t hash;
};

typedef struct ObjUpvalue {
  Obj obj;
  Value *location;
  Value closed;
  struct ObjUpvalue *next;
} ObjUpvalue;

typedef struct {
  Obj obj;
  ObjFunction *function;
  ObjUpvalue **upvalues;
  int upvalueCount;
} ObjClosure;

typedef struct {
  Obj obj;
  ObjString *name;
  Table methods;
} ObjClass;

typedef struct {
  Obj obj;
  ObjClass *klass;
  Table fields;
} ObjInstance;

typedef struct {
  Obj obj;
  Value receiver;
  ObjClosure *method;
} ObjBoundMethod;

ObjBoundMethod *newBoundMethod(Value receiver, ObjClosure *method);
ObjClass *newClass(ObjString *name);
ObjClosure *newClosure(ObjFunction *function);
ObjFunction *newFunction();
ObjInstance *newInstance(ObjClass *klass);
ObjNative *newNative(NativeFn function);
ObjString *takeString(char *chars, int length);
ObjString *copyString(const char *chars, int length);
ObjUpvalue *newUpvalue(Value *slot);
void printObject(Value value);

static inline bool isObjType(Value value, ObjType type) {
  // Inline: hint to the compiler: “this is small, consider pasting its body at
  // each call site instead of making a real function call.”
  return IS_OBJ(value) && AS_OBJ(value)->type == type;
}

#endif

/*
Chap: 19
Imagine a house with a name tag stuck on the front door.

The house is the whole ObjString.
The name tag is the Obj part (the type field).
The tag is always at the very front, right at the door.

Now, “the address of the house” and “the address of the front door” are the same
spot. You’re standing in the same place either way.

A pointer to the struct and a pointer to its first field point to the same place
in memory.

So you can go back and forth:

House → door: you have a pointer to the whole ObjString. Treat it as an Obj*,
and you’re looking at just the name tag. (Nothing moved, you just look at less.)

Door → house: you have an Obj*. If you know the house behind it really is an
ObjString, treat it as an ObjString*, and now you can see everything: length,
chars, all of it.

Since every Obj<type> struct starts with Obj obj;, the type field is always at
the same spot, so you can read it without knowing what kind of object you have.
Once you know the type, you cast to the matching struct and access the rest.


Pop quiz: Why not just put the body of this function right in the macro? What’s
different about this one compared to the others? (from book)

so basically this macro as double call to the value and macros are not functions
so compiler litrally copy pastes the code inside the macro to the place where
its called. Hence a call like IS_STRING(pop()) will become

        (IS_OBJ(pop()) && AS_OBJ(pop())->type == OBJ_STRING)
                ^^^^^            ^^^^^
        pops one value       pops a DIFFERENT value
so pop happens twice if we call a function then we pass a one time pop to it and
it safely does the comparison
*/