#ifndef clox_compiler_h
#define clox_compiler_h

#include "object.h"
#include <stdbool.h>
#define UINT8_COUNT (UINT8_MAX + 1)

ObjFunction *compile(const char *source);
void markCompilerRoots();
#endif