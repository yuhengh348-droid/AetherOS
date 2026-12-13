#include "aetheros.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_SIZE 512

void aetheros_print_banner(void)
{
    puts("");
    puts("==================================");
    printf("          %s %s\n", AETHEROS_NAME, AETHEROS_VERSION);
    puts("     AI-oriented OS prototype");
    puts("==================================");
    puts("This is a userspace prototype, not a bootable OS.");
    puts("Type 'help' to see available commands.");
    puts("");
}

void aetheros_print_help(void)
{
    puts("Available commands:");
    puts("  help                 Show this help message");
    puts("  about                Show project information");
    puts("  status               Show runtime status");
    puts("  system               Show all detected system information");
    puts("  cpu                  Show processor information");
    puts("  memory               Show memory information");
    puts("  kernel               Show Linux kernel information");
    puts("  uptime               Show system uptime");
    puts("  processes            List running processes");
    puts("  process PID          Show details for a process ID");
    puts("  process-count        Show the number of visible processes");
    puts("  top                  Live process overview (Ctrl+C to return)");
    puts("  process-memory       List processes by memory usage");
    puts("  process-search NAME  Search processes by name");
    puts("  watch PID            Monitor one process (Ctrl+C to return)");
    puts("  ai-status            Show AI service config and reachability");
    puts("  ai-config [ARGS]     View or update AI endpoint/model settings");
    puts("  ai-models            List models available from the AI service");
    puts("  ai PROMPT            Send a prompt to the configured AI model");
    puts("  ai-sys PROMPT        Ask the AI with live host system context");
    puts("  version              Show version");
    puts("  clear                Clear the terminal");
    puts("  exit                 Exit AetherOS");
    puts("  quit                 Exit AetherOS");
}

static void print_status(void)
{
    int ai_ok = aetheros_ai_is_reachable();

    puts("AetherOS status: running");
    puts("Execution mode: userspace prototype");
    puts("Core language: C");
    puts("System information: available");
    puts("Process manager: available");
    puts("Process monitoring: available");
    printf("AI services: %s\n",
           ai_ok ? "connected" : "configured (endpoint unreachable)");
}

static void handle_command(const char *command, int *should_exit)
{
    if (strcmp(command, "help") == 0) {
        aetheros_print_help();
    } else if (strcmp(command, "about") == 0) {
        puts("AetherOS is an experimental AI-oriented operating-system project.");
        puts("The current version is a C program running on Linux/WSL.");
    } else if (strcmp(command, "status") == 0) {
        print_status();
    } else if (strcmp(command, "system") == 0) {
        aetheros_print_system_info();
    } else if (strcmp(command, "cpu") == 0) {
        aetheros_print_cpu_info();
    } else if (strcmp(command, "memory") == 0) {
        aetheros_print_memory_info();
    } else if (strcmp(command, "kernel") == 0) {
        aetheros_print_kernel_info();
    } else if (strcmp(command, "uptime") == 0) {
        aetheros_print_uptime();
    } else if (strcmp(command, "processes") == 0) {
        aetheros_print_processes();
    } else if (strcmp(command, "process-count") == 0) {
        aetheros_print_process_count();
    } else if (strncmp(command, "process ", 8) == 0) {
        char *end = NULL;
        long pid;
        errno = 0;
        pid = strtol(command + 8, &end, 10);
        if (errno != 0 || end == command + 8 || *end != '\0' || pid <= 0) {
            puts("Usage: process PID");
        } else {
            aetheros_print_process_info(pid);
        }
    } else if (strcmp(command, "top") == 0) {
        aetheros_top_processes();
    } else if (strcmp(command, "process-memory") == 0) {
        aetheros_print_process_memory();
    } else if (strncmp(command, "process-search ", 15) == 0) {
        const char *term = command + 15;
        if (*term == '\0') {
            puts("Usage: process-search NAME");
        } else {
            aetheros_search_processes(term);
        }
    } else if (strncmp(command, "watch ", 6) == 0) {
        char *end = NULL;
        long pid;
        errno = 0;
        pid = strtol(command + 6, &end, 10);
        if (errno != 0 || end == command + 6 || *end != '\0' || pid <= 0) {
            puts("Usage: watch PID");
        } else {
            aetheros_watch_process(pid);
        }
    } else if (strcmp(command, "ai-status") == 0) {
        aetheros_ai_print_status();
    } else if (strcmp(command, "ai-config") == 0) {
        aetheros_ai_configure("");
    } else if (strncmp(command, "ai-config ", 10) == 0) {
        aetheros_ai_configure(command + 10);
    } else if (strcmp(command, "ai-models") == 0) {
        aetheros_ai_list_models();
    } else if (strcmp(command, "ai") == 0 || strcmp(command, "ask") == 0) {
        puts("Usage: ai PROMPT");
    } else if (strncmp(command, "ai ", 3) == 0) {
        aetheros_ai_prompt(command + 3, 0);
    } else if (strncmp(command, "ask ", 4) == 0) {
        aetheros_ai_prompt(command + 4, 0);
    } else if (strcmp(command, "ai-sys") == 0) {
        puts("Usage: ai-sys PROMPT");
    } else if (strncmp(command, "ai-sys ", 7) == 0) {
        aetheros_ai_prompt(command + 7, 1);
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
    aetheros_ai_init();
    aetheros_print_banner();
    aetheros_run_shell();
    return 0;
}
