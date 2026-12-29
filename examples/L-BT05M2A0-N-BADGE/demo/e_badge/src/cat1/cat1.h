#pragma once

enum cat1_signal {
    CAT1_SEARCH, CAT1_NO_SIM, CAT1_PIN, CAT1_DENIED, CAT1_POWER, CAT1_ERROR,
    CAT1_UNKNOWN, CAT1_ONE, CAT1_TWO, CAT1_THREE, CAT1_FOUR
};

void cat1_start(void);
void cat1_shutdown(void);
enum cat1_signal cat1_signal_get(void);
