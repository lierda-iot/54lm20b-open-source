#ifndef BADGE_MODEM_H
#define BADGE_MODEM_H
int modem_power_fault(void);
int modem_link_open(void *ctx);
void modem_link_close(void *ctx);
int modem_close_error(void);
#endif
