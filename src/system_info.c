#include "aetheros.h"

#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>

static int read_cpu_model(char *out, size_t out_sz)
{
    FILE *file = fopen("/proc/cpuinfo", "r");
    char line[256];

    if (file == NULL) {
        return -1;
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
                snprintf(out, out_sz, "%s", value);
                fclose(file);
                return 0;
            }
        }
    }

    fclose(file);
    return -1;
}

static int read_memory_kb(unsigned long long *total_kb, unsigned long long *available_kb)
{
    FILE *file = fopen("/proc/meminfo", "r");
    char line[256];

    *total_kb = 0;
    *available_kb = 0;

    if (file == NULL) {
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        if (sscanf(line, "MemTotal: %llu kB", total_kb) == 1) {
            continue;
        }
        if (sscanf(line, "MemAvailable: %llu kB", available_kb) == 1) {
            continue;
        }
    }

    fclose(file);
    return (*total_kb > 0) ? 0 : -1;
}

static int read_uptime_seconds(double *uptime_seconds)
{
    FILE *file = fopen("/proc/uptime", "r");

    if (file == NULL) {
        return -1;
    }

    if (fscanf(file, "%lf", uptime_seconds) != 1) {
        fclose(file);
        return -1;
    }

    fclose(file);
    return 0;
}

void aetheros_print_cpu_info(void)
{
    char model[256];

    puts("--- CPU ---");
    if (read_cpu_model(model, sizeof(model)) == 0) {
        printf("CPU model: %s\n", model);
    } else {
        puts("CPU model: unavailable");
    }
}

void aetheros_print_memory_info(void)
{
    unsigned long long total_kb = 0;
    unsigned long long available_kb = 0;

    puts("--- Memory ---");
    if (read_memory_kb(&total_kb, &available_kb) != 0) {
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
    double uptime_seconds = 0.0;

    puts("--- Uptime ---");
    if (read_uptime_seconds(&uptime_seconds) != 0) {
        puts("Uptime information unavailable");
        return;
    }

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

int aetheros_format_system_summary(char *buf, size_t size)
{
    char cpu[256];
    unsigned long long total_kb = 0;
    unsigned long long avail_kb = 0;
    double uptime_seconds = 0.0;
    struct utsname info;
    int proc_count;
    int has_uname;
    int has_cpu;
    int has_mem;
    int has_up;
    int written;

    if (buf == NULL || size == 0) {
        return -1;
    }

    has_cpu = (read_cpu_model(cpu, sizeof(cpu)) == 0);
    has_mem = (read_memory_kb(&total_kb, &avail_kb) == 0);
    has_uname = (uname(&info) == 0);
    has_up = (read_uptime_seconds(&uptime_seconds) == 0);
    proc_count = aetheros_get_process_count();

    written = snprintf(
        buf, size,
        "CPU: %s\n"
        "Kernel: %s %s (%s)\n"
        "Memory: %.2f GiB total, %.2f GiB available\n"
        "Uptime: %llu seconds\n"
        "Visible processes: %d",
        has_cpu ? cpu : "unavailable",
        has_uname ? info.sysname : "unknown",
        has_uname ? info.release : "unknown",
        has_uname ? info.machine : "unknown",
        has_mem ? ((double)total_kb / (1024.0 * 1024.0)) : 0.0,
        has_mem ? ((double)avail_kb / (1024.0 * 1024.0)) : 0.0,
        has_up ? (unsigned long long)uptime_seconds : 0ULL,
        proc_count);

    if (written < 0 || (size_t)written >= size) {
        return -1;
    }
    return 0;
}
