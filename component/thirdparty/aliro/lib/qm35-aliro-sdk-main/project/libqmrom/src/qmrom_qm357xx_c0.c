/*
 * SPDX-FileCopyrightText: Copyright (c) 2022 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>

#include "qmrom.h"
#include "qmrom_endian.h"
#include "qmrom_hsspi.h"
#include "qmrom_log.h"
#include "qmrom_utils.h"

#include "qmrom_firmware_header.h"
#include "qmrom_hsspi_stc_header.h"
#include "qmrom_priv.h"

#define CHUNK_SIZE 2040
#define UPDATER_CHUNK_SIZE 3072
/* Secure download completion time was measured at 80 ms when using the boot ROM
 * and 50 ms when using the updater. Add some extra time for safety. */
#define SECURE_DOWNLOAD_COMPLETION_DELAY_MS 120

#define CMD_DOWNLOAD_SEC_ICV_CODE 0x0
#define CMD_DOWNLOAD_SEC_OEM_CODE 0x1
#define CMD_GET_CHIP_VER 0x2
#define CMD_GET_SOC_INFO_AND_ID 0x3
#define CMD_ERASE_DBG_CERT 0x4
#define CMD_USE_DIRECT_WRITE 0x5
#define CMD_USE_INDIRECT_WRITE 0x6
#define CMD_DOWNLOAD_DEBUG_CERT 0x7
#define CMD_NS_DOWNLOAD_TO_RRAM 0x8
#define CMD_NS_DOWNLOAD_TO_SRAM 0x9
#define CMD_NS_JUMP_TO_RRAM 0xa
#define CMD_NS_JUMP_TO_SRAM 0xb
#define CMD_NS_RUN_DECATEST 0xc
#define CMD_LOW_CS_CMD 0xd
#define CMD_SEC_JUMP_TO_RRAM 0xe
#define CMD_NS_RRAM_FILE_SIZE 0xf
#define CMD_NS_SRAM_FILE_SIZE 0x10
#define CMD_NS_IMAGE_DATA 0x11
#define CMD_SEC_IMAGE_DATA 0x12
#define CMD_CERT_DATA 0x13
#define CMD_DEBUG_CERT_SIZE 0x14

#define RESP_READY_FOR_CS_LOW_CMD 0x0
#define RESP_WRONG_CS_LOW_CMD 0x1
#define RESP_WAITING_FOR_NS_RRAM_FILE_SIZE 0x2
#define RESP_WAITING_FOR_NS_SRAM_FILE_SIZE 0x3
#define RESP_WAITING_FOR_NS_RRAM_FILE_DATA 0x4
#define RESP_WAITING_FOR_NS_SRAM_FILE_DATA 0x5
#define RESP_WAITING_FOR_SEC_FILE_DATA 0x6
#define RESP_ERR_NS_SRAM_OR_RRAM_SIZE_CMD 0x7
#define RESP_ERR_SEC_RRAM_SIZE_CMD 0x8
#define RESP_ERR_WAITING_FOR_NS_IMAGE_DATA_CMD 0x9
#define RESP_ERR_WAITING_FOR_SEC_IMAGE_DATA_CMD 0xa
#define RESP_ERR_IMAGE_SIZE_IS_ZERO 0xb
#define RESP_ERR_IMAGE_SIZE_TOO_BIG 0xc
#define RESP_ERR_IMAGE_IS_NOT_16BYTES_MUL 0xd
#define RESP_ERR_GOT_DATA_MORE_THAN_ALLOWED 0xe
#define RESP_ERR_RRAM_DATA_REMAINDER_NOT_ALLOWED 0xf
#define RESP_ERR_WAITING_FOR_CERT_DATA_CMD 0x10
#define RESP_WAITING_FOR_FIRST_KEY_CERT 0x11
#define RESP_WAITING_FOR_SECOND_KEY_CERT 0x12
#define RESP_WAITING_FOR_CONTENT_CERT 0x13
#define RESP_WAITING_FOR_DEBUG_CERT_DATA 0x14
#define RESP_ERR_FIRST_KEY_CERT_OR_FW_VER 0x15
#define RESP_ERR_SECOND_KEY_CERT 0x16
#define RESP_ERR_CONTENT_CERT_DOWNLOAD_ADDR 0x17
#define RESP_ERR_TOO_MANY_IMAGES_IN_CONTENT_CERT 0x18
#define RESP_ERR_ADDRESS_NOT_DIVIDED_BY_8 0x19
#define RESP_ERR_IMAGE_BOUNDARIES 0x1a
#define RESP_ERR_CERT_TYPE 0x1b
#define RESP_ERR_PRODUCT_ID 0x1c
#define RESP_ERR_RRAM_RANGE_OR_WRITE 0x1d
#define RESP_WAITING_FOR_DEBUG_CERT_SIZE 0x1e
#define RESP_ERR_DEBUG_CERT_SIZE 0x1f

