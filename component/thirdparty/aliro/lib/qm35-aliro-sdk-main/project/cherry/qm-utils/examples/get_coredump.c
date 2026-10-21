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

bool use_chan_buf = false;
size_t chan_buf_size = 0;

bool use_cd_buf = false;
size_t cd_buf_size = 0;
size_t cd_total_len = 0;

int coredump_read_callback(void *cb_data, void *buf, size_t len)
{
	cd_total_len += len;
	printf("coredump: %ld bytes, %ld total\n", len, cd_total_len);

	if (!use_cd_buf)
		qmchannel_freebuf(buf);

	return 0;
}

int coredump_end_callback(void *cb_data, bool status)
{
	sem_t *sem = cb_data;
	int ret;

	printf("coredump: %s\n", status ? "Success" : "Error");
	cd_total_len = 0;

	ret = sem_post(sem);
	if (ret) {
		ret = -errno;
		perror("sem_post");
	}

	return ret;
}

int coredump_log_callback(void *cb_data, void *buf, size_t len)
{
	char *type = cb_data;
	char *ptr = buf;
	int ret = 0;

	if (type[0] == 'l') {
		/* Assume QLOG messages start with 4 non-printable bytes and end
		 * with a newline character. */
		static bool newline = true;

		if (newline) {
			printf("%s: ", type);
			ptr += 4;
			len -= 4;
		}
		while (len--)
			printf("%c", *ptr++);
		newline = ptr[len] == '\n';
	} else {
		printf("%s: ", type);
		while (len--)
			printf("%02x%s", *ptr++, len ? " " : "");
		printf("\n");
	}

	if (!use_chan_buf)
		qmchannel_freebuf(buf);

	return ret;
}

void usage(char *name)
{
	fprintf(stderr,
		"Usage: %s [-b] [-s N] [-c] [-S M]\n"
		"\t-b:\tUse app-provided buffers for channels\n"
		"\t-s N:\tSet channel buffers size to N\n"
		"\t-c:\tUse app-provided buffer for coredump\n"
		"\t-S M:\tSet coredump buffer size to M\n",
		name);
	exit(EXIT_FAILURE);
}

