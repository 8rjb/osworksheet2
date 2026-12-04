# Worksheet 2 - Operating Systems

In this worksheet I am developing a small 32-bit operating system. In part 1, I build a small kernel in assembly which is loaded by the GRUB bootloader. This kernel is then extended to call functions written in C, and then displays text on screen using a framebuffer.

A makefile automates the steps to assemble and link the kernel, and then packages it with the bootloader into a bootable iso image. QEMU is used as a virtual machine to boot the imge, where the CPU state is logged into a text file.

## Directory structure:
```text
.
├── .gitignore
├── Makefile
├── README.md
├── drivers/
├── source/
│   ├── loader.asm
│   └── link.ld
├── iso/
│   └── boot/
│       ├── kernel.elf
│       └── grub/
│           ├── menu.lst
│           └── stage2_eltorito
├── loader.o
├── kernel.elf
├── os.iso
└── logQ.txt
```
The `iso` directory contains all the files that will be packaged into the bootable disc image. `source` contains the kernel source files, such as `loader.asm`, and the linker script `linker.ld`


## Part 1

### Task 1

In Worksheet 1, my C driver called `asm_main` and received a return value when the assembly routine finished. For Task 1, GRUB loads my kernel into memory and starts running it directly. The kernel puts `0xCAFEBABE` into the `EAX` register, then enters an infinite loop. I use QEMU’s CPU log to check that execution reached my code.

#### Multiboot header

I place a Multiboot header at the beginning of the `.text` section in `source/loader.asm` so GRUB can recognise the kernel.

```nasm
MAGIC_NUMBER equ 0x1BADB002
FLAGS        equ 0x0
CHECKSUM     equ -MAGIC_NUMBER

section .text
align 4
    dd MAGIC_NUMBER
    dd FLAGS
    dd CHECKSUM
```

The magic number identifies the header, and `FLAGS` is zero because I leave the optional flags unset. GRUB checks that the magic number, flags and checksum add up to zero in 32-bit arithmetic. With the flags set to zero, the checksum is the negative of the magic number. Each `dd` writes one 32-bit value into the file, so these three fields take up 12 bytes.

GRUB expects the complete header within the first 8 KiB of `kernel.elf`, starting at a file offset divisible by four. The `align 4` directive tells NASM to insert padding if needed to put the header on a 4-byte boundary. 

#### Linking the kernel at 1 MiB

After NASM assembles `loader.asm` into `loader.o`, I use GNU `ld` with `source/link.ld` to decide where the kernel’s sections will go in memory. These are the lines that set the starting address and entry point.

```ld
ENTRY(loader)

SECTIONS {
    . = 0x00100000;

    .text ALIGN(0x1000) : {
        *(.text)
    }

    /* Other sections follow. */
}
```

The `.` in the script is the linker’s location counter. Setting it to `0x00100000` starts the kernel layout at 1 MiB, above the low-memory region used by GRUB itself, the BIOS and memory-mapped I/O. The `*(.text)` line collects the input `.text` sections from the object files into the output `.text` section.

`ALIGN(0x1000)` places the output `.text` section on a 4 KiB boundary. 

In the assembly, `global loader` makes the `loader` label visible to the linker. `ENTRY(loader)` then records the address of that label as the ELF entry point. The `.text` section starts at 1 MiB with the header, and execution starts at the `loader` label after it.

These are the commands used to assemble and link the Task 1 kernel from the repository root.

```sh
nasm -f elf source/loader.asm -o loader.o
ld -m elf_i386 -T source/link.ld loader.o -o kernel.elf
```

I can check the resulting ELF file with `readelf`. The ELF header shows the entry point, the program headers show the load addresses, and the section headers show where `.text` begins in the file.

```sh
readelf -l -S kernel.elf
```

![Task 1 ELF entry point and load address](images/task1_readelf_entrypoint.png)

#### Building and booting the ISO

The `Makefile` automates the build. It assembles and links the kernel, copies `kernel.elf` into `iso/boot/`, and uses `genisoimage` to package the `iso/` directory into `os.iso`. The image includes GRUB’s boot file, `stage2_eltorito`, and its configuration file, `menu.lst`.

```sh
make
make run
```
The Makefile can also be used with the `run` command which boots the OS in QEMU using `qemu-system-i386 -nographic -boot d -cdrom os.iso -m 32 \
    -d cpu -D logQ.txt`


![Task 1 ISO build](images/task1_isobuildsuccess.png)

QEMU boots the ISO as a virtual CD-ROM, and the BIOS starts GRUB from stage2_eltorito. GRUB reads menu.lst to find /boot/kernel.elf, checks its Multiboot header and uses the ELF program headers to load it into memory. It then jumps to the entry point at loader, where mov writes 0xCAFEBABE into EAX.

![Task 1 boot in QEMU](images/task1_boot.png)

#### Checking the value in EAX

At `loader`, I write `0xCAFEBABE` to `EAX`. The jump then repeats indefinitely without changing the register.

```nasm
loader:
    mov eax, 0xCAFEBABE

.loop:
    jmp .loop
```

The QEMU command for this task boots `os.iso` as a CD-ROM and saves the CPU trace to `logQ.txt`. The `-d cpu` option enables CPU-state logging, and `-D logQ.txt` sets the output file.