struct qm357xx_c0_cmd {
	uint32_t cmd;
	uint8_t payload[];
} __attribute__((packed));

struct qm357xx_c0_resp {
	uint32_t resp;
	union {
		struct {
			uint32_t lcs_state;
			uint16_t chip_rev;
			uint16_t dev_id;
		} __attribute__((packed)) initial;
		struct {
			uint16_t chip_rev;
			uint16_t dev_id;
		} __attribute__((packed)) chip_ver;
		struct {
			uint8_t soc_id[QMROM_SOC_ID_LEN];
			uint32_t lcs_state;
			uint8_t uuid[QMROM_UUID_LEN];
		} __attribute__((packed)) soc_info;
	};
} __attribute__((packed));

static int qm357xx_c0_send_command(struct qmrom_handle *handle,
				   uint32_t command,
				   struct qm357xx_c0_resp *resp, int resp_size)
{
	struct qm357xx_c0_cmd cmd = {
		.cmd = command,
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
	if ((unsigned)ret < sizeof(resp->resp)) {
		LOG_ERR("Invalid response size\n");
		return -EIO;
	}
	switch (le32toh(resp->resp)) {
	case RESP_READY_FOR_CS_LOW_CMD:
	case RESP_WAITING_FOR_NS_RRAM_FILE_SIZE:
	case RESP_WAITING_FOR_NS_SRAM_FILE_SIZE:
	case RESP_WAITING_FOR_NS_RRAM_FILE_DATA:
	case RESP_WAITING_FOR_NS_SRAM_FILE_DATA:
	case RESP_WAITING_FOR_SEC_FILE_DATA:
	case RESP_WAITING_FOR_FIRST_KEY_CERT:
	case RESP_WAITING_FOR_SECOND_KEY_CERT:
	case RESP_WAITING_FOR_CONTENT_CERT:
	case RESP_WAITING_FOR_DEBUG_CERT_DATA:
	case RESP_WAITING_FOR_DEBUG_CERT_SIZE:
		break;
	default:
		/* Any other value is assumed to be an error. */
		LOG_ERR("Sending command failed with resp: 0x%02x\n",
			le32toh(resp->resp));
		return -EIO;
	}

	return ret;
}

static int qm357xx_c0_send_payload(struct qmrom_handle *handle,
				   uint32_t command, const void *payload,
				   int payload_size,
				   struct qm357xx_c0_resp *resp, int resp_size)
{
	struct qm357xx_c0_cmd *cmd;
	int ret;

	if (payload_size > CHUNK_SIZE)
		return -EMSGSIZE;

	cmd = qmrom_alloc(sizeof(cmd->cmd) + CHUNK_SIZE);
	if (!cmd)
		return -ENOMEM;

	cmd->cmd = command;
	memcpy(cmd->payload, payload, payload_size);

