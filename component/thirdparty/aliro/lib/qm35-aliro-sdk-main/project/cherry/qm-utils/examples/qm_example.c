/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <errno.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "qmutils/qmutils.h"

enum { API_QM_RESET, API_QM_FW_UPDATE };

/**
 * qm_handle_data() - Callback for the qmchannel_read() function.
 * @cb_data: Callback data.
 * @buf: Buffer to use.
 * @len: Length of the buffer.
 *
 * Return: 0 on success, else a negative error code.
 */
static int qm_handle_data(void *cb_data, void *buf, size_t len)
{
	int ret = 0;

	fprintf(stderr, "qm_handle_data\n");

	return ret;
}

void usage(char *name)
{
	fprintf(stderr,
		"Usage: %s [-b]\n"
		"\t-0:\tCall qm_reset API.\n"
		"\t-1:\tCall qm_fw_update API.\n"
		"\t-b:\tFor reset, set bootrom mode to inactive (0) or active (1).\n"
		"\t-f:\tFor FW update, set FW filename\n",
		name);
	exit(EXIT_FAILURE);
}

int main(int argc, char *argv[])
{
	sem_t sem;
	int opt, ret, rc;
	qmhandle uci_hnd;
	uint8_t feature = 0xFF;
	uint8_t bootrom_mode = 0xFF;
	char fw_filename[64] = { 0 };
	char *ptr_fw_filename = NULL;

	while ((opt = getopt(argc, argv, "01b:f:")) != -1) {
		switch (opt) {
		case '0':
			feature = API_QM_RESET;
			break;
		case '1':
			feature = API_QM_FW_UPDATE;
			break;
		case 'b':
			bootrom_mode = strtoul(optarg, NULL, 0);
			break;
		case 'f':
			strncpy(fw_filename, optarg, 64);
			break;
		default:
			fprintf(stderr, "Usage: %s [options]\n", argv[0]);
			exit(EXIT_FAILURE);
		}
	}

	if ((optind < argc) || (feature == 0xFF))
		usage(argv[0]);

	if ((bootrom_mode == 0xFF) && (feature == 0x00))
		usage(argv[0]);

	fprintf(stderr, "sem_init\n");
	ret = sem_init(&sem, 0, 0);
	if (ret) {
		ret = -errno;
		perror("sem_init");
		goto sem_error;
	}

	uci_hnd = qmu_uci_init(qm_handle_data, &sem);
	if (!uci_hnd) {
		ret = -ENXIO;
		fprintf(stderr, "qmu_uci_init: %s\n", strerror(-ret));
		goto uci_init_error;
	}

	/* Start threads. */
	ret = qmu_uci_start(uci_hnd);
	if (ret) {
		fprintf(stderr, "qmu_uci_start: %s\n", strerror(-ret));
		goto uci_init_error;
	}

	switch (feature) {
	case 0:
		ret = qmu_reset(uci_hnd, (bootrom_mode == 1) ? true : false);
		fprintf(stderr, "qmu_reset: ret = %d\n", ret);
		break;
	case 1:
		/* Set FW filename if present */
		if (fw_filename[0] != '\0')
			ptr_fw_filename = fw_filename;
		/* Update FW */
		ret = qmu_fwupdate(uci_hnd, ptr_fw_filename);
		fprintf(stderr, "qmu_fwupdate ret = %d\n", ret);
		break;
	default:
		fprintf(stderr, "Internal error ! Unknown API %d\n", feature);
		ret = -EINVAL;
		break;
	}

uci_init_error:
	rc = qmu_uci_destroy(uci_hnd);
	if (rc)
		perror("qmu_uci_destroy");
	rc = sem_destroy(&sem);
	if (rc)
		perror("sem_destroy");
sem_error:
	return ret;
}
