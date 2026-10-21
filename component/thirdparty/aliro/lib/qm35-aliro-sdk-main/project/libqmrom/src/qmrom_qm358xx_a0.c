/*
 * SPDX-FileCopyrightText: Copyright (c) 2023 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "qmrom.h"
#include "qmrom_endian.h"
#include "qmrom_hsspi.h"
#include "qmrom_log.h"
#include "qmrom_utils.h"

#include "qmrom_firmware_header.h"
#include "qmrom_priv.h"

#define CHUNK_SIZE 2036

#define CMD_NONE 0x0
#define CMD_GET_CHIP_VERSION 0x2
#define CMD_GET_SOC_INFO 0x3
#define CMD_LOAD_FW_PKG 0x4
#define CMD_LOAD_ASSET_PKG 0x5
#define CMD_LOAD_SECURE_DEBUG_PKG 0x6
#define CMD_ERASE_SECURE_DEBUG_PKG 0x7
#define CMD_LOAD_SRAM 0x8
#define CMD_RUN_TEST_MODVE 0x9
#define CMD_GENERATE_MASTER_SECRET_AND_UUID 0xa

#define SUB_CMD_NONE 0x0

#define SUB_CMD_LOAD_FW_PKG_HDR 0x0
#define SUB_CMD_LOAD_FW_PKG_PAYLOAD_CHUNK 0x1

#define SUB_CMD_LOAD_SRAM_FILE_SIZE 0x0
#define SUB_CMD_LOAD_SRAM_IMG_DATA 0x1

#define RESP_MASK 0xf000
#define RESP_OK 0xa000
#define RESP_ERROR 0xe000

#define ERROR_OK 0x000003e9
#define ERROR_EFLASH_INVALID_MAGIC 0xf6000003

#ifdef USE_MOCK
void *qmrom_alloc_mock(size_t size);
#undef qmrom_alloc
#define qmrom_alloc(s) qmrom_alloc_mock(s)
void qmrom_free_mock(void *ptr);
#undef qmrom_free
#define qmrom_free(p) qmrom_free_mock(p)
int qmrom_hsspi_poll_mock(struct qmrom_hsspi_handle *handle);
#define qmrom_hsspi_poll(h) qmrom_hsspi_poll_mock(h)
int qmrom_hsspi_read_mock(struct qmrom_hsspi_handle *handle, void *buf,
			  unsigned int size);
#define qmrom_hsspi_read(h, b, s) qmrom_hsspi_read_mock(h, b, s)
int qmrom_hsspi_write_mock(struct qmrom_hsspi_handle *handle, const void *buf,
			   unsigned int size);
#define qmrom_hsspi_write(h, b, s) qmrom_hsspi_write_mock(h, b, s)
#endif

struct qmrom_qm358xx_a0_handle {
	struct qmrom_handle base;
	char *chunk_buffer;
	unsigned int chunk_offset;
	bool header_sent;
};

struct qm358xx_a0_cmd {
	struct qm358xx_a0_cmd_hdr {
		uint8_t cmd;
		uint8_t sub_cmd;
		uint16_t resp;
	} __attribute__((packed)) hdr;
	uint8_t payload[];
} __attribute__((packed));

struct qm358xx_a0_resp {
	struct {
		struct qm358xx_a0_cmd_hdr cmd;
		uint32_t error;
	} __attribute__((packed)) hdr;
	union {
		struct {
			uint16_t chip_rev;
			uint16_t dev_id;
		} __attribute__((packed)) chip_version;
		struct {
			uint8_t uuid[QMROM_UUID_LEN];
			uint32_t customer_id;
			uint32_t product_id;
			uint32_t arb_ver_icv;
			uint32_t arb_ver_oem;
			uint8_t lcs_state;
			uint8_t working_model;
			uint8_t business_ctx;
			uint8_t secure_debug;
			uint8_t secure_boot_oem;
			uint8_t fw_encryption_oem;
			uint8_t lock_debug;
			uint8_t sec_ver_icv;
			uint8_t sec_ver_oem;
			uint8_t enc_l2_lock;
			uint8_t git_hash[QMROM_GIT_HASH_LEN];
			/* Padding to match the size of the struct sent by the
			 * boot ROM. */
			uint8_t padding[2];
		} __attribute__((packed)) soc_info;
	};
} __attribute__((packed));

