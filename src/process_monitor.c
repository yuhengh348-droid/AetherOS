#define _POSIX_C_SOURCE 200809L

#include "aetheros.h"

#include <ctype.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_PROCESSES 4096

typedef struct {
    long pid;
    char name[256];
    char state[64];
    unsigned long rss_kb;
    int threads;
} ProcessEntry;

static volatile sig_atomic_t monitoring = 1;

static void stop_monitoring(int signal_number)
{
    (void)signal_number;
    monitoring = 0;
}

static int is_numeric_name(const char *name)
{
    const unsigned char *p = (const unsigned char *)name;
    if (*p == '\0') return 0;
    while (*p != '\0') {
        if (!isdigit(*p)) return 0;
        ++p;
    }
    return 1;
}

static int read_process(long pid, ProcessEntry *item)
{
    char path[256];
    char line[512];
    FILE *file;

    memset(item, 0, sizeof(*item));
    item->pid = pid;
    if (snprintf(path, sizeof(path), "/proc/%ld/status", pid) >= (int)sizeof(path))
        return 0;

    file = fopen(path, "r");
    if (file == NULL) return 0;

    while (fgets(line, sizeof(line), file) != NULL) {
        if (strncmp(line, "Name:", 5) == 0) {
            char *v = line + 5;
            while (*v == ' ' || *v == '\t') ++v;
            snprintf(item->name, sizeof(item->name), "%s", v);
            item->name[strcspn(item->name, "\r\n")] = '\0';
        } else if (strncmp(line, "State:", 6) == 0) {
            char *v = line + 6;
            while (*v == ' ' || *v == '\t') ++v;
            snprintf(item->state, sizeof(item->state), "%s", v);
            item->state[strcspn(item->state, "\r\n")] = '\0';
        } else if (strncmp(line, "VmRSS:", 6) == 0) {
            (void)sscanf(line + 6, "%lu", &item->rss_kb);
        } else if (strncmp(line, "Threads:", 8) == 0) {
            (void)sscanf(line + 8, "%d", &item->threads);
        }
    }
    fclose(file);
    return item->name[0] != '\0';
}

static int collect_processes(ProcessEntry *items, int capacity)
{
    DIR *proc = opendir("/proc");
    struct dirent *entry;
    int count = 0;

    if (proc == NULL) return -1;
    while ((entry = readdir(proc)) != NULL && count < capacity) {
        char *end = NULL;
        long pid;
        ProcessEntry item;

        if (!is_numeric_name(entry->d_name)) continue;
        pid = strtol(entry->d_name, &end, 10);
        if (end == entry->d_name || *end != '\0' || pid <= 0) continue;
        if (read_process(pid, &item)) items[count++] = item;
    }
    closedir(proc);
    return count;
}

static int compare_rss_desc(const void *a, const void *b)
{
    const ProcessEntry *pa = (const ProcessEntry *)a;
    const ProcessEntry *pb = (const ProcessEntry *)b;
    if (pa->rss_kb < pb->rss_kb) return 1;
    if (pa->rss_kb > pb->rss_kb) return -1;
    return 0;
}

static void print_process_table(ProcessEntry *items, int count, int limit)
{
    int i;
    if (count < 0) {
        perror("Unable to read /proc");
        return;
    }
    qsort(items, (size_t)count, sizeof(*items), compare_rss_desc);
    printf("%-8s %-8s %-10s %-8s %s\n", "PID", "RSS(MB)", "STATE", "THREADS", "NAME");
    puts("---------------------------------------------------------------");
    if (limit > count) limit = count;
    for (i = 0; i < limit; ++i) {
        printf("%-8ld %-8.2f %-10s %-8d %s\n",
               items[i].pid, items[i].rss_kb / 1024.0,
               items[i].state, items[i].threads, items[i].name);
    }
}

static int contains_case_insensitive(const char *text, const char *term)
{
    size_t n = strlen(term);
    if (n == 0) return 1;
    for (; *text != '\0'; ++text) {
        size_t i;
        for (i = 0; i < n && text[i] != '\0'
             && tolower((unsigned char)text[i]) == tolower((unsigned char)term[i]); ++i) {}
        if (i == n) return 1;
    }
    return 0;
}

static void sleep_two_seconds(void)
{
    struct timespec delay = {2, 0};
    while (nanosleep(&delay, &delay) == -1 && monitoring) {}
}

void aetheros_top_processes(void)
{
    ProcessEntry *items = calloc(MAX_PROCESSES, sizeof(*items));
    void (*old_handler)(int);
    if (items == NULL) {
        perror("calloc");
        return;
    }

    monitoring = 1;
    old_handler = signal(SIGINT, stop_monitoring);
    puts("Live process overview. Press Ctrl+C to return to AetherOS.");
    while (monitoring) {
        int count = collect_processes(items, MAX_PROCESSES);
        printf("\033[2J\033[H");
        puts("========== AETHEROS PROCESS MONITOR ==========");
        print_process_table(items, count, 12);
        puts("\nRefreshing every 2 seconds. Press Ctrl+C to stop.");
        if (monitoring) sleep_two_seconds();
    }
    (void)signal(SIGINT, old_handler);
    free(items);
    puts("\nProcess monitor stopped.");
}

void aetheros_print_process_memory(void)
{
    ProcessEntry *items = calloc(MAX_PROCESSES, sizeof(*items));
    int count;
    if (items == NULL) {
        perror("calloc");
        return;
    }
    count = collect_processes(items, MAX_PROCESSES);
    puts("\n========== PROCESS MEMORY USAGE ==========");
    print_process_table(items, count, count);
    free(items);
}

void aetheros_search_processes(const char *term)
{
    ProcessEntry *items = calloc(MAX_PROCESSES, sizeof(*items));
    int count;
    int i;
    int matches = 0;
    if (items == NULL) {
        perror("calloc");
        return;
    }
    count = collect_processes(items, MAX_PROCESSES);
    if (count < 0) {
        perror("Unable to read /proc");
        free(items);
        return;
    }
    printf("\n========== SEARCH: %s ==========" "\n", term);
    for (i = 0; i < count; ++i) {
        if (contains_case_insensitive(items[i].name, term)) {
            printf("PID %-8ld RSS %lu kB  %s\n",
                   items[i].pid, items[i].rss_kb, items[i].name);
            ++matches;
        }
    }
    printf("Matches: %d\n", matches);
    free(items);
}

void aetheros_watch_process(long pid)
{
    void (*old_handler)(int);
    monitoring = 1;
    old_handler = signal(SIGINT, stop_monitoring);
    puts("Monitoring process. Press Ctrl+C to return to AetherOS.");

    while (monitoring) {
        ProcessEntry item;
        printf("\033[2J\033[H");
        if (read_process(pid, &item)) {
            puts("========== PROCESS WATCH ==========");
            printf("PID:       %ld\n", item.pid);
            printf("Name:      %s\n", item.name);
            printf("State:     %s\n", item.state);
            printf("Memory:    %lu kB (%.2f MB)\n", item.rss_kb, item.rss_kb / 1024.0);
            printf("Threads:   %d\n", item.threads);
            puts("===================================");
        } else {
            printf("Process %ld no longer exists or is inaccessible.\n", pid);
            break;
        }
        puts("\nRefreshing every 2 seconds. Press Ctrl+C to stop.");
        if (monitoring) sleep_two_seconds();
    }

    (void)signal(SIGINT, old_handler);
    puts("\nProcess watch stopped.");
}
