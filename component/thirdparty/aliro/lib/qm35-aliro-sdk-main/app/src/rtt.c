/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "rtt.h"

#include <zephyr/kernel.h>

#include "qmalloc.h"
#include "SEGGER_RTT.h"

LOG_MODULE_REGISTER(rtt, CONFIG_APP_LOG_LEVEL);

/* static variables. */
static bool rtt_initialized = false;

int rtt_channel_init(uint8_t rtt_channel, uint8_t **rtt_upload_buffer,
		     uint32_t rtt_upload_buffer_size,
		     uint8_t **rtt_download_buffer,
		     uint32_t rtt_download_buffer_size, char *buffer_name)
{
	uint8_t *up_buf = NULL, *down_buf = NULL;
	int ret = 0;

	/* Initialize RTT if not alrady done. */
	if (!rtt_initialized) {
		SEGGER_RTT_Init();
		rtt_initialized = true;
	}
	/* Allocate RTT upload and download buffers if not provided by caller. */
	if (rtt_upload_buffer_size && !*rtt_upload_buffer) {
		up_buf = qcalloc(rtt_upload_buffer_size, sizeof(uint8_t));
		if (!up_buf) {
			ret = -ENOMEM;
			goto err_alloc;
		}
		*rtt_upload_buffer = up_buf;
	}
	if (rtt_download_buffer_size && !*rtt_download_buffer) {
		down_buf = qcalloc(rtt_download_buffer_size, sizeof(uint8_t));
		if (!down_buf) {
			ret = -ENOMEM;
			goto err_alloc;
		}
		*rtt_download_buffer = down_buf;
	}

	/* Configure RTT upload buffer. */
	if (rtt_upload_buffer_size) {
		ret = SEGGER_RTT_ConfigUpBuffer(
		    rtt_channel, buffer_name, *rtt_upload_buffer,
		    rtt_upload_buffer_size, SEGGER_RTT_MODE_BLOCK_IF_FIFO_FULL);
		if (ret < 0) {
			ret = -EIO;
			LOG_ERR("Failed to config RTT upload buffer: %s.",
				strerror(-ret));
			goto err_alloc;
		}
	}

	/* Configure RTT download buffer. */
	if (rtt_download_buffer_size) {
		ret = SEGGER_RTT_ConfigDownBuffer(
		    rtt_channel, buffer_name, *rtt_download_buffer,
		    rtt_download_buffer_size,
		    SEGGER_RTT_MODE_BLOCK_IF_FIFO_FULL);
		if (ret < 0) {
			ret = -EIO;
			LOG_ERR("Failed to config RTT download buffer: %s.",
				strerror(-ret));
			goto err_down;
		}
	}
	return 0;

err_down:
	/* Buffer provided won't be valid anymore. */
	SEGGER_RTT_ConfigUpBuffer(rtt_channel, NULL, NULL, 0, 0);
err_alloc:
	/* Free on error, only if allocated locally. */
	if (up_buf) {
		*rtt_upload_buffer = NULL;
		qfree(up_buf);
	}
	if (down_buf) {
		*rtt_download_buffer = NULL;
		qfree(down_buf);
	}
	return ret;
}

void rtt_channel_deinit(uint8_t rtt_channel, uint8_t *rtt_upload_buffer,
			uint8_t *rtt_download_buffer)
{
	if (rtt_upload_buffer) {
		/* Buffer provided won't be valid anymore. */
		SEGGER_RTT_ConfigUpBuffer(rtt_channel, NULL, NULL, 0, 0);
		qfree(rtt_upload_buffer);
	}
	if (rtt_download_buffer) {
		SEGGER_RTT_ConfigDownBuffer(rtt_channel, NULL, NULL, 0, 0);
		qfree(rtt_download_buffer);
	}
}