	ret = qmrom_hsspi_write(handle->hsspi_handle, cmd,
				sizeof(cmd->cmd) + payload_size);
	if (ret < 0)
		goto error;
	if ((unsigned)ret != sizeof(cmd->cmd) + payload_size) {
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
	if ((unsigned)ret < sizeof(resp->resp)) {
		LOG_ERR("Invalid response size\n");
		ret = -EIO;
		goto error;
	}
	switch (le32toh(resp->resp)) {
	case RESP_READY_FOR_CS_LOW_CMD:
	case RESP_WAITING_FOR_NS_RRAM_FILE_SIZE:
	case RESP_WAITING_FOR_NS_SRAM_FILE_SIZE:
	case RESP_WAITING_FOR_NS_RRAM_FILE_DATA:
	case RESP_WAITING_FOR_NS_SRAM_FILE_DATA:
	case RESP_WAITING_FOR_SEC_FILE_DATA:
	case RESP_WAITING_FOR_FIRST_KEY_CERT:
	case RESP_WAITING_FOR_SECOND_KEY_CERT:
	case RESP_WAITING_FOR_CONTENT_CERT:
	case RESP_WAITING_FOR_DEBUG_CERT_DATA:
	case RESP_WAITING_FOR_DEBUG_CERT_SIZE:
		break;
	default:
		/* Any other value is assumed to be an error. */
		LOG_ERR("Sending command failed with resp: 0x%02x\n",
			le32toh(resp->resp));
		ret = -EIO;
	}

error:
	qmrom_free(cmd);
	return ret;
}

struct qm357xx_c0_updater_chunk {
	uint32_t checksum;
	uint8_t payload[];
} __attribute__((packed));

static int qm357xx_c0_updater_send_payload(struct qmrom_handle *handle,
					   const char *payload,
					   int payload_size)
{
	struct qm357xx_c0_updater_chunk *chunk;
	struct stc_header hstc = {}, sstc;
	uint32_t csum = 0, *ptr = (uint32_t *)payload;
	int ret, i;

	if (payload_size > UPDATER_CHUNK_SIZE)
		return -EMSGSIZE;

	chunk = qmrom_alloc(sizeof(chunk->checksum) + UPDATER_CHUNK_SIZE);
	if (!chunk)
		return -ENOMEM;

	/* Calculate checksum. */
	while ((char *)ptr < payload + payload_size)
		csum += *ptr++;
	for (i = payload_size % sizeof(*ptr); i; i--)
		csum += payload[payload_size - i];

	chunk->checksum = csum;
	memcpy(chunk->payload, payload, payload_size);

	i = HSSPI_RETRY_COUNT;
	while (i--) {
		/* Send the chunk. */
		ret = qmrom_hsspi_write(handle->hsspi_handle, chunk,
					sizeof(chunk->checksum) + payload_size);
		if (ret < 0)
			goto loop_error;
		if ((unsigned)ret != sizeof(chunk->checksum) + payload_size) {
			ret = -EIO;
			goto loop_error;
		}

		/* Wait for the IRQ line, then read the flags in the STC header. */
		ret = qmrom_hsspi_wait_for_irq_line(handle->hsspi_handle);
		if (ret < 0)
			goto loop_error;
		ret = qmrom_hsspi_raw_transfer(handle->hsspi_handle, &hstc,
					       &sstc, sizeof(sstc));
		if (ret < 0)
			goto loop_error;
		if (!sstc.soc_flags.ready || sstc.soc_flags.error) {
			ret = -EPROTO;
			goto loop_error;
		}

		break;
	loop_error:
		if (i) {
			LOG_ERR("Failed to send firmware chunk, retrying\n");
			qmrom_msleep(HSSPI_RETRY_DELAY_MS);
		}
	}
	if (i < 0)
		LOG_ERR("Failed to send firmware chunk\n");

	qmrom_free(chunk);
	return ret;
}

struct qm357xx_c0_updater_status {
	uint32_t magic;
	uint32_t status;
	uint32_t suberror;
	uint32_t spi_errors;
	uint32_t cksum_errors;
	uint32_t rram_errors;
	uint32_t crypto_errors;
} __attribute__((packed));

#define UPDATER_STATUS_MAGIC 0xcafecafe

static int qm357xx_c0_updater_get_status(struct qmrom_handle *handle)
{
	char tx_buf[sizeof(struct stc_header) +
		    sizeof(struct qm357xx_c0_updater_status)] = {};
	char rx_buf[sizeof(struct stc_header) +
		    sizeof(struct qm357xx_c0_updater_status)];
	struct stc *hstc = (void *)tx_buf;
	struct stc *sstc = (void *)rx_buf;
	struct qm357xx_c0_updater_status *status = (void *)sstc->payload;
	int ret, i;

	for (i = 0; i < SECURE_DOWNLOAD_COMPLETION_DELAY_MS; i += 10) {
		qmrom_msleep(10);

		/* First, send a frame with 4 null bytes, waiting for ODW. */
		hstc->raw_header = 0;
		ret = qmrom_hsspi_raw_transfer(handle->hsspi_handle, tx_buf,
					       rx_buf, sizeof(*hstc));
		if (ret < 0)
			return ret;

		if (sstc->header.soc_flags.error ||
		    !sstc->header.soc_flags.out_waiting)
			continue;

		/* Next, send a PRD frame. */
		hstc->raw_header = 0;
		hstc->header.host_flags.pre_read = 1;
		ret = qmrom_hsspi_raw_transfer(handle->hsspi_handle, tx_buf,
					       rx_buf, sizeof(*hstc));
		if (ret < 0)
			return ret;

		if (sstc->header.soc_flags.error ||
		    !sstc->header.soc_flags.out_waiting)
			continue;

		/* Finally, send a RD frame to get the status. */
		hstc->raw_header = 0;
		hstc->header.host_flags.read = 1;
		hstc->header.len = sstc->header.len;
		ret = qmrom_hsspi_raw_transfer(
			handle->hsspi_handle, tx_buf, rx_buf,
			sizeof(*hstc) + hstc->header.len);
		if (ret < 0)
			return ret;

		if (sstc->header.soc_flags.error ||
		    !sstc->header.soc_flags.out_active)
			continue;

		if (sstc->header.len == sizeof(*status) &&
		    le32toh(status->magic) == UPDATER_STATUS_MAGIC)
			break;
	}
	if (i >= SECURE_DOWNLOAD_COMPLETION_DELAY_MS)
		return -ETIMEDOUT;

	if (status->status) {
		LOG_ERR("Firmware flashing failed with status: 0x%08x, suberror: 0x%08x\n",
			le32toh(status->status), le32toh(status->suberror));
		ret = -EPROTO;
	}
	if (status->spi_errors || status->cksum_errors || status->rram_errors ||
	    status->crypto_errors) {
		LOG_WARN(
			"Firmware flashing%s errors: SPI: %u, CKSUM: %u, RRAM: %u, CRYPTO: %u\n",
			!status->status ? " succeeded with" : "",
			le32toh(status->spi_errors),
			le32toh(status->cksum_errors),
			le32toh(status->rram_errors),
			le32toh(status->crypto_errors));
	}

	return ret;
}

static int qm357xx_c0_use_indirect_mode(struct qmrom_handle *handle)
{
	struct qm357xx_c0_resp resp;
	int ret;

	/* Indirect write mode is not supported on C2 chips, see PEG-2020. */
	if (handle->soc_info.chip_revision == 0xc2)
		return -EOPNOTSUPP;

	ret = qm357xx_c0_send_command(handle, CMD_USE_INDIRECT_WRITE, &resp,
				      sizeof(resp));
	if (ret < 0)
		LOG_ERR("Failed to switch to indirect write mode\n");

	return ret;
}

static struct qmrom_handle *
qm357xx_c0_init(struct qmrom_hsspi_handle *hsspi_handle, void *initial_msg,
		int initial_msg_size)
{
	struct qm357xx_c0_resp *initial_resp = initial_msg;
	struct qmrom_handle *handle;
	struct qm357xx_c0_resp resp;
	int ret, i;

	if (initial_msg_size !=
	    sizeof(initial_resp->resp) + sizeof(initial_resp->initial)) {
		LOG_DBG("Initial message (%d) does not match QM357xx C0, skipping\n",
			initial_msg_size);
		return NULL;
	}

	if (le32toh(initial_resp->resp) != RESP_READY_FOR_CS_LOW_CMD) {
		LOG_ERR("Invalid initial response\n");
		return NULL;
	}

	handle = qmrom_alloc(sizeof(*handle));
	if (!handle) {
		LOG_ERR("Memory allocation failed\n");
		return NULL;
	}
	handle->hsspi_handle = hsspi_handle;
	handle->ops = &qm357xx_c0_ops;
	handle->soc_info.device_id = be16toh(initial_resp->initial.dev_id);
	handle->soc_info.chip_revision =
		be16toh(initial_resp->initial.chip_rev) >> 8;

	ret = qm357xx_c0_send_command(handle, CMD_GET_SOC_INFO_AND_ID, &resp,
				      sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to get SOC info\n");
		qmrom_free(handle);
		return NULL;
	}
	if (ret != sizeof(resp.resp) + sizeof(resp.soc_info)) {
		LOG_ERR("Invalid GET_SOC_INFO_AND_ID response size\n");
		qmrom_free(handle);
		return NULL;
	}

	for (i = 0; i < QMROM_SOC_ID_LEN; i++)
		handle->soc_info.qm357xx_info.soc_id[i] =
			resp.soc_info.soc_id[QMROM_SOC_ID_LEN - i - 1];
	for (i = 0; i < QMROM_UUID_LEN; i++)
		handle->soc_info.qm357xx_info.uuid[i] =
			resp.soc_info.uuid[QMROM_UUID_LEN - i - 1];
	handle->soc_info.qm357xx_info.lcs_state =
		le32toh(resp.soc_info.lcs_state);

	return handle;
}

static int qm357xx_c0_deinit(struct qmrom_handle *handle)
{
	qmrom_free(handle);
	return 0;
}

static int qm357xx_c0_parse_firmware_macropackage(const struct firmware *fw,
						  struct firmware *imgs)
{
	struct fw_macro_pkg_hdr_t *hdr = (void *)fw->data;
	int i;