```sh
qemu-system-i386 -nographic -boot d -cdrom os.iso -m 32 \
    -d cpu -D logQ.txt
```

After closing QEMU, I search the log for the first line containing the expected register value.

```sh
grep -i -m 1 'EAX=cafebabe' logQ.txt
```

A line containing `EAX=cafebabe` confirms that the emulated CPU executed the instruction in my kernel.


![Task 1 EAX contains CAFEBABE](images/task1_eaxcafebabe.png)

### Task 2

GRUB still loads the kernel and jumps to `loader` as in Task 1. Once `loader` starts, I set up a stack and call three functions from `source/kernel.c`. In Worksheet 1 my C driver called assembly. Here the assembly code makes the calls, passes the arguments and reads the results.

#### Setting up the stack

I use the stack setup from Chapter 3 of *The Little Book of OS Development*. In `source/loader.asm`, I reserve 4096 bytes in `.bss` and set `ESP` before the first function call.

```nasm
KERNEL_STACK_SIZE equ 4096
```

```nasm
section .bss
    align 4
    kernel_stack:
        resb KERNEL_STACK_SIZE
```

```nasm
mov esp, kernel_stack + KERNEL_STACK_SIZE
```

GRUB leaves `ESP` undefined. The kernel needs a valid stack before it can push arguments or execute `call`, which also pushes a return address. `kernel_stack` marks the low end of the reserved space. I add 4096 to point `ESP` just above that space because the x86 stack grows toward lower addresses. The first push moves `ESP` down before writing to memory.

The book’s `align 4` gives the stack block 4-byte alignment in assembly. In `source/link.ld`, `.bss ALIGN(0x1000)` places the output `.bss` section on a 4 KiB boundary. In this build `kernel_stack` is at the start of `.bss`, at `0x00101000`. The initial `ESP` is therefore `0x00102000`, which is also divisible by 16. Using `.bss` reserves the stack in memory without storing 4096 bytes of stack contents in `kernel.elf`.

#### Passing arguments and getting results back

I use Chapter 3’s `sum_of_three` example in `source/kernel.c`. My two additional functions are `difference`, which subtracts its second argument from its first, and `square`, which multiplies its argument by itself.

```c
int sum_of_three(int arg1, int arg2, int arg3)
{
    return arg1 + arg2 + arg3; /* compiler returns this int in EAX */
}
```

In `source/loader.asm`, `extern sum_of_three` tells NASM that the function is defined in another object file. I declare `difference` and `square` the same way. This is the call to `sum_of_three(1, 2, 3)`.

```nasm
sub esp, 4           ; Reserve 4 bytes of padding
push dword 3         ; Third argument
push dword 2         ; Second argument
push dword 1         ; First argument
call sum_of_three
add esp, 16          ; Remove the arguments and padding
mov esi, eax         ; Save the returned value for the QEMU trace
```

The 32-bit C calling convention passes these arguments on the stack from right to left. When the C function starts, `[ESP]` holds the return address pushed by `call`, and `[ESP+4]` holds the first argument. Each argument takes four bytes, so the three arguments and four bytes of padding use 16 bytes in total. This keeps `ESP` aligned just before `call`. The function returns its integer result in `EAX`, and `ret` removes the return address. My assembly then removes the arguments and padding with `add esp, 16`.

I save the sum in `ESI` and the difference in `EDI`. C functions preserve those registers across calls, so the earlier results are still there when `square` returns. I leave the final result in `EAX` and enter `.loop`, which keeps the values available in the CPU trace.

#### Compiling and linking the C code

I extended the `Makefile` to compile `source/kernel.c` into `source/kernel.o`. GCC uses `-m32` so the C object matches the 32-bit assembly object, and `-c` stops after compilation. The `-ffreestanding` flag tells GCC that this code runs without the usual hosted C environment, and `-fno-pie` disables position-independent executable code generation.

```makefile
source/kernel.o: source/kernel.c
	$(CC) $(CFLAGS) $< -o $@

kernel.elf: loader.o source/kernel.o source/link.ld
	ld -T ./source/link.ld -melf_i386 loader.o source/kernel.o -o kernel.elf
```

GNU `ld` links both object files and resolves the assembly calls to the C function addresses. `ENTRY(loader)` in `source/link.ld` still sets the ELF entry point. From the repository root, I build the ELF and use `nm` to check the function, stack and loop addresses.

```sh
make kernel.elf
nm -n kernel.elf | grep -E ' (loader(\.loop)?|sum_of_three|difference|square|kernel_stack)$'
```

![Task 2 kernel build and symbol addresses](images/task2_build&symbols.png)

#### Checking the results in QEMU

From the repository root, I run `make run` to build the ISO and boot it in QEMU. After the kernel reaches its loop, I exit QEMU with **Ctrl+A**, then **x**. 

```sh
make run
```

```sh
grep -i -B 2 -m 1 '^EIP=00100042 ' logQ.txt
```

| Function call | Expected result | Value in the QEMU trace |
| --- | ---: | --- |
| `sum_of_three(1, 2, 3)` | `6` | `ESI=00000006` |
| `difference(7, 10)` | `-3` | `EDI=fffffffd` |
| `square(9)` | `81` | `EAX=00000051` |

QEMU shows the registers in hexadecimal. `fffffffd` is the 32-bit representation of `-3`, and `51` in hexadecimal is `81` in decimal. 


