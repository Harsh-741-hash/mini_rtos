/* Fails on purpose: run.py must report it as a failure. */

#include "test.h"

int main(void)
{
    test_start();
    CHECK(1 + 1 == 3);
    test_pass();
}