static int qm358xx_a0_send_command(struct qmrom_handle *handle, uint8_t command,
				   uint8_t sub_command,
				   struct qm358xx_a0_resp *resp, int resp_size)
{
	struct qm358xx_a0_cmd cmd = {
		.hdr.cmd = command,
		.hdr.sub_cmd = sub_command,
	};
	int ret;

	ret = qmrom_hsspi_write(handle->hsspi_handle, &cmd, sizeof(cmd));
	if (ret < 0)
		return ret;
	if (ret != sizeof(cmd))
		return -EIO;

	/* If resp_size is 0, don't wait for a response. */
	if (!resp_size)
		return 0;

	ret = qmrom_hsspi_poll(handle->hsspi_handle);
	if (ret < 0)
		return ret;
	if (!ret)
		return -ETIMEDOUT;

	ret = qmrom_hsspi_read(handle->hsspi_handle, resp, resp_size);
	if (ret < 0)
		return ret;
	if ((unsigned)ret < sizeof(resp->hdr)) {
		LOG_ERR("Invalid response size\n");
		return -EIO;
	}
	if ((le16toh(resp->hdr.cmd.resp) & RESP_MASK) != RESP_OK ||
	    le32toh(resp->hdr.error) != ERROR_OK) {
		LOG_ERR("Sending command failed with resp: 0x%04x, error: 0x%08x\n",
			le16toh(resp->hdr.cmd.resp), le32toh(resp->hdr.error));
		return -EIO;
	}

	return ret;
}

static int qm358xx_a0_send_payload(struct qmrom_handle *handle, uint8_t command,
				   uint8_t sub_command, const void *payload,
				   int payload_size,
				   struct qm358xx_a0_resp *resp, int resp_size)
{
	struct qm358xx_a0_cmd *cmd;
	int padded_size;
	int ret;

	/*
	 * Payload size must be rounded up to the next multiple of 4, due to
	 * a limitation of the boot ROM.
	 */
	padded_size = (payload_size + 3) & ~3;

	if (padded_size > CHUNK_SIZE)
		return -EMSGSIZE;

	cmd = qmrom_alloc(sizeof(cmd->hdr) + CHUNK_SIZE);
	if (!cmd)
		return -ENOMEM;

	cmd->hdr.cmd = command;
	cmd->hdr.sub_cmd = sub_command;
	memcpy(cmd->payload, payload, payload_size);

	ret = qmrom_hsspi_write(handle->hsspi_handle, cmd,
				sizeof(cmd->hdr) + padded_size);
	if (ret < 0)
		goto error;
	if ((unsigned)ret != sizeof(cmd->hdr) + padded_size) {
		ret = -EIO;
		goto error;
	}

	/* If resp_size is 0, don't wait for a response. */
	if (!resp_size) {
		ret = 0;
		goto error;
	}

	ret = qmrom_hsspi_poll(handle->hsspi_handle);
	if (ret < 0)
		goto error;
	if (!ret) {
		ret = -ETIMEDOUT;
		goto error;
	}

	ret = qmrom_hsspi_read(handle->hsspi_handle, resp, resp_size);
	if (ret < 0)
		goto error;
	if ((unsigned)ret < sizeof(resp->hdr)) {
		LOG_ERR("Invalid response size\n");
		ret = -EIO;
		goto error;
	}
	if ((le16toh(resp->hdr.cmd.resp) & RESP_MASK) != RESP_OK ||
	    le32toh(resp->hdr.error) != ERROR_OK) {
		LOG_ERR("Sending command failed with resp: 0x%04x, error: 0x%08x\n",
			le16toh(resp->hdr.cmd.resp), le32toh(resp->hdr.error));
		ret = -EIO;
	}

error:
	qmrom_free(cmd);
	return ret;
}

