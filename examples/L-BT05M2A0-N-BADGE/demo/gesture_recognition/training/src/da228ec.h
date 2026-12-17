#ifndef BADGE_GESTURE_DA228EC_H
#define BADGE_GESTURE_DA228EC_H

#include <stdbool.h>
#include "capture.h"

int da228ec_configure(bool *changed);
int da228ec_read(struct accel_axes *sample);

#endif