![Task 2 C function results in the QEMU CPU trace](images/task2_results.png)

### Task 3

In Task 2, I used the QEMU CPU trace to check the values returned by my C functions. For Task 3, I add a VGA text-mode framebuffer driver so the kernel can display text and numbers on screen. GRUB still enters the kernel at `loader` in `source/loader.asm`. After the calls to `sum_of_three`, `difference` and `square`, the loader calls `framebuffer_test()` in `source/kernel.c` using the stack from Task 2.

```nasm
    call framebuffer_test

.loop:
    jmp .loop
```

#### Writing one character to the framebuffer

The VGA text screen has 80 columns and 25 rows, giving 2000 character cells. Each cell occupies two bytes. The first stores the character and the second stores its colour attribute. In `drivers/framebuffer.c`, I use a `char` pointer to access these bytes at the start of VGA text memory.

```c
char *fb = (char *) 0x000B8000;
```

For the top-left cell, `fb[0]` holds the character and `fb[1]` holds its colour. The next cell starts at `fb[2]`, so `fb_write_cell()` takes a byte offset of `2 * n` for cell number `n`.

My first test used the two calls shown below. `fb_write_cell(0, 'A', FB_GREEN, FB_DARK_GREY)` writes `A` to the top-left cell, and `fb_move_cursor(80)` moves the cursor to the first cell of the second row.

![Task 3 first character test in source/kernel.c](images/task3_first_character_testcode.png)

Chapter 4’s `fb_write_cell()` example packs the two colours the wrong way round. It shifts the foreground value, green (`2`), into the background field and puts dark grey (`8`) in the foreground field. This produces `0x28`, which is why the first screenshot shows a dark `A` on a green background. I fixed this in `drivers/framebuffer.c` by shifting `bg` left four bits and keeping `fg` in the low four bits. With the same arguments, my corrected function stores `0x82`.

```c
fb[i] = c;
fb[i + 1] = ((bg & 0x0F) << 4) | (fg & 0x0F);
```

![Task 3 first output showing A on a green background and the cursor below it](images/task3_first_character.png)

GRUB’s boot text is still visible because this first test only overwrites one cell.

#### Moving the hardware cursor

Writing a character changes the contents of screen memory. To move the visible cursor, `fb_move_cursor()` sends a **cell number** to the VGA controller. This explains why the first test passes `80` to move down one row, even though that row starts at byte offset `160` in framebuffer memory.

The controller accepts the position one byte at a time. I write `14` to port `0x3D4` to select the high cursor byte, then send its value to port `0x3D5`. I repeat this with register `15` for the low byte. For cell 80 (`0x0050`), the two data bytes are `0x00` and `0x50`.

The C driver uses `outb()`, declared in `drivers/io.h` and implemented in `drivers/io.s`, to send each byte.

```nasm
outb:
    mov al, [esp + 8]
    mov dx, [esp + 4]
    out dx, al
    ret
```

As in Task 2, `[esp]` holds the return address. The first argument at `[esp + 4]` supplies the port number, which I load into `DX`. The second argument at `[esp + 8]` supplies the data byte, which I load into `AL`. `out dx, al` sends the byte to that port, and `ret` returns to the C caller.

#### Writing a buffer and scrolling

I use `cursor_pos` to track the cell where the driver will write next. My `write(buf, len)` function writes exactly `len` characters, so `write("AB", 2)` writes `A` and `B` and leaves the cursor after `B`. For each character, `write_at()` converts the cell number to the byte offset needed by `fb_write_cell()`.

```c
fb_write_cell(pos * 2, c, foreground, background);
```

After each write, I increment `cursor_pos`. Advancing from cell 79 to cell 80 takes the next character onto the second row. Advancing from cell 1999 reaches the end of the screen, so `write()` calls `scroll()` before updating the hardware cursor.

Each row occupies `80 * 2 = 160` bytes. To scroll, I copy rows 1 to 24 up by one row, including their colour bytes. The loop works from the top down so each source row is read before it gets overwritten. I then set `cursor_pos` to cell 1920, the start of the bottom row, and fill that row with spaces in the current colours.

#### Building the driver and running QEMU

I extended the `Makefile` to compile `drivers/framebuffer.c` with GCC and assemble `drivers/io.s` with NASM. GNU `ld` links `loader.o`, `source/kernel.o`, `drivers/framebuffer.o` and `drivers/io.o` into `kernel.elf` using `source/link.ld`.

From the repository root, I build the ISO and boot it in QEMU.

```sh
make
make run
```

The `run` target now uses `-display curses`, which lets me see the VGA text screen in my terminal over SSH. It also opens the QEMU monitor on port 45454.

```sh
qemu-system-i386 -display curses -monitor telnet::45454,server,nowait \
    -serial mon:stdio -boot d -cdrom os.iso -m 32 -d cpu -D logQ.txt
```

I can close QEMU from a second terminal on the same server by running `telnet localhost 45454` and entering `quit` at the monitor prompt.

#### Adding the framebuffer functions

I declare the following functions in `drivers/framebuffer.h` so the kernel can position and print text without calculating framebuffer offsets itself.

