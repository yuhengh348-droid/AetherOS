#include "aetheros.h"

#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>

static void print_cpu_model(void)
{
    FILE *file = fopen("/proc/cpuinfo", "r");
    char line[256];

    if (file == NULL) {
        puts("CPU model: unavailable (/proc/cpuinfo could not be opened)");
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        if (strncmp(line, "model name", 10) == 0 ||
            strncmp(line, "Hardware", 8) == 0) {
            char *value = strchr(line, ':');
            if (value != NULL) {
                value++;
                while (*value == ' ' || *value == '\t') {
                    value++;
                }
                value[strcspn(value, "\r\n")] = '\0';
                printf("CPU model: %s\n", value);
                fclose(file);
                return;
            }
        }
    }

    fclose(file);
    puts("CPU model: unavailable");
}

void aetheros_print_cpu_info(void)
{
    puts("--- CPU ---");
    print_cpu_model();
}

void aetheros_print_memory_info(void)
{
    FILE *file = fopen("/proc/meminfo", "r");
    char line[256];
    unsigned long long total_kb = 0;
    unsigned long long available_kb = 0;

    puts("--- Memory ---");

    if (file == NULL) {
        puts("Memory information unavailable (/proc/meminfo could not be opened)");
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        if (sscanf(line, "MemTotal: %llu kB", &total_kb) == 1) {
            continue;
        }
        if (sscanf(line, "MemAvailable: %llu kB", &available_kb) == 1) {
            continue;
        }
    }

    fclose(file);

    if (total_kb == 0) {
        puts("Memory information unavailable");
        return;
    }

    printf("Total memory: %.2f GiB\n",
           (double)total_kb / (1024.0 * 1024.0));

    if (available_kb > 0 && available_kb <= total_kb) {
        unsigned long long used_kb = total_kb - available_kb;
        printf("Available memory: %.2f GiB\n",
               (double)available_kb / (1024.0 * 1024.0));
        printf("Estimated used memory: %.2f GiB\n",
               (double)used_kb / (1024.0 * 1024.0));
    } else {
        puts("Available memory: unavailable");
    }
}

void aetheros_print_kernel_info(void)
{
    struct utsname info;

    puts("--- Kernel ---");

    if (uname(&info) != 0) {
        puts("Kernel information unavailable");
        return;
    }

    printf("System: %s\n", info.sysname);
    printf("Node: %s\n", info.nodename);
    printf("Release: %s\n", info.release);
    printf("Machine: %s\n", info.machine);
}

void aetheros_print_uptime(void)
{
    FILE *file = fopen("/proc/uptime", "r");
    double uptime_seconds;

    puts("--- Uptime ---");

    if (file == NULL) {
        puts("Uptime information unavailable (/proc/uptime could not be opened)");
        return;
    }

    if (fscanf(file, "%lf", &uptime_seconds) != 1) {
        fclose(file);
        puts("Could not read uptime");
        return;
    }

    fclose(file);

    {
        unsigned long long total_seconds = (unsigned long long)uptime_seconds;
        unsigned long long days = total_seconds / 86400;
        unsigned long long hours = (total_seconds % 86400) / 3600;
        unsigned long long minutes = (total_seconds % 3600) / 60;
        unsigned long long seconds = total_seconds % 60;

        printf("System uptime: %llu days, %02llu:%02llu:%02llu\n",
               days, hours, minutes, seconds);
    }
}

void aetheros_print_system_info(void)
{
    puts("");
    puts("========== SYSTEM INFORMATION ==========");
    aetheros_print_cpu_info();
    aetheros_print_memory_info();
    aetheros_print_kernel_info();
    aetheros_print_uptime();
    puts("========================================");
    puts("");
}
