#pragma once

#include <stdbool.h>
#include <stdint.h>

struct accel_axes {
    int32_t x;
    int32_t y;
    int32_t z;
};

int da228ec_configure(bool *changed);
int da228ec_read(struct accel_axes *sample);