int main(int argc, char *argv[])
{
	sem_t sem;
	int opt, ret, rc;
	int write_retries = 5;
	qmhandle coredump_hnd, log_hnd, qtrace_hnd;
	char *cd_chan_buf, *log_buf, *qtrace_buf, *cd_data_buf;

	while ((opt = getopt(argc, argv, "bs:cS:")) != -1) {
		switch (opt) {
		case 'b':
			use_chan_buf = true;
			break;
		case 's':
			chan_buf_size = strtoul(optarg, NULL, 0);
			break;
		case 'c':
			use_cd_buf = true;
			break;
		case 'S':
			cd_buf_size = strtoul(optarg, NULL, 0);
			break;
		default:
			usage(argv[0]);
		}
	}
	if (optind < argc)
		usage(argv[0]);

	ret = sem_init(&sem, 0, 0);
	if (ret) {
		ret = -errno;
		perror("sem_init");
		goto sem_error;
	}

	/* Allocate app-provided buffers. */
	if (use_chan_buf) {
		if (!chan_buf_size)
			chan_buf_size = 4096;
		cd_chan_buf = malloc(chan_buf_size);
		log_buf = malloc(chan_buf_size);
		qtrace_buf = malloc(chan_buf_size);
		if (!cd_chan_buf || !log_buf || !qtrace_buf) {
			ret = -ENOMEM;
			goto malloc_error;
		}
	} else {
		cd_chan_buf = log_buf = qtrace_buf = NULL;
	}
	if (use_cd_buf) {
		if (!cd_buf_size)
			cd_buf_size = 65648;
		cd_data_buf = malloc(cd_buf_size);
		if (!cd_data_buf) {
			ret = -ENOMEM;
			goto malloc_error;
		}
	} else {
		cd_data_buf = NULL;
	}

	/* Initialize channels. */
	coredump_hnd = qmu_coredump_init(coredump_read_callback,
					 coredump_end_callback, &sem);
	if (!coredump_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_coredump_init: %s\n", strerror(-ret));
		goto coredump_init_error;
	}
	log_hnd = qmu_log_init(coredump_log_callback, "log");
	if (!log_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_log_init: %s\n", strerror(-ret));
		goto log_init_error;
	}
	qtrace_hnd = qmu_qtrace_init(coredump_log_callback, "qtrace");
	if (!qtrace_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_qtrace_init: %s\n", strerror(-ret));
		goto qtrace_init_error;
	}

	/* Set app-provided channel buffers. */
	ret = qmchannel_setbuf(coredump_hnd, cd_chan_buf, chan_buf_size);
	if (ret) {
		fprintf(stderr, "qmchannel_setbuf(coredump): %s\n",
			strerror(-ret));
		goto setbuf_error;
	}
	ret = qmchannel_setbuf(log_hnd, log_buf, chan_buf_size);
	if (ret) {
		fprintf(stderr, "qmchannel_setbuf(log): %s\n", strerror(-ret));
		goto setbuf_error;
	}
	ret = qmchannel_setbuf(qtrace_hnd, qtrace_buf, chan_buf_size);
	if (ret) {
		fprintf(stderr, "qmchannel_setbuf(qtrace): %s\n",
			strerror(-ret));
		goto setbuf_error;
	}

	/* Set app-provided coredump buffer. */
	ret = qmu_coredump_setbuf(coredump_hnd, cd_data_buf, cd_buf_size);
	if (ret) {
		fprintf(stderr, "qmu_coredump_setbuf: %s\n", strerror(-ret));
		goto setbuf_error;
	}

	/* Start threads. */
	ret = qmu_coredump_start(coredump_hnd);
	if (ret) {
		fprintf(stderr, "qmu_coredump_start: %s\n", strerror(-ret));
		goto setbuf_error;
	}
	ret = qmu_log_start(log_hnd);
	if (ret) {
		fprintf(stderr, "qmu_log_start: %s\n", strerror(-ret));
		goto setbuf_error;
	}
	ret = qmu_qtrace_start(qtrace_hnd);
	if (ret) {
		fprintf(stderr, "qmu_qtrace_start: %s\n", strerror(-ret));
		goto setbuf_error;
	}

	/* Send COREDUMP_FORCE_CMD command. */
	while (write_retries--) {
		ret = qmu_coredump_force(coredump_hnd);
		fprintf(stderr, "qmu_coredump_force: %s\n", strerror(-ret));
		if (!ret)
			break;
		sleep(1);
	}
	if (ret < 0)
		goto setbuf_error;

	/* Wait for "get device info" response. */
	ret = sem_wait(&sem);
	if (ret) {
		ret = -errno;
		perror("sem_wait");
	}
	sleep(2);

setbuf_error:
	rc = qmu_qtrace_destroy(qtrace_hnd);
	if (rc)
		fprintf(stderr, "qmu_qtrace_destroy: %s\n", strerror(-rc));
qtrace_init_error:
	rc = qmu_log_destroy(log_hnd);
	if (rc)
		fprintf(stderr, "qmu_log_destroy: %s\n", strerror(-rc));
log_init_error:
	rc = qmu_coredump_destroy(coredump_hnd);
	if (rc)
		fprintf(stderr, "qmu_coredump_destroy: %s\n", strerror(-rc));
coredump_init_error:
	if (use_cd_buf)
		free(cd_data_buf);
malloc_error:
	if (use_chan_buf) {
		if (qtrace_buf)
			free(qtrace_buf);
		if (log_buf)
			free(log_buf);
		if (cd_chan_buf)
			free(cd_chan_buf);
	}
	rc = sem_destroy(&sem);
	if (rc)
		perror("sem_destroy");
sem_error:
	return ret;
}
