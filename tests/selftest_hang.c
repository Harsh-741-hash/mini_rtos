/* Never finishes on purpose: run.py must stop it and report a hang. */

#include "test.h"

int main(void)
{
    test_start();
    for (;;) {
    }
}
