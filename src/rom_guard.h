#ifndef ROM_GUARD_H
#define ROM_GUARD_H
#include <stddef.h>
#include <setjmp.h>
extern jmp_buf guard_jmp;
extern volatile int guard_loading;
extern size_t guard_failed;
#endif
