/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

extern unsigned int cherry_log_level;

#ifndef LOG_TAG
#define LOG_TAG "aliro_uwb_adapter"
#endif
#define QLOG_CURRENT_LEVEL cherry_log_level

#include <qlog.h>
