#ifndef INCLUDE_PIC_H
#define INCLUDE_PIC_H

#include "types.h"

/* I/O ports for the master PIC (1) and slave PIC (2) */
#define PIC_1          0x20
#define PIC_2          0xA0
#define PIC_1_COMMAND  PIC_1
#define PIC_1_DATA     (PIC_1 + 1)
#define PIC_2_COMMAND  PIC_2
#define PIC_2_DATA     (PIC_2 + 1)

/* Interrupt vectors after remapping */
#define PIC_1_OFFSET   0x20
#define PIC_2_OFFSET   0x28
#define PIC_2_END      (PIC_2_OFFSET + 7)

/* Send the end-of-interrupt command to a PIC's command port */
#define PIC_1_COMMAND_PORT  0x20
#define PIC_2_COMMAND_PORT  0xA0
#define PIC_ACKNOWLEDGE     0x20

/* Initialisation Command Word 1 */
#define PIC_ICW1_ICW4       0x01  /* ICW4 will follow */
#define PIC_ICW1_SINGLE     0x02  /* Single PIC mode */
#define PIC_ICW1_INTERVAL4  0x04  /* Call address interval of 4 */
#define PIC_ICW1_LEVEL      0x08  /* Level-triggered mode */
#define PIC_ICW1_INIT       0x10  /* Start initialisation */

/* Initialisation Command Word 4 */
#define PIC_ICW4_8086        0x01  /* 8086/88 mode */
#define PIC_ICW4_AUTO        0x02  /* Automatic end of interrupt */
#define PIC_ICW4_BUF_SLAVE   0x08  /* Buffered mode, slave PIC */
#define PIC_ICW4_BUF_MASTER  0x0C  /* Buffered mode, master PIC */
#define PIC_ICW4_SFNM        0x10  /* Special fully nested mode */

void pic_remap(s32int offset1, s32int offset2);
void pic_acknowledge(u32int interrupt);

#endif /* INCLUDE_PIC_H */