	if (le32toh(hdr->magic) != MACRO_FIRMWARE_PACK_MAGIC_VALUE ||
	    le32toh(hdr->version) != MACRO_FIRMWARE_PACK_VERSION ||
	    hdr->img_num != 2) {
		LOG_ERR("Invalid firmware macropackage header\n");
		return -EINVAL;
	}

	for (i = 0; i < hdr->img_num; i++) {
		struct fw_image_metadata_t *metadata = &hdr->metadata[i];

		if (le32toh(metadata->offset) + le32toh(metadata->length) >
		    fw->size) {
			LOG_ERR("Firmware macropackage image is too big\n");
			return -EMSGSIZE;
		}

		imgs[i].size = le32toh(metadata->length);
		imgs[i].data = fw->data + le32toh(metadata->offset);
	}

	return 0;
}

static int qm357xx_c0_parse_firmware_package(const struct firmware *fw,
					     struct firmware *certs,
					     struct firmware *imgs)
{
	struct firmware *kc1 = &certs[0];
	struct firmware *kc2 = &certs[1];
	struct firmware *cc = &certs[2];
	struct fw_pkg_hdr_t *hdr = (void *)fw->data;
	struct fw_pkg_img_hdr_t *img_hdr = (void *)(hdr + 1);
	int i;

