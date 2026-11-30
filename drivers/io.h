#ifndef INCLUDE_IO_H
#define INCLUDE_IO_H

/* Send one byte to the given I/O port. Defined in io.s. */
void outb(unsigned short port, unsigned char data);

/* Read one byte from the given I/O port. Defined in io.s. */
unsigned char inb(unsigned short port);

#endif /* INCLUDE_IO_H */