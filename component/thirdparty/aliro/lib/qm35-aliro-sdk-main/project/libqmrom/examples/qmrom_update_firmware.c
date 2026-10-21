/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-QORVO-1
 */

#include <errno.h>
#include <stdio.h>

#include <qmrom_utils.h>

int main(int argc, char *argv[])
{
	if (argc < 2) {
		printf("Usage: %s <firmware>\n", argv[0]);
		return -EINVAL;
	}

	return qmrom_update_firmware_uci_helper(argv[1]);
}
