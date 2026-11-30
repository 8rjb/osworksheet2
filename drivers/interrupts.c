#include "interrupts.h"
#include "pic.h"
#include "io.h"
#include "framebuffer.h"
#include "keyboard.h"

#define INTERRUPTS_DESCRIPTOR_COUNT 256
#define INTERRUPTS_KEYBOARD 33
#define INPUT_BUFFER_SIZE 256

u8int input_buffer[INPUT_BUFFER_SIZE];
u8int buffer_index = 0;

struct IDTDescriptor idt_descriptors[INTERRUPTS_DESCRIPTOR_COUNT];
struct IDT idt;

u32int BUFFER_COUNT;

static unsigned int typed_on_line = 0;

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
                        if (ascii != 0) {
                            char ch = (char) ascii;

                            if (ch == '\b') {
                                if (typed_on_line > 0) {
                                    fb_backspace();
                                    typed_on_line--;
                                }
                            } else if (ch == '\n') {
                                fb_newline();
                                typed_on_line = 0;
                            } else if (ch == 27) {
                                // Escape clears the screen
                                fb_clear();
                                typed_on_line = 0;
                            } else if (ch >= ' ' && ch <= '~') {
                                write(&ch, 1);
                                typed_on_line++;
                            }
                        }
                    }
                }

                buffer_index = (buffer_index + 1) % INPUT_BUFFER_SIZE;
            }

            pic_acknowledge(interrupt);
            break;

        default:
            break;
    }
}