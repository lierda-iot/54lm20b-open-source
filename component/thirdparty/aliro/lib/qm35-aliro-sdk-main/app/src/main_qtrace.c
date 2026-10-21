/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <unistd.h>
#include <getopt.h>
#include <string.h>
#include "qmutils/qmutils.h"
#include <qmalloc.h>

#include "SEGGER_RTT.h" /* To output qtrace on JLink RTT. */
#include "rtt.h"

/* RTT Channel used for sending QTRACE to Host. */
#define QTRACE_RTT_CHANNEL 1

LOG_MODULE_REGISTER(main_qtrace, CONFIG_APP_LOG_LEVEL);

/* qtrace command options. */
#define OPTSTR "se"

/* qtrace context definition. */
struct qtrace_context {
	/* Context handle. */
	qmhandle qtrace_hnd;

	/* SEGGER RTT params. */
	uint8_t *qtrace_buffer_up;
};

/* static variables. */
static struct qtrace_context *qtrace_ctx = NULL;

static int qtrace_read_callback(void *cb_data, void *buf, size_t len)
{
	int ret = 0;

	/* Send qtrace on JLink RTT. */
	ret = SEGGER_RTT_Write(QTRACE_RTT_CHANNEL, buf, len);
	if (ret != len) {
		/* Buffer is full. */
		ret = -EIO;
	}

	return ret;
}

static void free_context_memory(void)
{
	rtt_channel_deinit(QTRACE_RTT_CHANNEL, qtrace_ctx->qtrace_buffer_up,
			   NULL);
	qfree(qtrace_ctx);
	qtrace_ctx = NULL;
}

static int qtrace_start(void)
{
	int ret;

	/* Context already allocated ? */
	if (qtrace_ctx) {
		LOG_INF("QTRACE already started.");
		return -ENXIO;
	}
	/* Allocate new context. */
	qtrace_ctx = qcalloc(1, sizeof(struct qtrace_context));
	if (!qtrace_ctx) {
		return -ENOMEM;
	}
	/* Initialize qtrace channel. */
	qtrace_ctx->qtrace_hnd =
	    qmu_qtrace_init(&qtrace_read_callback, "qtrace");
	if (!qtrace_ctx->qtrace_hnd) {
		ret = -EIO;
		LOG_ERR("qmu_qtrace_init: %s.", strerror(-ret));
		goto err;
	}
	/* Init RTT channel connection with host. */
	ret = rtt_channel_init(QTRACE_RTT_CHANNEL,
			       &qtrace_ctx->qtrace_buffer_up, BUFFER_SIZE_UP,
			       NULL, 0, "QTRACEOUT");
	if (ret < 0) {
		/* Close already opened qtrace channel. */
		if (qmu_qtrace_destroy(qtrace_ctx->qtrace_hnd) < 0) {
			LOG_ERR("qmu_qtrace_destroy error.");
		}
		LOG_ERR("Failed to initialize RTT channel: %s.",
			strerror(-ret));
		goto err;
	}
	return 0;
err:
	free_context_memory();
	return ret;
}

static int qtrace_stop(void)
{
	int ret = 0;

	/* Stop qtrace channel. */
	if (!qtrace_ctx) {
		LOG_INF("qtrace channel not initialized.");
		return -ENXIO;
	}
	if (qtrace_ctx->qtrace_hnd) {
		/* Close qtrace channel. */
		ret = qmu_qtrace_destroy(qtrace_ctx->qtrace_hnd);
		if (ret < 0) {
			LOG_ERR("qmu_qtrace_destroy: %s.", strerror(-ret));
			ret = -ENXIO;
		}
	}
	/* Free context in all cases */
	free_context_memory();

	return ret;
}

int main_qtrace(int argc, char *argv[])
{
	int ret = 0;
	int opt = 0;
	bool start_req = false;
	bool end_req = false;

	/* Needed for Zephyr. */
	getopt_init();

	/* Manage options. */
	while ((opt = getopt(argc, argv, OPTSTR)) != -1) {
		switch (opt) {
		case 's': /* Start qtrace. */
			start_req = true;
			break;
		case 'e': /* End qtrace. */
			end_req = true;
			break;
		default: {
			LOG_ERR("Invalid argument '-%c'\n", opt);
			ret = -EINVAL;
			goto exit;
		}
		}
	}
	/* Both options cannot be present at same time. */
	if (start_req && end_req) {
		/* Invalid call. */
		LOG_ERR(
		    "Both options '-s' and '-e' cannot be used at the same time.");
		ret = -EINVAL;
	} else {
		if (start_req)
			ret = qtrace_start();
		else if (end_req)
			ret = qtrace_stop();
	}

exit:
	return ret;
}
