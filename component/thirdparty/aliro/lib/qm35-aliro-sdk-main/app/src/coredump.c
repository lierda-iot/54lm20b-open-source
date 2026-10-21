/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <getopt.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "drivers/uwb/shell.h"
#include "qmalloc.h"
#include "qmutils/qmutils.h"
#include "SEGGER_RTT.h" /* To output coredump on JLink RTT. */
#include "rtt.h"

LOG_MODULE_REGISTER(coredump, CONFIG_APP_LOG_LEVEL);

/* RTT Channel used for sending coredump to Host. */
#define COREDUMP_RTT_CHANNEL 2

/* channel app buffer size (in bytes) */
#define COREDUMP_CHANNEL_BUFFER_SIZE 1024

/* coredump app buffer size (in bytes) */
#define COREDUMP_APP_BUFFER_SIZE 1024

/* coredump read timeout in seconds. */
#define COREDUMP_TIMEOUT 2

/* coredump command options. */
#define OPTSTR "sep"

/* coredump context definition. */
struct coredump_context {
	/* Context handle. */
	qmhandle handle;
	/* Low-level channel buffer. */
	uint8_t *channel_buffer;
	/* Application buffer. */
	uint8_t *coredump_buffer;
	/* SEGGER RTT UP buffer. */
	uint8_t *rtt_buffer_up;
	/* Coredump size. */
	uint32_t coredump_size;
	/* Purge coredump only. */
	bool purge_only;
};

/* static variables. */
static struct coredump_context *coredump_ctx = NULL;

static int coredump_force(void)
{
	int ret = 0;

	if (!coredump_ctx) {
		LOG_ERR("Coredump listener not started.");
		return -EINVAL;
	}

	ret = qmu_coredump_force(coredump_ctx->handle);
	if (ret) {
		ret = -EIO;
		LOG_ERR("qmu_coredump_force: %s.", strerror(-ret));
	}

	return ret;
}

static int coredump_reset(void)
{
	int ret = 0;

	if (!coredump_ctx) {
		LOG_ERR("Coredump listener not started.");
		return -EINVAL;
	}

	ret = qmu_reset(coredump_ctx->handle, false);
	if (ret) {
		ret = -EIO;
		LOG_ERR("qmu_reset: %s.", strerror(-ret));
	}
	return ret;
}

static int coredump_read_callback(void *cb_data, void *buf, size_t len)
{
	int ret = 0;

	if (coredump_ctx->purge_only)
		return ret;

	/* Send packet on JLink RTT. */
	while (len) {
		ret = SEGGER_RTT_Write(COREDUMP_RTT_CHANNEL, buf, len);
		if (ret < 0)
			break;
		if (ret > 0) {
			len -= ret;
			ret = 0;
		}
	}
	return ret;
}

static int coredump_end_callback(void *cb_data, bool status)
{
	/* Display status. */
	LOG_INF("Coredump received status: %s\n", status ? "Success" : "Error");
	return 0;
}

static void free_context_memory(void)
{
	rtt_channel_deinit(COREDUMP_RTT_CHANNEL, coredump_ctx->rtt_buffer_up,
			   NULL);

	if (coredump_ctx->channel_buffer)
		qfree(coredump_ctx->channel_buffer);
	if (coredump_ctx->coredump_buffer)
		qfree(coredump_ctx->coredump_buffer);

	qfree(coredump_ctx);
	coredump_ctx = NULL;
}

