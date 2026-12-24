#ifndef BADGE_MODEM_H
#define BADGE_MODEM_H
int modem_power_fault(void);
int modem_link_open(void *ctx);
#if !defined(CONFIG_BADGE_REFERENCE_DK)
int modem_start_monitor(void *ctx);
int modem_monitor_loop(void);
#endif
void modem_link_close(void *ctx);
int modem_close_error(void);
#endif