| Function | What it does |
| --- | --- |
| `fb_move(x, y)` | Checks the coordinates, calculates the cell number as `y * 80 + x` and moves the hardware cursor. An out-of-range coordinate leaves the cursor where it was. |
| `fb_set_colour(fg, bg)` | Sets the foreground and background for subsequent writes. Cells already on screen keep their existing colours. |
| `fb_clear()` | Fills all 2000 cells with spaces in the current colours, then returns the cursor to `(0, 0)`. |
| `fb_print(text)` | Counts the characters up to `'\0'` and passes that length to `write()`. |
| `fb_print_number(number)` | Prints an unsigned integer in decimal. For `81`, it first prints `8` through a recursive call with `81 / 10`, then writes the final digit using `'0' + (81 % 10)`. |

#### Checking the output in QEMU

In `framebuffer_test()`, I first print `This text should be cleared`. I then call `fb_set_colour(15, 1)` to select white text on blue, followed by `fb_clear()`. Setting the colours before clearing gives every cell the blue background. Clearing also returns the cursor to the top-left corner, where I print `Task 3`.

```c
fb_move(5, 2);
fb_print("Cell ");
fb_print_number(165);
```

Coordinates start at zero, so column 5 on row 2 is cell `(2 * 80) + 5 = 165`. The `C` in `Cell` is therefore written at byte offset `330` and its colour at offset `331`.

I then set the foreground to `FB_GREEN`, keep the blue background and move to `(5, 4)`. I print `Square of 9 = ` and pass `square(9)` to `fb_print_number()`. The `81` on screen comes from calling my Task 2 function again and printing its return value.

![Task 3 framebuffer output showing Task 3, Cell 165 and Square of 9 = 81](images/task3_framebuffer_api.png)

For the scrolling test, I print `This row should move up` at `(0, 24)`, then move to `(79, 24)`, the bottom-right cell. A busy-wait loop briefly leaves the label visible before `fb_print("XY")` runs.

Writing `X` fills cell 1999 and advances `cursor_pos` to 2000, which triggers the scroll. The label and `X` move up together to row 23. `Y` is then written at the start of the newly cleared bottom row. The final screenshot shows `X` at the far right of the second-last row, `Y` at the bottom left and the cursor one cell to its right.

![Task 3 scrolling test showing X on the second-last row and Y at the bottom left](images/task3_scrollingtest.png)

## Part 2

### Task 1 - Displaying keyboard input

In Part 1, the text on screen came from calls I wrote into `framebuffer_test()`. For Part 2, I use the same framebuffer driver to display characters as I type them. A keypress raises a hardware interrupt, which causes the CPU to run my keyboard handler. The handler reads a scan code, converts it to a character and passes it to the framebuffer.

#### Reading from an I/O port

In Part 1, I used `outb()` to send bytes to the VGA cursor controller. To read from the keyboard controller, I add `inb()` to `drivers/io.s` and declare it in `drivers/io.h` as `unsigned char inb(unsigned short port)`.

```nasm
inb:
    mov dx, [esp + 4]
    in al, dx
    ret
```

As with `outb()`, `[esp]` holds the return address and `[esp + 4]` holds the first argument. `mov dx, [esp + 4]` loads the port number into `DX`. The `in` instruction reads one byte from that port into `AL`, the low eight bits of `EAX`. This is the `unsigned char` value returned to C.

I also add `drivers/types.h` to define the integer types used by the new drivers. In this 32-bit build, `u8int` holds one byte, `u16int` holds two bytes and `u32int` holds four bytes. I use `u8int` for a keyboard scan code and `u32int` for the address of an interrupt handler.

#### Mapping the keyboard to interrupt 33

The keyboard is connected to IRQ1 on the master Programmable Interrupt Controller (PIC). In `drivers/pic.c`, my `pic_remap()` function sets the master PIC's starting interrupt number to `0x20` and the slave's to `0x28`. This places hardware interrupts above the interrupt numbers reserved for CPU exceptions. With the master starting at `0x20`, keyboard IRQ1 becomes `0x20 + 1 = 0x21`, which is **interrupt 33**.

I configure the slave on the master's IRQ2 line, select 8086 mode on both controllers and write `0xFF` to both interrupt masks. A set bit masks that IRQ. Once the keyboard handler is installed and the PICs have been remapped, I clear bit 1 of the master mask in `drivers/interrupts.c`.

```c
outb(PIC_1_DATA, inb(PIC_1_DATA) & ~(1 << 1));
```

`inb()` reads the current mask, `& ~(1 << 1)` clears the keyboard bit, and `outb()` writes the result back. The mask goes from `11111111` (`0xFF`) to `11111101` (`0xFD`). Counting from bit 0 on the right, IRQ1 is the only line enabled.

#### Installing the Interrupt Descriptor Table

The PIC supplies interrupt number 33. The Interrupt Descriptor Table (IDT) tells the CPU which code to run for that number. In `drivers/interrupts.h`, I use a packed `struct IDTDescriptor` to match the eight-byte layout the CPU expects. In `drivers/interrupts.c`, I reserve 256 entries and initialise entry 33 with the address of my assembly routine `interrupt_handler_33`.

```c
interrupts_init_descriptor(INTERRUPTS_KEYBOARD, (u32int) interrupt_handler_33);

idt.address = (u32int) &idt_descriptors;
idt.size = sizeof(idt_descriptors) - 1;
load_idt((u32int) &idt);
```

