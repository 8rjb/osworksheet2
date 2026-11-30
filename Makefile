CC = gcc

# Chapter 3's C compiler flags.
CFLAGS = -m32 -nostdlib -nostdinc -fno-builtin -fno-stack-protector \
         -nostartfiles -nodefaultlibs -Wall -Wextra -Werror -c

# Compile for a freestanding kernel linked at a fixed address.
CFLAGS += -ffreestanding -fno-pie -I.

C_OBJECTS = source/kernel.o \
            drivers/framebuffer.o \
            drivers/pic.o \
            drivers/interrupts.o \
            drivers/keyboard.o

OBJECTS = loader.o $(C_OBJECTS) \
          drivers/io.o \
          drivers/interrupt_handlers.o \
          drivers/interrupt_asm.o \
          drivers/hardware_interrupt_enabler.o

# GCC records the headers used by each C file in a matching .d file.
DEPS = $(C_OBJECTS:.o=.d)

all: os.iso

loader.o: source/loader.asm
	nasm -f elf $< -o $@
	cp $@ source/loader.o

%.o: %.c
	$(CC) $(CFLAGS) -MMD -MP $< -o $@

drivers/%.o: drivers/%.s
	nasm -f elf $< -o $@

kernel.elf: $(OBJECTS) source/link.ld
	ld -T ./source/link.ld -melf_i386 $(OBJECTS) -o $@

iso/boot/kernel.elf: kernel.elf
	cp $< $@

iso/boot/grub/stage2_eltorito: /opt/os/stage2_eltorito
	cp $< $@

os.iso: iso/boot/kernel.elf iso/boot/grub/stage2_eltorito iso/boot/grub/menu.lst
	genisoimage -R \
	            -b boot/grub/stage2_eltorito \
	            -no-emul-boot \
	            -boot-load-size 4 \
	            -A os \
	            -input-charset utf8 \
	            -quiet \
	            -boot-info-table \
	            -o os.iso \
	            iso

run: os.iso
	qemu-system-i386 -display curses -monitor telnet:127.0.0.1:59045,server,nowait -serial none -boot d -cdrom os.iso -m 32 -d cpu -D logQ.txt
clean:
	rm -f $(OBJECTS) $(DEPS) source/loader.o kernel.elf iso/boot/kernel.elf os.iso

.PHONY: all run clean

-include $(DEPS)