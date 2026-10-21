/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <stdint.h>

int rtt_channel_init(uint8_t rtt_channel, uint8_t **rtt_upload_buffer,
		     uint32_t rtt_upload_buffer_size,
		     uint8_t **rtt_download_buffer,
		     uint32_t rtt_download_buffer_size, char *buffer_name);

void rtt_channel_deinit(uint8_t rtt_channel, uint8_t *rtt_upload_buffer,
			uint8_t *rtt_download_buffer);
