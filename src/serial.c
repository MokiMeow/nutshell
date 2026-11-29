/* COM1 (0x3F8) 8250/16550 UART driver — just enough to print text.
 * QEMU exposes this as a host stream (`-serial stdio`), which is how the
 * kernel talks to your terminal and to CI before there is a screen driver. */

#include <stdbool.h>
#include <stdint.h>
#include "serial.h"

#ifdef SERIAL_HOST_TEST
uint8_t inb(uint16_t port);
void outb(uint16_t port, uint8_t value);
#else
#include "io.h"
#endif

#define COM1 0x3F8
#define TX_POLL_LIMIT 10000U

static bool tx_stalled;
static uint64_t dropped_bytes;

void serial_init(void) {
    tx_stalled = false;
    dropped_bytes = 0;
    outb(COM1 + 1, 0x00); /* disable interrupts */
    outb(COM1 + 3, 0x80); /* enable DLAB (set baud divisor) */
    outb(COM1 + 0, 0x03); /* divisor low  = 3  -> 38400 baud */
    outb(COM1 + 1, 0x00); /* divisor high = 0 */
    outb(COM1 + 3, 0x03); /* 8 bits, no parity, one stop bit */
    outb(COM1 + 2, 0xC7); /* enable FIFO, clear, 14-byte threshold */
    outb(COM1 + 4, 0x0B); /* IRQs enabled, RTS/DSR set */
}

static bool tx_ready(void) {
    return inb(COM1 + 5) & 0x20; /* line status: transmit holding empty */
}

void serial_putc(char c) {
    /* Early boot and fault paths cannot depend on timer interrupts. */
    unsigned int polls = tx_stalled ? 1 : TX_POLL_LIMIT;
    while (polls-- != 0) {
        if (tx_ready()) {
            tx_stalled = false;
            outb(COM1, (uint8_t)c);
            return;
        }
    }
    tx_stalled = true;
    dropped_bytes++;
}

uint64_t serial_dropped_bytes(void) {
    return dropped_bytes;
}

void serial_puts(const char *s) {
    for (; *s; s++) {
        if (*s == '\n')
            serial_putc('\r');
        serial_putc(*s);
    }
}