static struct qmrom_handle *
qm358xx_a0_init(struct qmrom_hsspi_handle *hsspi_handle, void *initial_msg,
		int initial_msg_size)
{
	struct qm358xx_a0_resp *initial_resp = initial_msg;
	struct qmrom_qm358xx_a0_handle *qm358_hdl;
	struct qmrom_handle *handle;
	struct qm358xx_a0_resp resp;
	int ret;

	if (initial_msg_size != sizeof(initial_resp->hdr)) {
		LOG_DBG("Initial message (%d) does not match QM358xx A0, skipping\n",
			initial_msg_size);
		return NULL;
	}

	if ((le16toh(initial_resp->hdr.cmd.resp) & RESP_MASK) != RESP_OK ||
	    (le32toh(initial_resp->hdr.error) != ERROR_OK &&
	     le32toh(initial_resp->hdr.error) != ERROR_EFLASH_INVALID_MAGIC)) {
		LOG_ERR("Invalid initial response\n");
		return NULL;
	}

	qm358_hdl = qmrom_alloc(sizeof(struct qmrom_qm358xx_a0_handle));
	if (!qm358_hdl) {
		LOG_ERR("Memory allocation failed\n");
		return NULL;
	}
	handle = &qm358_hdl->base;
	handle->hsspi_handle = hsspi_handle;
	handle->ops = &qm358xx_a0_ops;

	/* Get chip version. */
	ret = qm358xx_a0_send_command(handle, CMD_GET_CHIP_VERSION,
				      SUB_CMD_NONE, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to get chip version\n");
		qmrom_free(handle);
		return NULL;
	}
	if (ret != sizeof(resp.hdr) + sizeof(resp.chip_version)) {
		LOG_ERR("Invalid GET_CHIP_VERSION response size\n");
		qmrom_free(handle);
		return NULL;
	}

	handle->soc_info.device_id = le16toh(resp.chip_version.dev_id);
	handle->soc_info.chip_revision = le16toh(resp.chip_version.chip_rev) >>
					 8;

	/* Get SOC info. */
	ret = qm358xx_a0_send_command(handle, CMD_GET_SOC_INFO, SUB_CMD_NONE,
				      &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to get SOC info\n");
		qmrom_free(handle);
		return NULL;
	}
	if ((unsigned)ret <
	    sizeof(resp.hdr) + sizeof(resp.soc_info) - QMROM_GIT_HASH_LEN) {
		LOG_ERR("Invalid GET_SOC_INFO response size\n");
		qmrom_free(handle);
		return NULL;
	}

	memcpy(handle->soc_info.qm358xx_info.uuid, resp.soc_info.uuid,
	       QMROM_UUID_LEN);
	handle->soc_info.qm358xx_info.customer_id =
		le32toh(resp.soc_info.customer_id);
	handle->soc_info.qm358xx_info.product_id =
		le32toh(resp.soc_info.product_id);
	handle->soc_info.qm358xx_info.arb_ver_icv =
		le32toh(resp.soc_info.arb_ver_icv);
	handle->soc_info.qm358xx_info.arb_ver_oem =
		le32toh(resp.soc_info.arb_ver_oem);
	handle->soc_info.qm358xx_info.lcs_state = resp.soc_info.lcs_state;
	handle->soc_info.qm358xx_info.working_model =
		resp.soc_info.working_model;
	handle->soc_info.qm358xx_info.business_ctx = resp.soc_info.business_ctx;
	handle->soc_info.qm358xx_info.secure_debug = resp.soc_info.secure_debug;
	handle->soc_info.qm358xx_info.secure_boot_oem =
		resp.soc_info.secure_boot_oem;
	handle->soc_info.qm358xx_info.fw_encryption_oem =
		resp.soc_info.fw_encryption_oem;
	handle->soc_info.qm358xx_info.lock_debug = resp.soc_info.lock_debug;
	handle->soc_info.qm358xx_info.sec_ver_icv = resp.soc_info.sec_ver_icv;
	handle->soc_info.qm358xx_info.sec_ver_oem = resp.soc_info.sec_ver_oem;
	handle->soc_info.qm358xx_info.enc_l2_lock = resp.soc_info.enc_l2_lock;

	/* Git hash not available in QM358xx A0 boot ROM. */
	if (handle->soc_info.device_id != DEVICE_VER_QM358XX_A0 ||
	    handle->soc_info.chip_revision != 0xa0) {
		if ((unsigned)ret < sizeof(resp.hdr) + sizeof(resp.soc_info)) {
			LOG_ERR("Invalid GET_SOC_INFO response size\n");
			qmrom_free(handle);
			return NULL;
		}
		memcpy(handle->soc_info.qm358xx_info.git_hash,
		       resp.soc_info.git_hash, QMROM_GIT_HASH_LEN);
	}

	return handle;
}