The descriptor stores the low and high 16 bits of the handler address in separate fields. I use `0x08` as the kernel code-segment selector and `0x8E` for the attributes, marking the entry as a present, ring-0, 32-bit interrupt gate.

The table occupies `256 * 8 = 2048` bytes. The CPU expects the offset of the last byte, so I set `idt.size` to `2047`. In `drivers/interrupt_handlers.s`, `load_idt` gets the address of `idt` from `[esp + 4]`. The instruction `lidt [eax]` reads six bytes at that address. Packing keeps the two-byte limit and four-byte table address directly next to each other.

#### Passing the interrupt from assembly to C

In `drivers/interrupt_asm.s`, `no_error_code_interrupt_handler 33` creates the `interrupt_handler_33` entry point. The CPU saves `EFLAGS`, `CS` and `EIP` when it takes the keyboard interrupt. The keyboard interrupt supplies no error code, so my assembly stub pushes a zero into the error-code slot, pushes `33`, and jumps to `common_interrupt_handler`.

The common handler pushes `EAX`, `EBX`, `ECX`, `EDX`, `EBP`, `ESI` and `EDI` before calling `interrupt_handler()` in C. Because the stack grows towards lower addresses, `EDI` is the last register pushed and the first saved register in memory. This is why my `struct cpu_state` starts with `edi` and ends with `eax`.

After C returns, the assembly pops the registers in reverse order. `add esp, 8` skips the two four-byte values my stub pushed, leaving `ESP` pointing at the saved `EIP`. `iret` then restores `EIP`, `CS` and `EFLAGS` so execution can resume.

#### Converting a scan code into a character

The keyboard controller uses two ports here. Bit 0 of the status byte at `0x64` tells me whether data is available. While that bit is set, my C interrupt handler calls `keyboard_read_scan_code()` in `drivers/keyboard.c`, which reads one byte from data port `0x60`.

For example, pressing the **A** key produces scan code `0x1E`. The handler checks that bit 7 is clear and that the code is within `KEYBOARD_MAX_ASCII` (`83`, or `0x53`) before passing it to `keyboard_scan_code_to_ascii()`. The driver's US QWERTY switch maps `0x1E` to lowercase `'a'`. Releasing the same key produces `0x9E`. Its high bit is set, so releasing A does not print a second character.

For a printable character, I use the same one-byte write that I used for each digit in `fb_print_number()` in Part 1.

```c
write(&ch, 1);
typed_on_line++;
```

`&ch` gives `write()` the address of the character and `1` gives it the exact length. The framebuffer writes the character in the current colours and advances the cursor. Once the handler has read the available bytes, it calls `pic_acknowledge(interrupt)`. For IRQ1, this sends the end-of-interrupt command `0x20` to the master PIC so it can deliver another keyboard interrupt.

#### Building and checking the kernel

I extended the root `Makefile` to compile the PIC, interrupt and keyboard C files with GCC and assemble the interrupt routines with NASM. The C rule uses `-MMD -MP` to generate dependency files, which Make includes so changes to a header rebuild the C objects that use it. GNU `ld` links the objects with `source/link.ld`, using `loader` as the entry point.

From the repository root, I check that the assembly keyboard entry point and the C functions are present in the linked kernel.

```sh
make kernel.elf
nm -n kernel.elf | grep -E ' (interrupt_handler_33|interrupt_handler|keyboard_read_scan_code|keyboard_scan_code_to_ascii)$'
```

In the screenshot, Make reports that `kernel.elf` is up to date. `nm` shows all four symbols in the text section. In this build, the assembly entry point `interrupt_handler_33` is at `0x00100ba7`. Splitting that address gives `0x0010` for `offset_high` and `0x0ba7` for `offset_low` in IDT entry 33. The C function it calls, `interrupt_handler`, has its own address at `0x00100780`.

![Linked kernel showing the assembly interrupt entry point, C handler and keyboard functions](images/part2/task1_kernel_symbols.png)

#### Enabling interrupts and testing the first keypresses

GRUB still enters my kernel at `loader` in `source/loader.asm`. I use `cli` to keep maskable hardware interrupts disabled during setup and `cld` to clear the direction flag before calling C. After setting `ESP` to the top of my 4096-byte stack, `and esp, -16` aligns it to a 16-byte boundary. The loader runs the three arithmetic calls from Part 1, then runs the keyboard setup.

```nasm
    call keyboard_test
    call interrupts_install_idt
    call enable_hardware_interrupts

.loop:
    hlt
    jmp .loop
```

`keyboard_test()` in `source/kernel.c` selects white text on blue with `fb_set_colour(15, 1)` and clears the screen. `interrupts_install_idt()` loads the IDT, remaps the PICs and unmasks IRQ1. Only then does `enable_hardware_interrupts()` execute `sti`. The CPU waits at `hlt` between keypresses because the handler checks port `0x64` when an interrupt arrives. After the handler returns, `jmp .loop` takes the CPU back to `hlt`.

I boot the ISO using `make run`. The current `run` target uses `-display curses` so I can see the VGA screen in my SSH terminal. It disables serial output with `-serial none` and opens the QEMU monitor on `127.0.0.1:59045`.

For the first input test, I type `abc`. The three characters appear in order on the first row, with the cursor one cell after `c`.

