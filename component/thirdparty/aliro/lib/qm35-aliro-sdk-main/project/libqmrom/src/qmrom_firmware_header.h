/*
 * SPDX-FileCopyrightText: Copyright (c) 2022 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#pragma once

#include <stdint.h>

#define MAGIC_STR_TO_U32(x) \
	(uint32_t)((x[3]) | (x[2] << 8) | (x[1] << 16) | (x[0] << 24))
#define CERT_VER_TO_U32(maj, min) (uint32_t)(((maj) << 16) | ((min) << 24))

#define SECURE_BOOT_KEY_CERT_MAGIC_NUMBER MAGIC_STR_TO_U32("SBkc")
#define SECURE_BOOT_CONTENT_CERT_MAGIC_NUMBER MAGIC_STR_TO_U32("SBcc")
#define SECURE_BOOT_CERT_HBK_LOCATION 12
#define SECURE_BOOT_CERT_HBK_MASK 0x0f
#define SECURE_BOOT_KEY_CERT_SIZE 840
#define SECURE_BOOT_CONTENT_CERT_SIZE 868
#define SECURE_BOOT_CERT_CHAIN_SIZE \
	(2 * SECURE_BOOT_KEY_CERT_SIZE + SECURE_BOOT_CONTENT_CERT_SIZE)

#define MACRO_FIRMWARE_PACK_MAGIC_VALUE MAGIC_STR_TO_U32("FWMP")
#define MACRO_FIRMWARE_PACK_VERSION CERT_VER_TO_U32(1, 0)
#define MACRO_FIRMWARE_PACK_HASH_SIZE 32

#define CRYPTO_FIRMWARE_PACK_MAGIC_VALUE MAGIC_STR_TO_U32("CFWP")
#define CRYPTO_FIRMWARE_PACK_VERSION CERT_VER_TO_U32(1, 0)
#define CRYPTO_FIRMWARE_PACK_ENC_DATA_SIZE 16
#define CRYPTO_FIRMWARE_PACK_ENC_KEY_L2_ENC_SIZE 64
#define CRYPTO_FIRMWARE_PACK_FW_VERSION_SIZE 32
#define CRYPTO_FIRMWARE_PACK_TAG_SIZE 16

#define CRYPTO_FIRMWARE_IMAGE_MAGIC_VALUE MAGIC_STR_TO_U32("IMGS")
#define CRYPTO_FIRMWARE_IMAGE_VERSION CERT_VER_TO_U32(1, 0)
#define CRYPTO_FW_PKG_IMG_HDR_IMG_NUM_MAX 8

#define CRYPTO_FIRMWARE_CHUNK_MAGIC_VALUE MAGIC_STR_TO_U32("CFWC")
#define CRYPTO_FIRMWARE_CHUNK_VERSION CERT_VER_TO_U32(1, 0)

struct fw_image_metadata_t {
	uint32_t offset;
	uint32_t length;
} __attribute__((packed));

struct fw_macro_pkg_hdr_t {
	uint32_t magic;
	uint32_t version;
	uint8_t img_num;
	uint8_t reserved[3];
	struct fw_image_metadata_t metadata[];
} __attribute__((packed));
/* This struct is immediately followed by a hash of size
 * MACRO_FIRMWARE_PACK_HASH_SIZE. */

struct fw_pkg_hdr_t {
	uint32_t magic;
	uint32_t version;
	uint8_t package_type;
	uint8_t enc_mode;
	uint8_t enc_algo;
	union {
		uint8_t enc_key_l2_cfg;
		struct {
			uint8_t use : 1;
			uint8_t lock : 1;
			uint8_t : 6;
		} enc_key_l2_cfg_b;
	};
	uint8_t enc_data[CRYPTO_FIRMWARE_PACK_ENC_DATA_SIZE];
	uint8_t enc_key_l2[CRYPTO_FIRMWARE_PACK_ENC_KEY_L2_ENC_SIZE];
	uint8_t fw_version[CRYPTO_FIRMWARE_PACK_FW_VERSION_SIZE];
	uint32_t payload_len;
	uint8_t tag[CRYPTO_FIRMWARE_PACK_TAG_SIZE];
} __attribute__((packed));

struct fw_pkg_img_hdr_t {
	uint32_t magic;
	uint32_t version;
	uint32_t cert_chain_offset;
	uint16_t cert_chain_length;
	uint8_t img_num;
	uint8_t reserved;
	struct fw_image_metadata_t metadata[CRYPTO_FW_PKG_IMG_HDR_IMG_NUM_MAX];
} __attribute__((packed));

struct fw_pkg_payload_chunk_hdr_t {
	uint32_t magic;
	uint32_t version;
	uint32_t length;
	uint8_t payload[];
} __attribute__((packed));
