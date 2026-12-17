// LeviLamina refuses to load a mod that does not use its allocator
// (it looks for the exported ll_memory_operator_overrided). The header is
// empty unless LL_MEMORY_OPERATORS is defined, and must be in one file only.
#define LL_MEMORY_OPERATORS
#include "ll/api/memory/MemoryOperators.h"
