#include <stdbool.h>
#include <stdint.h>

#include "pic.h"

#ifdef PIC_HOST_TEST
uint8_t inb(uint16_t port);
void outb(uint16_t port, uint8_t value);
void io_wait(void);
#else
#include "io.h"
#endif

#define PIC_MASTER_COMMAND 0x20
#define PIC_MASTER_DATA 0x21
#define PIC_SLAVE_COMMAND 0xA0
#define PIC_SLAVE_DATA 0xA1
#define PIC_EOI 0x20
#define PIC_SPECIFIC_EOI 0x60
#define PIC_READ_IRR 0x0A
#define PIC_READ_ISR 0x0B
#define PIC_LAST_LINE_ACTIVE (1U << 7)
#define PIC_ICW1_INIT 0x10
#define PIC_ICW1_ICW4 0x01
#define PIC_ICW4_8086 0x01
#define PIC_MASTER_OFFSET 32
#define PIC_SLAVE_OFFSET 40
#define PIC_MASTER_CASCADE_IRQ 2
#define PIC_SLAVE_IDENTITY 2
#define PIC_ALL_MASKED 0xFF

void pic_init(void) {
    outb(PIC_MASTER_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);
    io_wait();
    outb(PIC_SLAVE_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);
    io_wait();

    outb(PIC_MASTER_DATA, PIC_MASTER_OFFSET);
    io_wait();
    outb(PIC_SLAVE_DATA, PIC_SLAVE_OFFSET);
    io_wait();

    outb(PIC_MASTER_DATA, 1 << PIC_MASTER_CASCADE_IRQ);
    io_wait();
    outb(PIC_SLAVE_DATA, PIC_SLAVE_IDENTITY);
    io_wait();

    outb(PIC_MASTER_DATA, PIC_ICW4_8086);
    io_wait();
    outb(PIC_SLAVE_DATA, PIC_ICW4_8086);
    io_wait();

    outb(PIC_MASTER_DATA, PIC_ALL_MASKED);
    outb(PIC_SLAVE_DATA, PIC_ALL_MASKED);
}

void pic_unmask(uint8_t irq) {
    uint16_t port;
    uint8_t line;
    uint8_t mask;

    if (irq < 8) {
        port = PIC_MASTER_DATA;
        line = irq;
    } else if (irq < 16) {
        port = PIC_SLAVE_DATA;
        line = irq - 8;
        pic_unmask(PIC_MASTER_CASCADE_IRQ);
    } else {
        return;
    }

    mask = inb(port) & (uint8_t)~(1U << line);
    outb(port, mask);
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 8)
        outb(PIC_SLAVE_COMMAND, PIC_EOI);
    outb(PIC_MASTER_COMMAND, PIC_EOI);
}

bool pic_handle_spurious_irq(uint8_t irq) {
    if (irq != PIC_MASTER_SPURIOUS_IRQ && irq != PIC_SLAVE_SPURIOUS_IRQ)
        return false;

    uint16_t command_port = irq == PIC_MASTER_SPURIOUS_IRQ
        ? PIC_MASTER_COMMAND : PIC_SLAVE_COMMAND;
    outb(command_port, PIC_READ_ISR);
    bool active = (inb(command_port) & PIC_LAST_LINE_ACTIVE) != 0;
    outb(command_port, PIC_READ_IRR);
    if (active)
        return false;

    /* A spurious slave interrupt still made the master cascade active. */
    if (irq == PIC_SLAVE_SPURIOUS_IRQ)
        outb(PIC_MASTER_COMMAND, PIC_SPECIFIC_EOI | PIC_MASTER_CASCADE_IRQ);
    return true;
}
