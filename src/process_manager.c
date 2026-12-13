#define _POSIX_C_SOURCE 200809L

#include "aetheros.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_numeric_name(const char *name)
{
    const unsigned char *p = (const unsigned char *)name;

    if (*p == '\0') {
        return 0;
    }
    while (*p != '\0') {
        if (!isdigit(*p)) {
            return 0;
        }
        ++p;
    }
    return 1;
}

int aetheros_get_process_count(void)
{
    DIR *proc = opendir("/proc");
    struct dirent *entry;
    int count = 0;

    if (proc == NULL) {
        return -1;
    }

    while ((entry = readdir(proc)) != NULL) {
        if (is_numeric_name(entry->d_name)) {
            ++count;
        }
    }

    closedir(proc);
    return count;
}

void aetheros_print_processes(void)
{
    DIR *proc = opendir("/proc");
    struct dirent *entry;
    int shown = 0;

    if (proc == NULL) {
        perror("Unable to open /proc");
        return;
    }

    puts("");
    puts("========== RUNNING PROCESSES ==========");
    printf("%-10s %s\n", "PID", "NAME");
    puts("---------------------------------------");

    while ((entry = readdir(proc)) != NULL) {
        char path[256];
        char name[256];
        FILE *status;
        char line[512];

        if (!is_numeric_name(entry->d_name)) {
            continue;
        }

        if (snprintf(path, sizeof(path), "/proc/%s/status", entry->d_name)
            >= (int)sizeof(path)) {
            continue;
        }

        status = fopen(path, "r");
        if (status == NULL) {
            continue;
        }

        name[0] = '\0';
        while (fgets(line, sizeof(line), status) != NULL) {
            if (strncmp(line, "Name:", 5) == 0) {
                char *value = line + 5;
                while (*value == ' ' || *value == '\t') {
                    ++value;
                }
                snprintf(name, sizeof(name), "%s", value);
                name[strcspn(name, "\r\n")] = '\0';
                break;
            }
        }
        fclose(status);

        if (name[0] != '\0') {
            printf("%-10s %s\n", entry->d_name, name);
            ++shown;
        }
    }

    closedir(proc);
    puts("---------------------------------------");
    printf("Processes listed: %d\n", shown);
    puts("");
}

void aetheros_print_process_info(long pid)
{
    char path[256];
    char line[512];
    FILE *status;
    int found_name = 0;

    if (snprintf(path, sizeof(path), "/proc/%ld/status", pid)
        >= (int)sizeof(path)) {
        puts("Invalid process ID.");
        return;
    }

    status = fopen(path, "r");
    if (status == NULL) {
        printf("Process %ld not found or access denied.\n", pid);
        return;
    }

    printf("\n========== PROCESS %ld ==========\n", pid);
    while (fgets(line, sizeof(line), status) != NULL) {
        if (strncmp(line, "Name:", 5) == 0
            || strncmp(line, "State:", 6) == 0
            || strncmp(line, "Pid:", 4) == 0
            || strncmp(line, "PPid:", 5) == 0
            || strncmp(line, "Uid:", 4) == 0
            || strncmp(line, "VmRSS:", 6) == 0
            || strncmp(line, "Threads:", 8) == 0) {
            fputs(line, stdout);
            if (strncmp(line, "Name:", 5) == 0) {
                found_name = 1;
            }
        }
    }
    fclose(status);

    if (!found_name) {
        puts("Some process details may be unavailable.");
    }
    puts("======================================");
}

void aetheros_print_process_count(void)
{
    int count = aetheros_get_process_count();

    if (count < 0) {
        perror("Unable to read /proc");
        return;
    }

    printf("Visible processes: %d\n", count);
}
