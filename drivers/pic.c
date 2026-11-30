#include "pic.h"
#include "io.h"

void pic_remap(s32int offset1, s32int offset2)
{
    /* Start initialisation on both controllers. */
    outb(PIC_1_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);
    outb(PIC_2_COMMAND, PIC_ICW1_INIT | PIC_ICW1_ICW4);

    /* Give each controller its first CPU interrupt number. */
    outb(PIC_1_DATA, (u8int) offset1);
    outb(PIC_2_DATA, (u8int) offset2);

    /* The slave is connected to IRQ2 on the master. */
    outb(PIC_1_DATA, 1 << 2);
    outb(PIC_2_DATA, 2);

    outb(PIC_1_DATA, PIC_ICW4_8086);
    outb(PIC_2_DATA, PIC_ICW4_8086);

    /* Mask every IRQ until the keyboard gate is ready. */
    outb(PIC_1_DATA, 0xFF);
    outb(PIC_2_DATA, 0xFF);
}

void pic_acknowledge(u32int interrupt)
{
    if (interrupt < PIC_1_OFFSET || interrupt > PIC_2_END) {
        return;
    }

    if (interrupt >= PIC_2_OFFSET) {
        outb(PIC_2_COMMAND, PIC_ACKNOWLEDGE);
    }

    outb(PIC_1_COMMAND, PIC_ACKNOWLEDGE);
}