#include "../drivers/framebuffer.h"
#include "../drivers/interrupts.h"

int sum_of_three(int arg1, int arg2, int arg3)
{
    return arg1 + arg2 + arg3; /* compiler returns this int in EAX */
}

int difference(int left, int right)
{
    return left - right;
}

int square(int value)
{
    return value * value;
}

void framebuffer_test_old(void)
{
    /* Page 25's example call. */
    //fb_write_cell(0, 'A', FB_GREEN, FB_DARK_GREY);

    /* Page 25's example position: first column of the second row. */
    //fb_move_cursor(80);

    write("AB", 2); // write 2 characters
}

void framebuffer_test(void)
{
    /* This message should disappear when the screen is cleared. */
    fb_print("This text should be cleared");

    /* White text on blue. Clearing applies the blue background to every cell. */
    fb_set_colour(15, 1);
    fb_clear();

    /* fb_clear() returned the cursor to the top-left corner. */
    fb_print("Task 3");

    /* Column 5, row 2 is cell (2 * 80) + 5 = 165. */
    fb_move(5, 2);
    fb_print("Cell ");
    fb_print_number(165);

    /* Green text on the same blue background. */
    fb_set_colour(FB_GREEN, 1);
    fb_move(5, 4);
    fb_print("Square of 9 = ");
    fb_print_number(square(9));

    /* Put a label at the start of the bottom row. */
    fb_move(0, 24);
    fb_print("This row should move up");

    /* Start at the final cell on the screen. */
    fb_move(79, 24);

    /* Pause so the bottom row is visible before X triggers scrolling. */
    for (volatile unsigned int i = 0; i < 100000000U; i++) {
    }

    fb_print("XY");
}

void keyboard_test(void)
{
    fb_set_colour(15, 1);
    fb_clear();
}

void input_buffer_test(void)
{
    char first;
    char second;
    char line[32]; /* Room for 31 typed characters and the final '\0'. */
    unsigned int length;

    fb_print("getc: type two letters without Enter");
    fb_newline();

    first = getc();
    second = getc();

    fb_print("getc returned [");
    write(&first, 1);
    fb_print("] then [");
    write(&second, 1);
    fb_print("]");
    fb_newline();

    fb_print("readline: type a line and press Enter");
    fb_newline();

    length = readline(line, sizeof(line));

    /* Show the edited string in the caller's array and the returned length. */
    fb_print("readline returned [");
    fb_print(line);
    fb_print("] length = ");
    fb_print_number(length);
    fb_newline();
}