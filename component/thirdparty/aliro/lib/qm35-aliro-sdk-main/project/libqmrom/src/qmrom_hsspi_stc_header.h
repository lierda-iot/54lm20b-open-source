/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#pragma once

#include <stdint.h>

struct stc {
	union {
		struct stc_header {
			union {
				struct {
					uint8_t reserved : 5;
					uint8_t read : 1;
					uint8_t pre_read : 1;
					uint8_t write : 1;
				} host_flags;
				struct {
					uint8_t reserved : 4;
					uint8_t error : 1;
					uint8_t ready : 1;
					uint8_t out_active : 1;
					uint8_t out_waiting : 1;
				} soc_flags;
				uint8_t raw_flags;
			};
			uint8_t ul;
			uint16_t len;
		} header;
		uint32_t raw_header;
	};
	uint8_t payload[];
} __attribute__((packed));