![Keyboard input showing abc on the first row with the cursor after c](images/part2/task1_keyboard_input.png)

#### Handling Backspace, Enter and scrolling

In `drivers/interrupts.c`, `typed_on_line` counts the printable characters entered since the last Enter or screen clear. When the keyboard driver returns `'\b'` for Backspace, I call `fb_backspace()` if the count is greater than zero, then decrement it. In `drivers/framebuffer.c`, `fb_backspace()` moves `cursor_pos` back one cell, overwrites that cell with a space using `write_at()`, and moves the hardware cursor to the erased cell.

Enter produces `'\n'`. I call `fb_newline()` to move to column zero of the next row, then reset the line count. My framebuffer calculates the new cell position as follows.

```c
cursor_pos = ((cursor_pos / FB_COLUMNS) + 1) * FB_COLUMNS;
```

For example, after `ab` the cursor is at cell 2. Integer division gives `2 / 80 = 0`, so the next row starts at cell `(0 + 1) * 80 = 80`. Starting from `abc`, I press Backspace to remove `c`, press Enter and type `cat`. The screenshot shows `ab` on the first row, `cat` on the second, and the cursor at the start of the third row after another Enter.

![Backspace and Enter test showing ab above cat and the cursor on the third row](images/part2/task1_backspace_enter.png)

Pressing Enter from the bottom row calculates cell `2000`, one past the last visible cell. At that point `fb_newline()` calls the `scroll()` function from Part 1. It copies rows 1–24 up by one row, clears the bottom row and sets `cursor_pos` to cell `1920`. Comparing the two screenshots, `ab` has scrolled off the top, `cat` has moved from the second row to the first, and I can type `z` on the bottom row.

![Scrolling test showing cat on the top row and z on the bottom row](images/part2/task1_scroll.png)

#### Clearing the screen with Escape

I map scan code `0x01` to `27`, the ASCII value for Escape. When the handler receives this value, it calls my existing `fb_clear()` and resets `typed_on_line` to zero. `fb_clear()` fills all 2000 cells with spaces in the current colours and returns the cursor to `(0, 0)`.

After pressing Escape, I type `y`. The previous text has cleared, the blue background is preserved, and `y` appears in the top-left cell with the cursor immediately to its right.

![Screen after Escape showing y in the top-left cell](images/part2/task1_clear_screen.png)

### Task 2 - Input Buffer API

In Task 1, my keyboard interrupt handler displayed characters as I typed them. For Task 2, I change the handler to store each recognised character until another part of the kernel reads it. I declare `getc()` and `readline()` in `drivers/interrupts.h`. The first returns one character, and the second uses it to build an edited line in an array supplied by the caller.

#### Storing keypresses in a circular buffer

In `drivers/interrupts.c`, I use a 256-byte array with separate positions for writing and reading. `buffer_index` is the next slot the interrupt handler will write to, and `read_index` is the next slot `getc()` will read. The array and both indices are `static`, so they stay available between keypresses and are private to this file.

```c
static u8int input_buffer[INPUT_BUFFER_SIZE];
static u8int buffer_index = 0;
static u8int read_index = 0;
static volatile u32int BUFFER_COUNT = 0;
```

The handler still reads the scan code, filters out key releases and calls `keyboard_scan_code_to_ascii()`. Once it has a recognised character, it adds it to the queue if there is space.

```c
if (ascii != 0 && BUFFER_COUNT < INPUT_BUFFER_SIZE) {
    input_buffer[buffer_index] = ascii;
    buffer_index = (buffer_index + 1) % INPUT_BUFFER_SIZE;
    BUFFER_COUNT++;
}
```

Adding one and taking the remainder modulo 256 moves the write position from slot `255` back to slot `0`. Once the reader has consumed a character, that slot can be reused on a later trip around the array. This keeps the storage fixed at 256 bytes for the characters and avoids shifting the remaining bytes after each read.

Each index fits in a `u8int` because the highest slot number is `255`. The unread count uses a `u32int` because a full queue contains **256** characters. When the two indices are equal, `BUFFER_COUNT` distinguishes an empty queue (`0`) from a full one (`256`). If another key arrives while the queue is full, the handler drops the new character and preserves the unread input. It still calls `pic_acknowledge(interrupt)` after draining the keyboard controller.

#### Waiting for and consuming one character

`getc()` returns the oldest unread character. The interrupt handler can add input while ordinary kernel code is running, so I briefly disable maskable interrupts before checking the count. If the queue is empty, the CPU can sleep until an interrupt arrives.

```c
__asm__ volatile ("cli" ::: "memory");

while (BUFFER_COUNT == 0) {
    __asm__ volatile ("sti\n\thlt\n\tcli" ::: "memory");
}
```

The three instructions inside the loop run in order. `sti` enables interrupts and `hlt` puts the CPU to sleep. With interrupts initially disabled, x86 allows the instruction immediately after `sti` to execute before servicing a pending keyboard interrupt. Keeping `hlt` in that position closes the gap where a key could otherwise arrive just before the CPU goes to sleep. After the handler returns, `cli` disables interrupts again so I can safely recheck the count. A key release can wake the CPU without adding a character, which is why I use `while`.