static int qm358xx_a0_deinit(struct qmrom_handle *handle)
{
	struct qmrom_qm358xx_a0_handle *qm358_hdl =
		container_of(handle, struct qmrom_qm358xx_a0_handle, base);

	qmrom_free(qm358_hdl);
	return 0;
}

static int qm358xx_a0_flash_firmware(struct qmrom_handle *handle,
				     const struct firmware *fw)
{
	struct fw_pkg_hdr_t *hdr = (void *)fw->data;
	struct qm358xx_a0_resp resp;
	int ret, sent = 0;

	/* Due to bug UWB-23454, we can't check for equality between the
	 * payload_len field and the firmware size. */
	if (le32toh(hdr->magic) != CRYPTO_FIRMWARE_PACK_MAGIC_VALUE ||
	    le32toh(hdr->version) != CRYPTO_FIRMWARE_PACK_VERSION ||
	    sizeof(struct fw_pkg_hdr_t) + le32toh(hdr->payload_len) >
		    fw->size) {
		LOG_ERR("Invalid firmware package\n");
		return -EINVAL;
	}

	/* First, send the firmware header. */
	ret = qm358xx_a0_send_payload(handle, CMD_LOAD_FW_PKG,
				      SUB_CMD_LOAD_FW_PKG_HDR, fw->data,
				      sizeof(struct fw_pkg_hdr_t), &resp,
				      sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send firmware header: %d\n", ret);
		return ret;
	}
	sent += sizeof(struct fw_pkg_hdr_t);

	/* Then, send the firmware payload chunks. */
	while ((unsigned)sent < fw->size) {
		struct fw_pkg_payload_chunk_hdr_t *chunk =
			(void *)(fw->data + sent);
		int chunk_size = sizeof(struct fw_pkg_payload_chunk_hdr_t) +
				 le32toh(chunk->length);

		if (le32toh(chunk->magic) !=
			    CRYPTO_FIRMWARE_CHUNK_MAGIC_VALUE ||
		    le32toh(chunk->version) != CRYPTO_FIRMWARE_CHUNK_VERSION) {
			LOG_ERR("Invalid firmware chunk at offset %d\n", sent);
			return -EINVAL;
		}

		ret = qm358xx_a0_send_payload(handle, CMD_LOAD_FW_PKG,
					      SUB_CMD_LOAD_FW_PKG_PAYLOAD_CHUNK,
					      chunk, chunk_size, &resp,
					      sizeof(resp));
		if (ret < 0) {
			LOG_ERR("Failed to send firmware chunk: %d\n", ret);
			return ret;
		}
		sent += chunk_size;
	}

	return 0;
}

static int qm358xx_a0_flash_debug_cert(struct qmrom_handle *handle,
				       const struct firmware *fw)
{
	struct qm358xx_a0_resp resp;
	int ret;

	ret = qm358xx_a0_send_payload(handle, CMD_LOAD_SECURE_DEBUG_PKG,
				      SUB_CMD_NONE, fw->data, fw->size, &resp,
				      sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to flash debug certificate: %d\n", ret);
		return ret;
	}

	return 0;
}

static int qm358xx_a0_erase_debug_cert(struct qmrom_handle *handle)
{
	struct qm358xx_a0_resp resp;
	int ret;

	ret = qm358xx_a0_send_command(handle, CMD_ERASE_SECURE_DEBUG_PKG,
				      SUB_CMD_NONE, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to erase debug certificate: %d\n", ret);
		return ret;
	}

	return 0;
}

