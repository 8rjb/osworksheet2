#include "../drivers/framebuffer.h"
#include "../drivers/interrupts.h"
#include "../drivers/types.h"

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

struct command {
    char *name;
    void (*function)(char *args);
};

static void command_echo(char *args)
{
    fb_print(args);
    fb_newline();
}

static void command_clear(char *args)
{
    (void) args;
    fb_clear();
}

static void command_help(char *args)
{
    (void) args;

    fb_print("Available commands:");
    fb_newline();
    fb_print("echo [text] - Display the provided text");
    fb_newline();
    fb_print("clear       - Clear the screen");
    fb_newline();
    fb_print("help        - Show available commands");
    fb_newline();
    fb_print("version     - Display OS version");
    fb_newline();
    fb_print("colour NAME - Set the background (blue, red, green or black)");
    fb_newline();
}

static void command_version(char *args)
{
    (void) args;
    fb_print("myos version 0.1");
    fb_newline();
}

static void command_colour(char *args);

static const struct command commands[] = {
    {"echo", command_echo},
    {"clear", command_clear},
    {"help", command_help},
    {"version", command_version},
    {"colour", command_colour}
};

static const unsigned int command_count = sizeof(commands) / sizeof(commands[0]);

static int same_command(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }

    return *left == *right;
}

static void command_colour(char *args)
{
    unsigned char bg;
    char *end = args;

    /* Ignore spaces after the colour name. */
    while (*end != '\0') {
        end++;
    }
    while (end > args && end[-1] == ' ') {
        end--;
    }
    *end = '\0';

    if (same_command(args, "blue")) {
        bg = BLUE;
    } else if (same_command(args, "red")) {
        bg = FB_RED;
    } else if (same_command(args, "green")) {
        bg = FB_GREEN;
    } else if (same_command(args, "black")) {
        bg = BLACK;
    } else {
        fb_print("Usage: colour <blue|red|green|black>");
        fb_newline();
        return;
    }

    fb_set_background(bg);
}

static void process_command(char *line)
{
    char *name = line;
    char *args;

    /* Skip spaces before the command. */
    while (*name == ' ') {
        name++;
    }

    if (*name == '\0') {
        return;
    }

    /* Find the end of the first word. */
    args = name;
    while (*args != ' ' && *args != '\0') {
        args++;
    }

    /* End the command name and move to the first argument. */
    if (*args == ' ') {
        *args = '\0';
        args++;
        while (*args == ' ') {
            args++;
        }
    }

    /* Temporary output to check the split in QEMU.
    fb_print("command = [");
    fb_print(name);
    fb_print("] args = [");
    fb_print(args);
    fb_print("]");
    fb_newline();
    */

    for (unsigned int i = 0; i < command_count; i++) {
        if (same_command(name, commands[i].name)) {
            commands[i].function(args);
            return;
        }
    }

    fb_print("Unknown command: ");
    fb_print(name);
    fb_newline();
}

void terminal_run(void)
{
    char line[32];

    while (1) {
        fb_print("myos> ");
        readline(line, sizeof(line));
        process_command(line);
    }
}