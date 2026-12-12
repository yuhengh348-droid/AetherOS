#ifndef AETHEROS_H
#define AETHEROS_H

#define AETHEROS_NAME "AetherOS"
#define AETHEROS_VERSION "0.2.0"

void aetheros_print_banner(void);
void aetheros_print_help(void);
void aetheros_run_shell(void);

void aetheros_print_system_info(void);
void aetheros_print_cpu_info(void);
void aetheros_print_memory_info(void);
void aetheros_print_kernel_info(void);
void aetheros_print_uptime(void);

#endif