static int coredump_start(int purge_only)
{
	int ret = 0;

	if (coredump_ctx) {
		LOG_ERR("Coredump listener already started.");
		return -EINVAL;
	}

	/* Allocate a context. */
	coredump_ctx = qcalloc(1, sizeof(struct coredump_context));
	if (!coredump_ctx) {
		return -ENOMEM;
	}

	/* Initialize coredump channel. */
	coredump_ctx->handle = qmu_coredump_init(
	    coredump_read_callback, coredump_end_callback, coredump_ctx);
	if (!coredump_ctx->handle) {
		ret = -EIO;
		LOG_ERR("qmu_coredump_init: %s.", strerror(-ret));
		goto err;
	}
	/* Allocate a channel buffer for coredump. */
	coredump_ctx->channel_buffer =
	    qcalloc(COREDUMP_CHANNEL_BUFFER_SIZE, sizeof(uint8_t));
	if (!coredump_ctx->channel_buffer) {
		ret = -ENOMEM;
		goto err;
	}
	/* Set app-provided channel buffer. */
	ret = qmchannel_setbuf(coredump_ctx->handle,
			       coredump_ctx->channel_buffer,
			       COREDUMP_CHANNEL_BUFFER_SIZE);
	if (ret) {
		ret = -EIO;
		LOG_ERR("qmchannel_setbuf: %s.", strerror(-ret));
		goto err;
	}
	/* Allocate a buffer for coredump. */
	coredump_ctx->coredump_buffer =
	    qcalloc(COREDUMP_APP_BUFFER_SIZE, sizeof(uint8_t));
	if (!coredump_ctx->coredump_buffer) {
		ret = -ENOMEM;
		goto err;
	}
	/* Set app-provided coredump buffer. */
	ret = qmu_coredump_setbuf(coredump_ctx->handle,
				  coredump_ctx->coredump_buffer,
				  COREDUMP_APP_BUFFER_SIZE);
	if (ret) {
		ret = -EIO;
		LOG_ERR("qmu_coredump_setbuf: %s.", strerror(-ret));
		goto err;
	}

	/* Initialize RTT if necessary. */
	if (!purge_only) {
		ret = rtt_channel_init(COREDUMP_RTT_CHANNEL,
				       &coredump_ctx->rtt_buffer_up,
				       BUFFER_SIZE_UP, NULL, 0, "COREDUMPRTT");
		if (ret) {
			LOG_ERR("rtt_channel_init: %s.", strerror(-ret));
			goto err;
		}
	}

	coredump_ctx->purge_only = purge_only;
	return 0;

err:
	if (coredump_ctx->handle) {
		qmu_coredump_destroy(coredump_ctx->handle);
	}
	free_context_memory();
	return ret;
}

static int coredump_stop(void)
{
	int ret = 0;

	if (!coredump_ctx) {
		LOG_ERR("Coredump listener was not started.");
		return -EINVAL;
	}

	/* Stop coredump channel. */
	if (coredump_ctx->handle) {
		/* Close coredump channel. */
		ret = qmu_coredump_destroy(coredump_ctx->handle);
		if (ret < 0) {
			LOG_ERR("qmu_coredump_destroy: %s.", strerror(-ret));
			ret = -ENXIO;
		}
	}
	/* Free context in all cases */
	free_context_memory();
	return ret;
}

int uwb_coredump_cmd(const struct shell *shell, size_t argc, char **argv)
{
	bool start = false, stop = false, purge = false;
	int ret = 0;
	int opt = 0;

	/* Needed for Zephyr. */
	getopt_init();

	/* Manage options. */
	while ((opt = getopt(argc, argv, OPTSTR)) != -1) {
		switch (opt) {
		case 'p': /* Purge coredump without output. */
			purge = true;
			break;
		case 's': /* start coredump listener. */
			start = true;
			break;
		case 'e': /* stop coredump listener. */
			stop = true;
			break;
		default:
			LOG_ERR("Invalid argument '-%c'\n", opt);
			ret = -EINVAL;
			goto err;
		}
	}
	if (start && stop) {
		LOG_ERR("Cannot use -s and -e at same time.");
		ret = -EINVAL;
		goto err;
	}
	if (start) {
		ret = coredump_start(purge);
		if (ret) {
			LOG_ERR("coredump_start: %s.", strerror(-ret));
			goto err;
		}
		LOG_INF("Coredump listener is started.");
		if (!purge) {
			LOG_INF("Start JLinkRTTLogger on your PC to get them.");
			LOG_INF("For example on nRF52 board:");
			LOG_INF("JLinkRTTLogger -if swd -speed 4000 "
				"-device NRF52840_XXAA -RTTChannel 2 "
				"~/coredump.bin");
		}
	} else if (stop) {
		ret = coredump_stop();
		if (ret) {
			LOG_ERR("coredump_stop: %s.", strerror(-ret));
			goto err;
		}
	} else if (optind < argc) {
		if (strcmp(argv[optind], "force") == 0) {
			ret = coredump_force();
			if (ret) {
				LOG_ERR("coredump_force: %s.", strerror(-ret));
				goto err;
			}
		} else if (strcmp(argv[optind], "reset") == 0) {
			ret = coredump_reset();
			if (ret) {
				LOG_ERR("coredump_reset: %s.", strerror(-ret));
				goto err;
			}
		} else {
			LOG_ERR("Unknown argument %s.", argv[optind]);
		}
	} else {
		LOG_ERR("Missing required argument (-s, -e, force or reset).");
	}

err:
	return ret;
}
