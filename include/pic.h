#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PIC_MASTER_SPURIOUS_IRQ 7
#define PIC_SLAVE_SPURIOUS_IRQ 15

void pic_init(void);
void pic_unmask(uint8_t irq);
void pic_send_eoi(uint8_t irq);
/* Handle the acknowledgement for a spurious IRQ7 or IRQ15. */
bool pic_handle_spurious_irq(uint8_t irq);
