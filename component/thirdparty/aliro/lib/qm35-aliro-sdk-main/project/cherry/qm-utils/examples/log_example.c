/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <errno.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "qmutils/qmutils.h"

#include <stdint.h>

enum { API_GET_LOG_SOURCES, API_GET_LOG_LEVEL, API_SET_LOG_LEVEL };

/* LOG definitions */
struct log_header {
	uint16_t command_id;
	uint16_t body_size;
};

enum log_commands_id {
	LOG_TRACE_NTF = 0,
	SET_LOG_LEVEL = 1,
	GET_LOG_LEVEL = 2,
	GET_LOG_SOURCES = 3,
};

void usage(char *name)
{
	fprintf(stderr,
		"Usage: %s [-1] [-2] [-3] [-m Id] [-l Lvl]\n"
		"\t-0:\tCall get log sources API.\n"
		"\t-1:\tCall get log level API for a given module Id.\n"
		"\t-2:\tCall set log level API for a given module Id.\n"
		"\t-m:\tSet module id for which to get or set log level (-2 or -3).\n"
		"\t-l:\tLog level to set for given module id (-3).\n"
		"\n",
		name);
	exit(EXIT_FAILURE);
}

static int log_read_callback(void *cb_data, void *buf, size_t len)
{
	int ret;
	size_t buf_len = 0;
	sem_t *sem = cb_data;
	struct log_header hdr;
	char *ptr = (char *)buf + sizeof(hdr);

	fprintf(stderr, "---- APP: log_read_callback ----\n");
	fprintf(stderr, "log: %ld bytes\n", len);

	if (len >= sizeof(hdr)) {
		memcpy(&hdr, buf, sizeof(hdr));
	} else {
		return -EINVAL;
	}

	if (hdr.command_id == LOG_TRACE_NTF) {
		fprintf(stderr,
			"---------------------------------------------\n");
		fprintf(stderr, "Log = %s", ptr);
	} else if (hdr.command_id == GET_LOG_SOURCES) {
		char *end = (char *)buf + len;
		fprintf(stderr,
			"---------------------------------------------\n");
		fprintf(stderr, "Module count = %d\n", *ptr++);
		while (ptr < end) {
			fprintf(stderr,
				"---------------------------------------------\n");
			fprintf(stderr, "Module ID = %d\n", *ptr++);
			buf_len++;
			fprintf(stderr, "Log level = %d\n", *ptr++);
			buf_len++;
			fprintf(stderr, "Name      = %s\n", ptr);
			ptr += strlen(ptr) + 1;
		}
		ret = sem_post(sem);
		if (ret) {
			ret = -errno;
			perror("sem_post");
		}
	} else if (hdr.command_id == GET_LOG_LEVEL) {
		fprintf(stderr,
			"---------------------------------------------\n");
		fprintf(stderr, "Module ID = %d\n", *ptr++);
		fprintf(stderr, "Log level = %d\n", *ptr++);

		// Release semaphore
		ret = sem_post(sem);
		if (ret) {
			ret = -errno;
			perror("sem_post");
		}
	} else if (hdr.command_id == SET_LOG_LEVEL) {
		fprintf(stderr,
			"---------------------------------------------\n");
		fprintf(stderr, "Module ID     = %d\n", *ptr++);
		fprintf(stderr, "New log level = %d\n", *ptr++);

		// Release semaphore
		ret = sem_post(sem);
		if (ret) {
			ret = -errno;
			perror("sem_post");
		}
	} else {
		/* TODO: Manage here other log packets */
	}
	return 0;
}

int main(int argc, char *argv[])
{
	sem_t sem;
	int opt, ret, rc;
	int write_retries = 5;
	unsigned char feature = 0xFF;
	uint8_t module_id = 0xFF;
	uint8_t log_level = 0xFF;
	qmhandle log_hnd;
	char *app_log_buf;
	bool use_app_buf = false;
	size_t app_buf_size = 0;

	while ((opt = getopt(argc, argv, "012m:l:")) != -1) {
		switch (opt) {
		case '0':
			feature = API_GET_LOG_SOURCES;
			break;
		case '1':
			feature = API_GET_LOG_LEVEL;
			break;
		case '2':
			feature = API_SET_LOG_LEVEL;
			break;
		case 'm':
			module_id = strtoul(optarg, NULL, 0);
			break;
		case 'l':
			log_level = strtoul(optarg, NULL, 0);
			break;
		default:
			fprintf(stderr, "Usage: %s [options]\n", argv[0]);
			exit(EXIT_FAILURE);
		}
	}

	if ((optind < argc) || (feature == 0xFF))
		usage(argv[0]);

	if ((feature == 0x01) && (module_id == 0xFF))
		usage(argv[0]);

	if ((feature == 0x02) && ((module_id == 0xFF) || (log_level == 0xFF)))
		usage(argv[0]);

	ret = sem_init(&sem, 0, 0);
	if (ret) {
		ret = -errno;
		perror("sem_init");
		goto sem_error;
	}

	/* Allocate app-provided buffers. */
	if (use_app_buf) {
		if (!app_buf_size)
			app_buf_size = 4096;
		fprintf(stderr, "app_buf_size = %d\n",
			(unsigned int)app_buf_size);
		app_log_buf = malloc(app_buf_size);
		if (!app_log_buf) {
			ret = -ENOMEM;
			goto calloc_error;
		}
	} else {
		app_log_buf = NULL;
	}

	/* Initialize channels. */
	log_hnd = qmu_log_init(log_read_callback, &sem);
	if (!log_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_log_init: %s\n", strerror(-ret));
		goto log_init_error;
	}

	/* Start threads. */
	fprintf(stderr, "log_start\n");
	ret = qmu_log_start(log_hnd);
	if (ret) {
		fprintf(stderr, "qmu_log_start: %s\n", strerror(-ret));
		goto error;
	}

	/* Send GET_SOURCES command. */
	while (write_retries--) {
		switch (feature) {
		case API_GET_LOG_SOURCES:
			ret = qmu_log_get_sources(log_hnd);
			break;
		case API_GET_LOG_LEVEL:
			ret = qmu_log_get_level(log_hnd, module_id);
			break;
		case API_SET_LOG_LEVEL:
			ret = qmu_log_set_level(log_hnd, module_id, log_level);
			break;
		default:
			fprintf(stderr, "Internal error ! Unknown API %d\n",
				feature);
			ret = -EINVAL;
			break;
		}
		if (!ret)
			break;
		sleep(1);
	}
	if (ret < 0)
		goto error;

	/* Wait for "get device info" response. */
	ret = sem_wait(&sem);
	if (ret) {
		ret = -errno;
		perror("sem_wait");
	}
	fprintf(stderr, "sem_wait exit\n");
	sleep(2);

error:
	rc = qmu_log_destroy(log_hnd);
	if (rc)
		fprintf(stderr, "qmu_log_destroy: %s\n", strerror(-rc));
log_init_error:
calloc_error:
	if (use_app_buf) {
		if (app_log_buf)
			free(app_log_buf);
	}
	rc = sem_destroy(&sem);
	if (rc)
		perror("sem_destroy");
sem_error:
	return ret;
}
