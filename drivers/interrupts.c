#include "interrupts.h"
#include "pic.h"
#include "io.h"
#include "keyboard.h"
#include "hardware_interrupt_enabler.h"
#include "framebuffer.h"

#define INTERRUPTS_DESCRIPTOR_COUNT 256
#define INTERRUPTS_KEYBOARD 33
#define INPUT_BUFFER_SIZE 256

static u8int input_buffer[INPUT_BUFFER_SIZE];
static u8int buffer_index = 0;           /* Next slot to write. */
static u8int read_index = 0;             /* Next unread slot. */
static volatile u32int BUFFER_COUNT = 0; /* Number of unread characters. */

struct IDTDescriptor idt_descriptors[INTERRUPTS_DESCRIPTOR_COUNT];
struct IDT idt;

void interrupts_init_descriptor(s32int index, u32int address)
{
    idt_descriptors[index].offset_high = (address >> 16) & 0xFFFF; // offset bits 16..31
    idt_descriptors[index].offset_low = (address & 0xFFFF);        // offset bits 0..15

    idt_descriptors[index].segment_selector = 0x08; // The second (code) segment selector in GDT.
    idt_descriptors[index].reserved = 0x00;         // Reserved.

    /*
       Bit:     | 31          16 | 15 | 14 13 | 12 | 11         8 | 7      0 |
       Content: | offset high    | P  | DPL   | S  | D and GateType | reserved |

       P   If the handler is present in memory (1 = present, 0 = not present).
       DPL Descriptor Privilege Level, the privilege level the handler can
           be called from (0, 1, 2, 3).
       S   Storage Segment. Set to 0 for interrupt gates.
       D   Size of gate (1 = 32 bits, 0 = 16 bits).
    */
    idt_descriptors[index].type_and_attr = (0x01 << 7) |              // P
                                          (0x00 << 6) | (0x00 << 5) | // DPL
                                          0xe;                        // 32-bit interrupt gate
}

void interrupts_install_idt()
{
    interrupts_init_descriptor(INTERRUPTS_KEYBOARD, (u32int) interrupt_handler_33);

    idt.address = (u32int) &idt_descriptors;
    idt.size = sizeof(idt_descriptors) - 1;
    load_idt((u32int) &idt);

    pic_remap(PIC_1_OFFSET, PIC_2_OFFSET);

    // Unmask keyboard interrupt (IRQ1)
    outb(PIC_1_DATA, inb(PIC_1_DATA) & ~(1 << 1));
}

char getc(void)
{
    char ch;

    // Keep the keyboard handler from changing the count while we check it.
    __asm__ volatile ("cli" ::: "memory");

    while (BUFFER_COUNT == 0) {
        // Enable interrupts and sleep, then disable them again before rechecking.
        __asm__ volatile ("sti\n\thlt\n\tcli" ::: "memory");
    }

    ch = (char) input_buffer[read_index];
    read_index = (read_index + 1) % INPUT_BUFFER_SIZE;
    BUFFER_COUNT--;

    enable_hardware_interrupts();
    return ch;
}

/* Read an edited line into the caller's buffer. Size includes the final '\0'. */
int readline(char *buf, int size)
{
    int length = 0;
    char ch;

    if (buf == 0 || size <= 0) {
        return -1;
    }

    while (1) {
        ch = getc();

        if (ch == '\n') {
            buf[length] = '\0';
            fb_newline();
            return length;
        }

        if (ch == '\b') {
            /* Only erase a character entered on this line. */
            if (length > 0) {
                length--;
                fb_backspace();
            }
        } else if (ch == 27) {
            /* Escape clears the screen and starts the line again. */
            fb_clear();
            length = 0;
        } else if (ch >= ' ' && ch <= '~' && length < size - 1) {
            /* Keep one byte free for '\0' and echo each accepted character. */
            buf[length] = ch;
            length++;
            write(&ch, 1);
        }
    }
}

/* Interrupt handlers ********************************************************/

void interrupt_handler(__attribute__((unused)) struct cpu_state cpu,
                       u32int interrupt,
                       __attribute__((unused)) struct stack_state stack)
{
    u8int input;
    u8int ascii;

    switch (interrupt) {
        case INTERRUPTS_KEYBOARD:
            while ((inb(0x64) & 1)) {
                input = keyboard_read_scan_code();

                // Only process if it's not a break code
                if (!(input & 0x80)) {
                    if (input <= KEYBOARD_MAX_ASCII) {
                        ascii = keyboard_scan_code_to_ascii(input);

                        if (ascii != 0 && BUFFER_COUNT < INPUT_BUFFER_SIZE) {
                            input_buffer[buffer_index] = ascii;
                            buffer_index = (buffer_index + 1) % INPUT_BUFFER_SIZE;
                            BUFFER_COUNT++;
                        }
                    }
                }
            }

            pic_acknowledge(interrupt);
            break;

        default:
            break;
    }
}