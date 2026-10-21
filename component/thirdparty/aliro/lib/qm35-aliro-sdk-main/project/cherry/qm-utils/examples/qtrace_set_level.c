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

bool use_app_buf = false;
size_t app_buf_size = 0;

/* Debug function */
static void dump_buffer(char *name, unsigned char *buffer, unsigned int len)
{
	unsigned int i;

	fprintf(stderr, "%s:\n", name);
	for (i = 0; i < len; i++) {
		fprintf(stderr, "%02x ", buffer[i]);
		if ((i != 0) && ((i % 31) == 0))
			fprintf(stderr, "\n");
	}
	fprintf(stderr, "\n");
}

int qtrace_read_callback(void *cb_data, void *buf, size_t len)
{
	int ret;
	sem_t *sem = cb_data;

	fprintf(stderr, "---- APP: qtrace_read_callback ----\n");
	fprintf(stderr, "qtrace: %ld bytes\n", len);

	dump_buffer("qtrace_read_callback: ", (unsigned char *)buf,
		    (unsigned int)len);

	// Release semaphore
	ret = sem_post(sem);
	if (ret) {
		ret = -errno;
		perror("sem_post");
	}

	return 0;
}

void usage(char *name)
{
	fprintf(stderr,
		"Usage: %s [- m Id] [-l Lvl]\n"
		"\t-m:\tSet module id for which to set qtrace level.\n"
		"\t-l:\tQtrace level to set for given module id.\n",
		name);
	exit(EXIT_FAILURE);
}

int main(int argc, char *argv[])
{
	sem_t sem;
	int opt, ret, rc;
	int write_retries = 5;
	qmhandle qtrace_hnd;
	char *app_qtrace_buf;
	uint8_t module_id = 0xFF;
	uint8_t qtrace_level = 0xFF;

	while ((opt = getopt(argc, argv, "m:l:")) != -1) {
		switch (opt) {
		case 'm':
			module_id = strtoul(optarg, NULL, 0);
			break;
		case 'l':
			qtrace_level = strtoul(optarg, NULL, 0);
			break;

		default:
			usage(argv[0]);
		}
	}
	if (optind < argc)
		usage(argv[0]);

	if (module_id == 0xFF) {
		fprintf(stderr, "Module Id parameter is mandatory.\n");
		usage(argv[0]);
	}

	if (qtrace_level == 0xFF) {
		fprintf(stderr, "Qtrace level parameter is mandatory.\n");
		usage(argv[0]);
	}

	fprintf(stderr, "sem_init\n");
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
		fprintf(stderr, "app_buf_size = %d\n", (int)app_buf_size);
		app_qtrace_buf = malloc(app_buf_size);
		if (!app_qtrace_buf) {
			ret = -ENOMEM;
			goto calloc_error;
		}
	} else {
		app_qtrace_buf = NULL;
	}

	/* Initialize channels. */
	qtrace_hnd = qmu_qtrace_init(qtrace_read_callback, &sem);
	if (!qtrace_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_qtrace_init: %s\n", strerror(-ret));
		goto qtrace_init_error;
	}

	/* Start threads. */
	ret = qmu_qtrace_start(qtrace_hnd);
	if (ret) {
		fprintf(stderr, "qmu_qtrace_start: %s\n", strerror(-ret));
		goto error;
	}

	/* Send GET_SOURCES command. */
	while (write_retries--) {
		ret = qmu_qtrace_set_level(qtrace_hnd, module_id, qtrace_level);
		if (!ret)
			break;
		sleep(1);
	}
	if (ret < 0)
		goto error;

	/* Wait for "get device info" response. */
	fprintf(stderr, "sem_wait -->\n");
	ret = sem_wait(&sem);
	if (ret) {
		ret = -errno;
		perror("sem_wait");
	}
	fprintf(stderr, "sem_wait exit\n");
	sleep(2);

error:
	rc = qmu_qtrace_destroy(qtrace_hnd);
	if (rc)
		fprintf(stderr, "qmu_qtrace_destroy: %s\n", strerror(-rc));
qtrace_init_error:
calloc_error:
	if (use_app_buf) {
		if (app_qtrace_buf)
			free(app_qtrace_buf);
	}
	rc = sem_destroy(&sem);
	if (rc)
		perror("sem_destroy");
sem_error:
	return ret;
}