	if (le32toh(hdr->magic) != CRYPTO_FIRMWARE_PACK_MAGIC_VALUE ||
	    le32toh(hdr->version) != CRYPTO_FIRMWARE_PACK_VERSION ||
	    sizeof(*hdr) + le32toh(hdr->payload_len) != fw->size) {
		LOG_ERR("Invalid firmware package header\n");
		return -EINVAL;
	}

	if (le32toh(img_hdr->magic) != CRYPTO_FIRMWARE_IMAGE_MAGIC_VALUE ||
	    le32toh(img_hdr->version) != CRYPTO_FIRMWARE_IMAGE_VERSION ||
	    le32toh(img_hdr->cert_chain_length) !=
		    SECURE_BOOT_CERT_CHAIN_SIZE ||
	    img_hdr->img_num != 1) {
		LOG_ERR("Invalid firmware package image header\n");
		return -EINVAL;
	}

	if (le32toh(img_hdr->cert_chain_offset) +
		    le32toh(img_hdr->cert_chain_length) >
	    fw->size) {
		LOG_ERR("Firmware package certificate chain is too big\n");
		return -EMSGSIZE;
	}
	kc1->data = (char *)img_hdr + le32toh(img_hdr->cert_chain_offset);
	kc1->size = SECURE_BOOT_KEY_CERT_SIZE;
	kc2->data = kc1->data + SECURE_BOOT_KEY_CERT_SIZE;
	kc2->size = SECURE_BOOT_KEY_CERT_SIZE;
	cc->data = kc2->data + SECURE_BOOT_KEY_CERT_SIZE;
	cc->size = SECURE_BOOT_CONTENT_CERT_SIZE;

	for (i = 0; i < img_hdr->img_num; i++) {
		struct fw_image_metadata_t *metadata = &img_hdr->metadata[i];

		if (le32toh(metadata->offset) + le32toh(metadata->length) >
		    fw->size) {
			LOG_ERR("Firmware package image is too big\n");
			return -EMSGSIZE;
		}

		imgs[i].size = le32toh(metadata->length);
		imgs[i].data = (char *)img_hdr + le32toh(metadata->offset);
	}