static int qm358xx_a0_enter_chunk_mode(struct qmrom_handle *handle)
{
	struct qmrom_qm358xx_a0_handle *qm358_hdl =
		container_of(handle, struct qmrom_qm358xx_a0_handle, base);

	qm358_hdl->chunk_buffer = qmrom_alloc(CHUNK_SIZE);
	if (!qm358_hdl->chunk_buffer)
		return -ENOMEM;
	qm358_hdl->chunk_offset = 0;
	qm358_hdl->header_sent = false;

	return 0;
}

static int qm358xx_a0_exit_chunk_mode(struct qmrom_handle *handle)
{
	struct qmrom_qm358xx_a0_handle *qm358_hdl =
		container_of(handle, struct qmrom_qm358xx_a0_handle, base);

	qmrom_free(qm358_hdl->chunk_buffer);

	return 0;
}

static unsigned int
qm358xx_a0_copy_to_chunk_buffer(struct qmrom_qm358xx_a0_handle *qm358_hdl,
				const char *data, unsigned int size,
				unsigned int offset, unsigned int required)
{
	unsigned int missing = required - qm358_hdl->chunk_offset;
	unsigned int to_copy = min(size - offset, missing);

	memcpy(qm358_hdl->chunk_buffer + qm358_hdl->chunk_offset, data + offset,
	       to_copy);
	qm358_hdl->chunk_offset += to_copy;

	return to_copy;
}

static int qm358xx_a0_write_chunk(struct qmrom_handle *handle, const char *data,
				  unsigned int size)
{
	struct qmrom_qm358xx_a0_handle *qm358_hdl =
		container_of(handle, struct qmrom_qm358xx_a0_handle, base);
	struct fw_pkg_hdr_t *hdr = (void *)qm358_hdl->chunk_buffer;
	struct fw_pkg_payload_chunk_hdr_t *chunk =
		(void *)qm358_hdl->chunk_buffer;
	unsigned int hdr_size = sizeof(struct fw_pkg_hdr_t);
	unsigned int chunk_hdr_size = sizeof(struct fw_pkg_payload_chunk_hdr_t);
	unsigned int offset = 0, chunk_size;

	/* First, handle the package header. */
	if (!qm358_hdl->header_sent) {
		while (offset < size) {
			offset += qm358xx_a0_copy_to_chunk_buffer(
				qm358_hdl, data, size, offset, hdr_size);

			if (qm358_hdl->chunk_offset == hdr_size) {
				/* Once the header is complete, validate and send it. */
				struct qm358xx_a0_resp resp;
				int ret;

				if (le32toh(hdr->magic) !=
					    CRYPTO_FIRMWARE_PACK_MAGIC_VALUE ||
				    le32toh(hdr->version) !=
					    CRYPTO_FIRMWARE_PACK_VERSION) {
					LOG_ERR("Invalid firmware package\n");
					return -EINVAL;
				}

				ret = qm358xx_a0_send_payload(
					handle, CMD_LOAD_FW_PKG,
					SUB_CMD_LOAD_FW_PKG_HDR,
					qm358_hdl->chunk_buffer,
					qm358_hdl->chunk_offset, &resp,
					sizeof(resp));
				if (ret < 0) {
					LOG_ERR("Failed to send firmware header: %d\n",
						ret);
					return ret;
				}
				qm358_hdl->chunk_offset = 0;
				qm358_hdl->header_sent = true;
				break;
			}
		}
	}

	/* Next, handle the payload chunks. */
	while (offset < size) {
		/* Make sure the chunk header is complete. */
		if (qm358_hdl->chunk_offset < chunk_hdr_size) {
			offset += qm358xx_a0_copy_to_chunk_buffer(
				qm358_hdl, data, size, offset, chunk_hdr_size);

			if (qm358_hdl->chunk_offset == chunk_hdr_size) {
				/* Once the chunk header is complete, validate it. */
				if (le32toh(chunk->magic) !=
					    CRYPTO_FIRMWARE_CHUNK_MAGIC_VALUE ||
				    le32toh(chunk->version) !=
					    CRYPTO_FIRMWARE_CHUNK_VERSION) {
					LOG_ERR("Invalid firmware chunk\n");
					return -EINVAL;
				}
			}
		}

		/* Still waiting for the chunk header to be complete. */
		if (offset == size)
			break;

		/* Get the chunk payload. */
		chunk_size = chunk_hdr_size + le32toh(chunk->length);
		offset += qm358xx_a0_copy_to_chunk_buffer(qm358_hdl, data, size,
							  offset, chunk_size);

		if (qm358_hdl->chunk_offset == chunk_size) {
			/* Once the chunk payload is complete, send it. */
			struct qm358xx_a0_resp resp;
			int ret;

			ret = qm358xx_a0_send_payload(
				handle, CMD_LOAD_FW_PKG,
				SUB_CMD_LOAD_FW_PKG_PAYLOAD_CHUNK,
				qm358_hdl->chunk_buffer,
				qm358_hdl->chunk_offset, &resp, sizeof(resp));
			if (ret < 0) {
				LOG_ERR("Failed to send firmware chunk: %d\n",
					ret);
				return ret;
			}
			qm358_hdl->chunk_offset = 0;
		}
	}

	return 0;
}

