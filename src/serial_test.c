#ifdef SERIAL_HOST_TEST

#include <stdbool.h>
#include <stdint.h>

#include "serial.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)
#define COM1_DATA 0x3F8
#define COM1_LINE_STATUS 0x3FD
#define TRANSMIT_READY 0x20

static bool ready;
static unsigned int polls;
static unsigned int writes;
static uint8_t last_byte;

uint8_t inb(uint16_t port) {
    if (port == COM1_LINE_STATUS)
        polls++;
    return ready ? TRANSMIT_READY : 0;
}

void outb(uint16_t port, uint8_t value) {
    if (port == COM1_DATA) {
        writes++;
        last_byte = value;
    }
}

int main(void) {
    serial_init();
    writes = 0;
    ready = true;
    serial_putc('a');
    CHECK(polls == 1 && writes == 1 && last_byte == 'a');
    CHECK(serial_dropped_bytes() == 0);

    polls = 0;
    ready = false;
    serial_putc('b');
    CHECK(polls == 10000 && writes == 1 && serial_dropped_bytes() == 1);
    serial_putc('c');
    CHECK(polls == 10001 && writes == 1 && serial_dropped_bytes() == 2);

    ready = true;
    serial_putc('d');
    CHECK(polls == 10002 && writes == 2 && last_byte == 'd');
    CHECK(serial_dropped_bytes() == 2);
    serial_init();
    CHECK(serial_dropped_bytes() == 0);
    return 0;
}

#endif