	return 0;
}

static int qm357xx_c0_updater_flash_firmware(struct qmrom_handle *handle,
					     const struct firmware *fw)
{
	int ret, sent = 0;

	if (sizeof(struct fw_pkg_hdr_t) + sizeof(struct fw_pkg_img_hdr_t) +
		    SECURE_BOOT_CERT_CHAIN_SIZE >
	    fw->size) {
		LOG_ERR("Firmware image is too small\n");
		return -EMSGSIZE;
	}

	/* Before sending the firmware, give the updater some time to boot and
	 * make sure it's ready. */
	qmrom_msleep(SECURE_DOWNLOAD_COMPLETION_DELAY_MS);
	ret = qmrom_hsspi_wait_for_irq_line(handle->hsspi_handle);
	if (ret < 0) {
		LOG_ERR("Failed to wait for IRQ line\n");
		return ret;
	}

	/* Send the firmware package header. */
	ret = qm357xx_c0_updater_send_payload(handle, fw->data,
					      sizeof(struct fw_pkg_hdr_t));
	if (ret < 0) {
		LOG_ERR("Failed to send firmware package header\n");
		return ret;
	}
	sent += sizeof(struct fw_pkg_hdr_t);

	/* Send the firmware package image header. */
	ret = qm357xx_c0_updater_send_payload(handle, fw->data + sent,
					      sizeof(struct fw_pkg_img_hdr_t));
	if (ret < 0) {
		LOG_ERR("Failed to send firmware package image header\n");
		return ret;
	}
	sent += sizeof(struct fw_pkg_img_hdr_t);

	/* Send the certificate chain. */
	ret = qm357xx_c0_updater_send_payload(handle, fw->data + sent,
					      SECURE_BOOT_CERT_CHAIN_SIZE);
	if (ret < 0) {
		LOG_ERR("Failed to send certificate chain\n");
		return ret;
	}
	sent += SECURE_BOOT_CERT_CHAIN_SIZE;

	/* Send the firmware image chunks. */
	while ((unsigned)sent < fw->size) {
		bool last_chunk = fw->size - sent <= UPDATER_CHUNK_SIZE;
		int chunk_size = last_chunk ? fw->size - sent :
					      UPDATER_CHUNK_SIZE;

		ret = qm357xx_c0_updater_send_payload(handle, fw->data + sent,
						      chunk_size);
		if (ret < 0) {
			LOG_ERR("Failed to send firmware image data\n");
			return ret;
		}

		sent += chunk_size;
	}

	return ret;
}

static int qm357xx_c0_parse_stitched_firmware(const struct firmware *fw,
					      struct firmware *certs,
					      struct firmware *imgs)
{
	struct firmware *kc1 = &certs[0];
	struct firmware *kc2 = &certs[1];
	struct firmware *cc = &certs[2];
	struct firmware *img = &imgs[0];
	const char *ptr = fw->data;

	/* First key certificate. */
	kc1->size = le32toh(*(uint32_t *)ptr);
	ptr += sizeof(uint32_t);
	if (ptr - fw->data + kc1->size > fw->size) {
		LOG_ERR("First key certificate is too big\n");
		return -EMSGSIZE;
	}

	kc1->data = ptr;
	ptr += kc1->size;
	if (le32toh(*(uint32_t *)kc1->data) !=
	    SECURE_BOOT_KEY_CERT_MAGIC_NUMBER) {
		LOG_ERR("Invalid magic number in first key certificate\n");
		return -EINVAL;
	}

	/* Second key certificate. */
	kc2->size = le32toh(*(uint32_t *)ptr);
	ptr += sizeof(uint32_t);
	if (ptr - fw->data + kc2->size > fw->size) {
		LOG_ERR("Second key certificate is too big\n");
		return -EMSGSIZE;
	}

	kc2->data = ptr;
	ptr += kc2->size;
	if (le32toh(*(uint32_t *)kc2->data) !=
	    SECURE_BOOT_KEY_CERT_MAGIC_NUMBER) {
		LOG_ERR("Invalid magic number in second key certificate\n");
		return -EINVAL;
	}

	/* Content certificate. */
	cc->size = le32toh(*(uint32_t *)ptr);
	ptr += sizeof(uint32_t);
	if (ptr - fw->data + cc->size > fw->size) {
		LOG_ERR("Content certificate is too big\n");
		return -EMSGSIZE;
	}