`volatile` on `BUFFER_COUNT` tells GCC to read the count again when the loop checks it. The `"memory"` part of the inline assembly keeps GCC from moving memory accesses across those instructions. On my single-CPU kernel, disabling interrupts is what prevents the keyboard handler from updating the count halfway through removing a character.

```c
ch = (char) input_buffer[read_index];
read_index = (read_index + 1) % INPUT_BUFFER_SIZE;
BUFFER_COUNT--;

enable_hardware_interrupts();
return ch;
```

I copy the byte into `ch` before advancing `read_index` and reducing the count. This consumes the character even though its old byte is still in the array. The next call starts at the next unread slot. I enable interrupts again before returning to the caller.

#### Checking the values returned by getc()

In `source/loader.asm`, I call `input_buffer_test()` after setting up the keyboard interrupt and enabling hardware interrupts.

```nasm
    call keyboard_test
    call interrupts_install_idt
    call enable_hardware_interrupts
    call input_buffer_test
```

`keyboard_test()` still selects white text on blue and clears the screen. By the time `input_buffer_test()` makes its first blocking read, IDT entry 33 is installed and IRQ1 is unmasked. From the repository root, I build the ISO and boot it in the QEMU curses display with `make run`.

In `source/kernel.c`, I store the results of two separate calls in `first` and `second`.

```c
first = getc();
second = getc();
```

The test waits for two letters without requiring Enter. Once both calls return, `write(&first, 1)` and `write(&second, 1)` print the saved bytes between brackets. The screenshot shows `getc returned [a] then [b]`. That line comes from the caller printing its two variables, so it shows that the first call consumed `a` and the second returned `b`.

![QEMU showing two calls to getc returning a and then b](images/part2/task2_getc.png)

#### Reading and editing a line

I implement `int readline(char *buf, int size)` in `drivers/interrupts.c`. The keyboard queue holds keypresses waiting to be read, including Backspace and Enter. The caller’s array holds the text that remains after editing. `readline()` connects the two by calling `getc()` each time it needs a character.

For a printable character, `length` gives the next free position in the caller’s array. I check there is still room for the final `'\0'` before storing and echoing the character.

```c
} else if (ch >= ' ' && ch <= '~' && length < size - 1) {
    buf[length] = ch;
    length++;
    write(&ch, 1);
}
```

Backspace only acts when `length > 0`. I decrement `length` and call `fb_backspace()` to erase the character on screen. For example, after `car`, `length` is `3`. Backspace takes it back to `2`, so typing `t` writes over the `r` in `buf[2]`. Escape calls `fb_clear()` and resets `length` to zero, so subsequent input starts again at `buf[0]`.

Enter supplies `'\n'`, which finishes the line. I write the string terminator at the current length, move the framebuffer cursor to the next row and return the length to the caller.

```c
if (ch == '\n') {
    buf[length] = '\0';
    fb_newline();
    return length;
}
```

For `cat`, the terminator goes in `buf[3]` and the return value is `3`. Pressing Enter on an empty line writes `'\0'` at `buf[0]` and returns `0`. A null buffer pointer or a size of zero or less returns `-1` before consuming a key, so an invalid argument is distinguishable from a valid empty line.

#### Checking the caller’s string and its size limit

In `input_buffer_test()`, I declare `char line[32]` and call `readline()` once. `sizeof(line)` gives the full array size of 32 bytes. This allows up to 31 typed characters in slots `0` to `30`, leaving slot `31` for `'\0'` when the line is full. At that limit, `readline()` continues reading keys but ignores extra printable characters without echoing them. Backspace can still free a position, and Enter still completes the line.

```c
length = readline(line, sizeof(line));

fb_print("readline returned [");
fb_print(line);
fb_print("] length = ");
fb_print_number(length);
```

In the QEMU screenshot, the first `helloworld` is the input echoed by `readline()`. The next row, `readline returned [helloworld] length = 10`, is printed by `input_buffer_test()` after the call returns. `fb_print(line)` reads the caller’s array up to `line[10]`, where `readline()` placed `'\0'`. The printed `10` comes separately from the function’s return value and counts the ten letters, excluding Enter and the terminator.

![QEMU showing helloworld echoed during input and then printed from the caller’s array with length 10](images/part2/task2_readline.png)

### Task 3 - Terminal Implementation

In Task 2, `input_buffer_test()` read two individual characters and then one edited line. For Task 3, I use the same input API to run a terminal. It displays `myos> `, waits for Enter, then uses the first word of the line to decide which function to call. I implement `echo`, `clear`, `help` and `version`, then add `colour` as an extension.

#### Booting to the prompt

In `source/loader.asm`, I comment out the call to `input_buffer_test()` and call `terminal_run()` in its place. The old test is still available in `source/kernel.c`.

```nasm
    call keyboard_test
    call interrupts_install_idt
    call enable_hardware_interrupts
    ;call input_buffer_test
    call terminal_run
```

`keyboard_test()` selects white text on blue and clears the screen. By the time `terminal_run()` waits for its first key, the keyboard interrupt is installed and enabled. The interrupt handler puts recognised characters into the 256-byte queue. The terminal runs in ordinary kernel code and uses `readline()` to consume them through `getc()`.

```c
void terminal_run(void)
{
    char line[32];

    while (1) {
        fb_print("myos> ");
        readline(line, sizeof(line));
        process_command(line);
    }
}
```

