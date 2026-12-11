#include "aetheros.h"

#include <stdio.h>
#include <string.h>

#define INPUT_SIZE 256

void aetheros_print_banner(void)
{
    puts("");
    puts("==================================");
    puts("          AetherOS 0.1.0");
    puts("     AI-oriented OS prototype");
    puts("==================================");
    puts("This is a userspace prototype, not a bootable OS.");
    puts("Type 'help' to see available commands.");
    puts("");
}

void aetheros_print_help(void)
{
    puts("Available commands:");
    puts("  help     Show this help message");
    puts("  about    Show project information");
    puts("  status   Show runtime status");
    puts("  version  Show version");
    puts("  clear    Clear the terminal");
    puts("  exit     Exit AetherOS");
    puts("  quit     Exit AetherOS");
}

static void print_status(void)
{
    puts("AetherOS status: running");
    puts("Execution mode: userspace prototype");
    puts("Core language: C");
    puts("AI services: not connected");
}

static void handle_command(const char *command, int *should_exit)
{
    if (strcmp(command, "help") == 0) {
        aetheros_print_help();
    } else if (strcmp(command, "about") == 0) {
        puts("AetherOS is an experimental AI-oriented operating-system project.");
        puts("The current version is a small C program running on Linux/WSL.");
    } else if (strcmp(command, "status") == 0) {
        print_status();
    } else if (strcmp(command, "version") == 0) {
        printf("%s %s\n", AETHEROS_NAME, AETHEROS_VERSION);
    } else if (strcmp(command, "clear") == 0) {
        printf("\033[2J\033[H");
    } else if (strcmp(command, "exit") == 0 || strcmp(command, "quit") == 0) {
        *should_exit = 1;
    } else if (command[0] != '\0') {
        printf("Unknown command: %s\n", command);
        puts("Type 'help' for a list of commands.");
    }
}

void aetheros_run_shell(void)
{
    char input[INPUT_SIZE];
    int should_exit = 0;

    while (!should_exit) {
        printf("aetheros> ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        input[strcspn(input, "\r\n")] = '\0';
        handle_command(input, &should_exit);
    }

    puts("Leaving AetherOS prototype.");
}

int main(void)
{
    aetheros_print_banner();
    aetheros_run_shell();
    return 0;
}
