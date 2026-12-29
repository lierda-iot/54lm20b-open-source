#pragma once
#include "liot_gnss.h"

#define NMEA_CAPACITY 128
bool nmea_parse(const char *line, struct liot_gnss_event *event);
