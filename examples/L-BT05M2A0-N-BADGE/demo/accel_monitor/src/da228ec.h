#ifndef BADGE_DA228EC_H
#define BADGE_DA228EC_H

#include <stdbool.h>
#include "accel_monitor.h"

int da228ec_configure(bool *changed);
int da228ec_read(struct accel_axes *sample);

#endif
