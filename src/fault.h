#ifndef FAULT_H
#define FAULT_H

/* Called after a fault has been reported. Halts by default; the tests
   replace it so a fault ends the run instead of hanging. */
void fault_stop(void);

#endif
