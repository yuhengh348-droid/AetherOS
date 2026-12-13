#ifndef AETHEROS_H
#define AETHEROS_H

#include <stddef.h>

#define AETHEROS_NAME "AetherOS"
#define AETHEROS_VERSION "0.5.0"

void aetheros_print_banner(void);
void aetheros_print_help(void);
void aetheros_run_shell(void);

void aetheros_print_system_info(void);
void aetheros_print_cpu_info(void);
void aetheros_print_memory_info(void);
void aetheros_print_kernel_info(void);
void aetheros_print_uptime(void);
int aetheros_format_system_summary(char *buf, size_t size);

void aetheros_print_processes(void);
void aetheros_print_process_info(long pid);
int aetheros_get_process_count(void);
void aetheros_print_process_count(void);
void aetheros_top_processes(void);
void aetheros_print_process_memory(void);
void aetheros_search_processes(const char *term);
void aetheros_watch_process(long pid);

void aetheros_ai_init(void);
void aetheros_ai_print_status(void);
int aetheros_ai_is_reachable(void);
void aetheros_ai_configure(const char *args);
void aetheros_ai_list_models(void);
void aetheros_ai_prompt(const char *prompt, int include_system_context);

#endif
