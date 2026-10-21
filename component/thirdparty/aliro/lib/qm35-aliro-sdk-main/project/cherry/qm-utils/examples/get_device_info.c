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

int uci_callback(void *cb_data, void *buf, size_t len)
{
	sem_t *sem = cb_data;
	char *ptr = buf;
	int i = len;
	int ret = 0;

	while (i--)
		printf("%02x%s", *ptr++, i ? " " : "");
	printf("\n");

	/* Release semaphore once "get device info" response has been completely
	 * received. */
	ptr = buf;
	if (ptr[0] == 0x40 && ptr[1] == 2) {
		ret = sem_post(sem);
		if (ret) {
			ret = -errno;
			perror("sem_post");
		}
	}

	if (!use_chan_buf)
		qmchannel_freebuf(buf);

	return ret;
}

int device_info_log_callback(void *cb_data, void *buf, size_t len)
{
	char *type = cb_data;
	char *ptr = buf;
	int ret = 0;

	if (type[0] == 'l') {
		if (*((short *)buf) == 0 /* LOG_TRACE_NTF */) {
			printf("%s: ", type);
			/* QLOG messages start with a 4-byte header. */
			ptr += 4;
			len = *((short *)((char *)buf + 2));
			while (len--)
				printf("%c", *ptr++);
			/* Assume QLOG messages end with a newline character. */
		}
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
		"Usage: %s [-b] [-s N]\n"
		"\t-b:\tUse app-provided buffers for channels\n"
		"\t-s N:\tSet channel buffers size to N\n",
		name);
	exit(EXIT_FAILURE);
}

int main(int argc, char *argv[])
{
	sem_t sem;
	int opt, ret, rc;
	int write_retries = 5;
	qmhandle uci_hnd, log_hnd, qtrace_hnd;
	char *uci_buf, *log_buf, *qtrace_buf;

	while ((opt = getopt(argc, argv, "bs:")) != -1) {
		switch (opt) {
		case 'b':
			use_chan_buf = true;
			break;
		case 's':
			chan_buf_size = strtoul(optarg, NULL, 0);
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

	/* Allocate app-provided channel buffers. */
	if (use_chan_buf) {
		if (!chan_buf_size)
			chan_buf_size = 4096;
		uci_buf = malloc(chan_buf_size);
		log_buf = malloc(chan_buf_size);
		qtrace_buf = malloc(chan_buf_size);
		if (!uci_buf || !log_buf || !qtrace_buf) {
			ret = -ENOMEM;
			goto malloc_error;
		}
	} else {
		uci_buf = log_buf = qtrace_buf = NULL;
	}

	/* Initialize channels. */
	uci_hnd = qmu_uci_init(uci_callback, &sem);
	if (!uci_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_uci_init: %s\n", strerror(-ret));
		goto malloc_error;
	}
	log_hnd = qmu_log_init(device_info_log_callback, "log");
	if (!log_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_log_init: %s\n", strerror(-ret));
		goto log_init_error;
	}
	qtrace_hnd = qmu_qtrace_init(device_info_log_callback, "qtrace");
	if (!qtrace_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_qtrace_init: %s\n", strerror(-ret));
		goto qtrace_init_error;
	}

	/* Set app-provided channel buffers. */
	ret = qmchannel_setbuf(uci_hnd, uci_buf, chan_buf_size);
	if (ret) {
		fprintf(stderr, "qmchannel_setbuf(uci): %s\n", strerror(-ret));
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

	/* Start threads. */
	ret = qmu_uci_start(uci_hnd);
	if (ret) {
		fprintf(stderr, "qmu_uci_start: %s\n", strerror(-ret));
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

	/* Send "get device info" command. */
	while (write_retries--) {
		ret = qmchannel_write(uci_hnd, (char[]){ 0x20, 2, 0, 0 }, 4);
		if (ret > 0)
			ret = 0;
		fprintf(stderr, "qmchannel_write: %s\n", strerror(-ret));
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

setbuf_error:
	rc = qmu_qtrace_destroy(qtrace_hnd);
	if (rc)
		fprintf(stderr, "qmu_qtrace_destroy: %s\n", strerror(-rc));
qtrace_init_error:
	rc = qmu_log_destroy(log_hnd);
	if (rc)
		fprintf(stderr, "qmu_log_destroy: %s\n", strerror(-rc));
log_init_error:
	rc = qmu_uci_destroy(uci_hnd);
	if (rc)
		fprintf(stderr, "qmu_uci_destroy: %s\n", strerror(-rc));
malloc_error:
	if (use_chan_buf) {
		if (qtrace_buf)
			free(qtrace_buf);
		if (log_buf)
			free(log_buf);
		if (uci_buf)
			free(uci_buf);
	}
	rc = sem_destroy(&sem);
	if (rc)
		perror("sem_destroy");
sem_error:
	return ret;
}