	cc->data = ptr;
	ptr += cc->size;
	if (le32toh(*(uint32_t *)cc->data) !=
	    SECURE_BOOT_CONTENT_CERT_MAGIC_NUMBER) {
		LOG_ERR("Invalid magic number in content certificate\n");
		return -EINVAL;
	}

	/* Firmware image. */
	img->size = le32toh(*(uint32_t *)ptr);
	ptr += sizeof(uint32_t);
	if (ptr - fw->data + img->size > fw->size) {
		LOG_ERR("Firmware image is too big\n");
		return -EMSGSIZE;
	}

	img->data = ptr;

	return 0;
}

static int qm357xx_c0_flash_stitched_firmware(struct qmrom_handle *handle,
					      const struct firmware *certs,
					      const struct firmware *imgs)
{
	const struct firmware *kc1 = &certs[0];
	const struct firmware *kc2 = &certs[1];
	const struct firmware *cc = &certs[2];
	const struct firmware *img = &imgs[0];
	struct qm357xx_c0_resp resp;
	int ret, hbk_id, sent = 0;

	/* Assume that usage of Hbk0 implies an ICV firmware. */
	hbk_id = kc1->data[SECURE_BOOT_CERT_HBK_LOCATION] |
		 SECURE_BOOT_CERT_HBK_MASK;
	ret = qm357xx_c0_send_command(handle,
				      hbk_id ? CMD_DOWNLOAD_SEC_OEM_CODE :
					       CMD_DOWNLOAD_SEC_ICV_CODE,
				      &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to start flashing firmware\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_FIRST_KEY_CERT) {
		LOG_ERR("Unexpected response to DOWNLOAD_SEC_%s_CODE: 0x%02x\n",
			hbk_id ? "OEM" : "ICV", le32toh(resp.resp));
		return -EIO;
	}

	/* Send the first key certificate. */
	ret = qm357xx_c0_send_payload(handle, CMD_CERT_DATA, kc1->data,
				      kc1->size, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send first key certificate\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_SECOND_KEY_CERT) {
		LOG_ERR("Unexpected response to first key CERT_DATA: 0x%02x\n",
			le32toh(resp.resp));
		return -EIO;
	}

	/* Send the second key certificate. */
	ret = qm357xx_c0_send_payload(handle, CMD_CERT_DATA, kc2->data,
				      kc2->size, &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send second key certificate\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_CONTENT_CERT) {
		LOG_ERR("Unexpected response to second key CERT_DATA: 0x%02x\n",
			le32toh(resp.resp));
		return -EIO;
	}

	/* Send the content certificate. */
	ret = qm357xx_c0_send_payload(handle, CMD_CERT_DATA, cc->data, cc->size,
				      &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send content certificate\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_SEC_FILE_DATA) {
		LOG_ERR("Unexpected response to content CERT_DATA: 0x%02x\n",
			le32toh(resp.resp));
		return -EIO;
	}

	/* Send the firmware image. */
	while ((unsigned)sent < img->size) {
		bool last_chunk = img->size - sent <= CHUNK_SIZE;
		int chunk_size = last_chunk ? img->size - sent : CHUNK_SIZE;

		ret = qm357xx_c0_send_payload(handle, CMD_SEC_IMAGE_DATA,
					      img->data + sent, chunk_size,
					      &resp,
					      last_chunk ? 0 : sizeof(resp));
		if (ret < 0) {
			LOG_ERR("Failed to send firmware image data\n");
			return ret;
		}
		if (!last_chunk &&
		    le32toh(resp.resp) != RESP_WAITING_FOR_SEC_FILE_DATA) {
			LOG_ERR("Unexpected response to SEC_IMAGE_DATA: 0x%02x\n",
				le32toh(resp.resp));
			return -EIO;
		}

		sent += chunk_size;
	}

	return ret;
}

static int qm357xx_c0_flash_firmware(struct qmrom_handle *handle,
				     const struct firmware *fw)
{
	struct firmware certs[3];
	struct firmware imgs[2];
	uint32_t magic = le32toh(*(uint32_t *)fw->data);
	int ret;

	qm357xx_c0_use_indirect_mode(handle);

	if (magic == MACRO_FIRMWARE_PACK_MAGIC_VALUE) {
		struct firmware updater, firmware;

		LOG_INFO("Detected firmware macropackage\n");

		ret = qm357xx_c0_parse_firmware_macropackage(fw, imgs);
		if (ret < 0)
			return ret;
		updater = imgs[0];
		firmware = imgs[1];

		ret = qm357xx_c0_parse_firmware_package(&updater, certs, imgs);
		if (ret < 0)
			return ret;

		ret = qm357xx_c0_flash_stitched_firmware(handle, certs, imgs);
		if (ret < 0)
			return ret;

		/* Disable IRQ before the updater has finished booting.
		 * It will be re-enabled by calling qmrom_hsspi_reset() at the
		 * end of the flashing process, which contains a call to
		 * qmrom_hsspi_enable_irq(). */
		qmrom_hsspi_disable_irq(handle->hsspi_handle);

		ret = qm357xx_c0_updater_flash_firmware(handle, &firmware);
		if (ret < 0)
			return ret;

		return qm357xx_c0_updater_get_status(handle);
	} else if (magic == SECURE_BOOT_KEY_CERT_SIZE) {
		LOG_INFO("Detected stitched firmware\n");

		ret = qm357xx_c0_parse_stitched_firmware(fw, certs, imgs);
		if (ret < 0)
			return ret;

		ret = qm357xx_c0_flash_stitched_firmware(handle, certs, imgs);
		if (ret < 0)
			return ret;

		qmrom_msleep(SECURE_DOWNLOAD_COMPLETION_DELAY_MS);
		return 0;
	}

	LOG_ERR("Unknown firmware format\n");
	return -EINVAL;
}

static int qm357xx_c0_flash_debug_cert(struct qmrom_handle *handle,
				       const struct firmware *fw)
{
	struct qm357xx_c0_resp resp;
	uint32_t debug_cert_size = htole32(fw->size);
	int ret, sent = 0;

	qm357xx_c0_use_indirect_mode(handle);

	ret = qm357xx_c0_send_command(handle, CMD_DOWNLOAD_DEBUG_CERT, &resp,
				      sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to start flashing debug certificate\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_DEBUG_CERT_SIZE) {
		LOG_ERR("Unexpected response to DOWNLOAD_DEBUG_CERT: 0x%02x\n",
			le32toh(resp.resp));
		return -EIO;
	}

	ret = qm357xx_c0_send_payload(handle, CMD_DEBUG_CERT_SIZE,
				      &debug_cert_size, sizeof(debug_cert_size),
				      &resp, sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to send debug certificate size\n");
		return ret;
	}
	if (le32toh(resp.resp) != RESP_WAITING_FOR_DEBUG_CERT_DATA) {
		LOG_ERR("Unexpected response to DEBUG_CERT_SIZE: 0x%02x\n",
			le32toh(resp.resp));
		return -EIO;
	}

	while ((unsigned)sent < fw->size) {
		bool last_chunk = fw->size - sent <= CHUNK_SIZE;
		int chunk_size = last_chunk ? fw->size - sent : CHUNK_SIZE;
		unsigned int expected_resp =
			last_chunk ? RESP_READY_FOR_CS_LOW_CMD :
				     RESP_WAITING_FOR_DEBUG_CERT_DATA;

		ret = qm357xx_c0_send_payload(handle, CMD_CERT_DATA,
					      fw->data + sent, chunk_size,
					      &resp, sizeof(resp));
		if (ret < 0) {
			LOG_ERR("Failed to send debug certificate data\n");
			return ret;
		}
		if (le32toh(resp.resp) != expected_resp) {
			LOG_ERR("Unexpected response to CERT_DATA: 0x%02x\n",
				le32toh(resp.resp));
			return -EIO;
		}

		sent += chunk_size;
	}

	return 0;
}

static int qm357xx_c0_erase_debug_cert(struct qmrom_handle *handle)
{
	struct qm357xx_c0_resp resp;
	int ret;

	ret = qm357xx_c0_send_command(handle, CMD_ERASE_DBG_CERT, &resp,
				      sizeof(resp));
	if (ret < 0) {
		LOG_ERR("Failed to erase debug certificate: %d\n", ret);
		return ret;
	}

	return 0;
}

const struct qmrom_ops qm357xx_c0_ops = {
	.init = qm357xx_c0_init,
	.deinit = qm357xx_c0_deinit,
	.flash_firmware = qm357xx_c0_flash_firmware,
	.flash_debug_cert = qm357xx_c0_flash_debug_cert,
	.erase_debug_cert = qm357xx_c0_erase_debug_cert,
};
