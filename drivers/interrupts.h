#ifndef INCLUDE_INTERRUPTS
#define INCLUDE_INTERRUPTS

#include "types.h"

/* The limit and base address loaded by the lidt instruction. */
struct IDT {
    u16int size;       /* Size of the table in bytes minus one */
    u32int address;    /* Address of the first descriptor */
} __attribute__((packed));

/* One 8-byte entry in the Interrupt Descriptor Table. */
struct IDTDescriptor {
    u16int offset_low;        /* Bits 0–15 of the handler address */
    u16int segment_selector;  /* Selects the kernel code segment */
    u8int reserved;           /* Must be zero */
    u8int type_and_attr;      /* Gate type, privilege level and present bit */
    u16int offset_high;       /* Bits 16–31 of the handler address */
} __attribute__((packed));

/* Saved registers, listed from lowest to highest stack address. */
struct cpu_state {
    u32int edi;
    u32int esi;
    u32int ebp;
    u32int edx;
    u32int ecx;
    u32int ebx;
    u32int eax;
} __attribute__((packed));

/* The keyboard interrupt stub pushes zero for error_code. */
struct stack_state {
    u32int error_code;
    u32int eip;
    u32int cs;
    u32int eflags;
} __attribute__((packed));

/* C functions */
void interrupt_handler(struct cpu_state cpu, u32int interrupt,
                       struct stack_state stack);
void interrupts_install_idt(void);

char getc(void); /* Read one character from normal kernel code with interrupts enabled. */
int readline(char *buf, int size); /* Read an edited line. Size includes room for the terminating '\0'. */

/* Assembly routines */
void load_idt(u32int idt_address);
void interrupt_handler_33(void);
void interrupt_handler_14(void);

#endif /* INCLUDE_INTERRUPTS */