The 32-byte array holds the current command line and is reused on each pass through the loop. `readline()` accepts up to 31 characters, leaving room for `'\0'`. It already echoes accepted characters, handles Backspace and Escape, and moves to the next row on Enter. This lets `process_command()` start its output on the correct row without printing the input a second time.

I use `make run` from the repository root to build the ISO and boot it in QEMU’s curses display. The first screenshot is from the prompt-only checkpoint, before I added command processing. It shows `test` followed by two prompts, with the cursor ready for input at the third prompt.

![Initial terminal loop showing test, an empty submission and the next prompt](images/part2/task3_terminal_prompt.png)

#### Separating the command from its arguments

In `process_command()`, `name` starts at the beginning of `line`. I skip any leading spaces. If I reach `'\0'` at that point, the line is empty or contains only spaces, so I return to the prompt. Otherwise, `args` starts at `name` and moves to the first space or the end of the string.

```c
args = name;
while (*args != ' ' && *args != '\0') {
    args++;
}

if (*args == ' ') {
    *args = '\0';
    args++;
    while (*args == ' ') {
        args++;
    }
}
```

For `demo one two`, the first space is at `line[4]`. Writing `'\0'` there ends the command name at `demo`. Advancing `args` points it at the `o` in `one`, so the remaining argument string is `one two`, including the space between the words. Both pointers refer to the original `line[32]`. I can pass them to the handler during this iteration without allocating or copying another buffer.

At the parsing checkpoint, I temporarily print both strings in brackets. For `demo` on its own, `args` stops on the terminator supplied by `readline()`, which explains the empty `args = []` in the screenshot. These diagnostic prints are commented out in the final version.

![Parser showing command = [demo] with args = [one two], then args = [] for demo on its own](images/part2/task3_command_parsing.png)

#### Looking up and running a command

In `source/kernel.c`, each entry in `commands[]` pairs a name with a function pointer. All the handlers take a `char *args`, so the same loop can call any of them. I calculate `command_count` with `sizeof(commands) / sizeof(commands[0])`, dividing the size of the whole table by the size of one entry.

```c
for (unsigned int i = 0; i < command_count; i++) {
    if (same_command(name, commands[i].name)) {
        commands[i].function(args);
        return;
    }
}
```

For `echo hello world`, the matching entry is `{"echo", command_echo}`. The function call passes a pointer to `hello world`, which `command_echo()` prints on its own row. `same_command()` compares the characters through the end of the name. With `echoes`, the first four letters match, but the next comparison is `e` against the `'\0'` at the end of `echo`. Once the table search finishes without a match, I print `Unknown command: ` followed by the name and return to the prompt.

![QEMU showing echo hello world printing hello world and echoes hello producing Unknown command: echoes](images/part2/task3_command_lookup.png)

The four commands I implement for the main task are:

| Command | What my handler does |
| --- | --- |
| `echo [text]` | Prints the remaining argument string and calls `fb_newline()`. |
| `clear` | Calls `fb_clear()`, which fills the screen with spaces in the current colours and returns the cursor to the top left for the next prompt. |
| `help` | Prints `Available commands:` followed by a description of each command, with one entry per row. |
| `version` | Prints `myos version 0.1` and moves to the next row. |

The screenshot below is from before the colour extension. It shows the four descriptions written in `command_help()` and the version string returned to the screen by `command_version()`.

![Four-command help output followed by version printing myos version 0.1](images/part2/task3_help_version.png)

#### Extension - Changing the background colour

I add `{"colour", command_colour}` as the fifth entry in the command table. I also add a description to `command_help()`, since that function prints its list explicitly. The command accepts `blue`, `red`, `green` or `black`. Blue is the original boot background.

`command_colour()` trims trailing spaces from the argument before comparing it with the four supported names. The check `end > args` lets me look at `end[-1]` safely, including when the user enters `colour` on its own. A missing or unsupported name prints `Usage: colour <blue|red|green|black>` and returns before calling the framebuffer driver.

My existing `fb_set_colour()` sets the colours for subsequent writes. To apply the new background to text already on screen, I add `fb_set_background()` in `drivers/framebuffer.c` and declare it in `drivers/framebuffer.h`.

```c
background = bg & 0x07;

for (unsigned int i = 1; i < FB_CELLS * 2; i += 2) {
    fb[i] = (fb[i] & 0x8F) | (background << 4);
}
```

Each VGA cell has a character byte followed by an attribute byte. Starting at offset `1` and stepping by `2` visits the attribute of every cell. The mask `0x8F` keeps the foreground and bit 7, leaving bits 4–6 for the new background. For example, white on blue is `0x1F`. Selecting green puts `2` into the background field, giving `0x2F`. The character byte and cursor position stay intact.

Saving `background` also gives subsequent output the selected colour. When the terminal reaches the bottom row, the existing `scroll()` function copies the character and attribute bytes up together, then fills the new bottom row using the current colours. This reuses the scrolling behaviour shown in the [Task 1 scrolling test](images/part2/task1_scroll.png).

The final screenshot shows the updated help text and the commands `colour red`, `colour black` and `colour green`. The earlier lines are still visible on the green background. Entering `colour purple` prints the usage message, and the next prompt appears with green still selected.

![Green terminal showing the five-command help output, the colour changes and the usage message for colour purple](images/part2/task3_colour_background.png)