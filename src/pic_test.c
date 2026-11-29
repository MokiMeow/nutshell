#ifdef PIC_HOST_TEST

#include <stdint.h>

#include "isr.h"
#include "kprintf.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)
#define MASTER 0x20
#define SLAVE 0xA0

static uint8_t master_isr;
static uint8_t slave_isr;
static uint16_t ports[4];
static uint8_t values[4];
static unsigned int writes;
static unsigned int callbacks;

uint8_t inb(uint16_t port) {
    return port == MASTER ? master_isr : slave_isr;
}

void outb(uint16_t port, uint8_t value) {
    if (writes < 4) {
        ports[writes] = port;
        values[writes] = value;
    }
    writes++;
}

void io_wait(void) {
}

int kprintf(const char *format, ...) {
    (void)format;
    return 0;
}

static void receive(struct interrupt_frame *frame) {
    (void)frame;
    callbacks++;
}

int main(void) {
    struct interrupt_frame frame = {0};
    irq_register_handler(7, receive);
    irq_register_handler(15, receive);

    frame.vector = 32 + 7;
    irq_handler(&frame);
    CHECK(writes == 2 && ports[0] == MASTER && ports[1] == MASTER);
    CHECK(values[0] == 0x0B && values[1] == 0x0A);
    CHECK(irq_spurious_count(7) == 1 && irq_delivery_count(7) == 0);

    writes = 0;
    frame.vector = 32 + 15;
    irq_handler(&frame);
    CHECK(writes == 3 && ports[0] == SLAVE && ports[1] == SLAVE && ports[2] == MASTER);
    CHECK(values[0] == 0x0B && values[1] == 0x0A && values[2] == 0x62);
    CHECK(irq_spurious_count(15) == 1 && irq_delivery_count(15) == 0);
    CHECK(callbacks == 0);

    writes = 0;
    slave_isr = 0x80;
    irq_handler(&frame);
    CHECK(writes == 4 && ports[2] == SLAVE && ports[3] == MASTER);
    CHECK(values[2] == 0x20 && values[3] == 0x20);
    CHECK(irq_spurious_count(15) == 1 && irq_delivery_count(15) == 1);
    CHECK(callbacks == 1);

    writes = 0;
    master_isr = 0x80;
    frame.vector = 32 + 7;
    irq_handler(&frame);
    CHECK(writes == 3 && ports[2] == MASTER && values[2] == 0x20);
    CHECK(irq_spurious_count(7) == 1 && irq_delivery_count(7) == 1);
    CHECK(callbacks == 2);
    return 0;
}

#endif
