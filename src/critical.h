#ifndef CRITICAL_H
#define CRITICAL_H

#include <stdint.h>

/* Code between enter and exit cannot be interrupted, so no other task can run
   in the middle of it. Keep it short: the tick is held up too.

       uint32_t state = critical_enter();
       shared++;
       critical_exit(state);

   Exit puts interrupts back the way enter found them, so these can nest.
   A task_yield() inside takes effect at the outermost exit. */

static inline uint32_t critical_enter(void)
{
    uint32_t state;
    __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(state) : : "memory");
    return state;
}

static inline void critical_exit(uint32_t state)
{
    /* The ISB lets anything that was held up run now, not a little later. */
    __asm__ volatile("msr primask, %0\n isb" : : "r"(state) : "memory");
}

#endif
