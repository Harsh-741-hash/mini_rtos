/* run.py checks that this text arrives complete and in order. */

#include "test.h"
#include "uart.h"

int main(void)
{
    test_start();

    for (int i = 0; i < 5000; i++) {
        uart_putc((char)('0' + i % 10));
    }
    uart_puts("\n");
    uart_put_hex(0x0123ABCDu);
    uart_puts("\n");
    uart_put_dec(0);
    uart_puts(" ");
    uart_put_dec(1090);
    uart_puts(" ");
    uart_put_dec(4294967295u);
    uart_puts("\n");

    test_pass();
}