static int qm358xx_a0_generate_secrets(struct qmrom_handle *handle)
{
	struct qm358xx_a0_resp resp;
	int ret;

	ret = qm358xx_a0_send_command(handle,
				      CMD_GENERATE_MASTER_SECRET_AND_UUID,
				      SUB_CMD_NONE, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to generate secrets: %d\n", ret);
		return ret;
	}

	return 0;
}

static int qm358xx_a0_load_asset_package(struct qmrom_handle *handle,
					 const struct firmware *fw)
{
	struct qm358xx_a0_resp resp;
	int ret;

	ret = qm358xx_a0_send_payload(handle, CMD_LOAD_ASSET_PKG, SUB_CMD_NONE,
				      fw->data, fw->size, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to load asset package: %d\n", ret);
		return ret;
	}

	return 0;
}

static int qm358xx_a0_load_sram_firmware(struct qmrom_handle *handle,
					 const struct firmware *fw)
{
	struct qm358xx_a0_resp resp;
	uint32_t file_size = htole32(fw->size);
	int ret, sent = 0;

	ret = qm358xx_a0_send_payload(handle, CMD_LOAD_SRAM,
				      SUB_CMD_LOAD_SRAM_FILE_SIZE, &file_size,
				      sizeof(file_size), &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send SRAM firmware size: %d\n", ret);
		return ret;
	}

	while ((unsigned)sent < fw->size) {
		bool last_chunk = fw->size - sent <= CHUNK_SIZE;
		int chunk_size = last_chunk ? fw->size - sent : CHUNK_SIZE;

		ret = qm358xx_a0_send_payload(handle, CMD_LOAD_SRAM,
					      SUB_CMD_LOAD_SRAM_IMG_DATA,
					      fw->data + sent, chunk_size,
					      &resp,
					      last_chunk ? 0 : sizeof(resp));
		if (ret < 0) {
			LOG_ERR("Failed to send SRAM firmware chunk: %d\n",
				ret);
			return ret;
		}

		sent += chunk_size;
	}

	return 0;
}

static int qm358xx_a0_run_test_mode(struct qmrom_handle *handle)
{
	struct qm358xx_a0_resp resp;
	int ret;

	ret = qm358xx_a0_send_command(handle, CMD_RUN_TEST_MODVE, SUB_CMD_NONE,
				      &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to run test mode: %d\n", ret);
		return ret;
	}

	return 0;
}

const struct qmrom_ops qm358xx_a0_ops = {
	.init = qm358xx_a0_init,
	.deinit = qm358xx_a0_deinit,
	.flash_firmware = qm358xx_a0_flash_firmware,
	.flash_debug_cert = qm358xx_a0_flash_debug_cert,
	.erase_debug_cert = qm358xx_a0_erase_debug_cert,
	.enter_chunk_mode = qm358xx_a0_enter_chunk_mode,
	.exit_chunk_mode = qm358xx_a0_exit_chunk_mode,
	.write_chunk = qm358xx_a0_write_chunk,
	.generate_secrets = qm358xx_a0_generate_secrets,
	.load_asset_package = qm358xx_a0_load_asset_package,
	.load_sram_firmware = qm358xx_a0_load_sram_firmware,
	.run_test_mode = qm358xx_a0_run_test_mode,
};
