/*
 * Implementation for session diagnostic handling functions
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "cherry_session_diagnostic_client.h"

#include "cherry/cherry_common.h"
#include "qlog.h"

/* Maximum limits for firmware data to prevent DoS. */
#define MAX_TAP_SIZE_PER_CIR (256 * 8) /* 256 taps of 8 bytes. */
#define MAX_CIR_PER_NTF (4)

#define CIR_FIXED_HEAD_LENGTH 5

/**
 * process_aoas_data - Process AOA measurement data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 * @field_size: Size of AOA field data in bytes.
 *
 * Return: QERR_SUCCESS on success, error code otherwise.
 */
static enum qerr process_aoas_data(struct uci_message_parser *parser,
				   struct cherry_common_diag_frame *current,
				   uint16_t field_size)
{
	current->n_aoa = field_size / TLV_LENGTH_AOA;
	current->aoas = qcalloc(current->n_aoa,
				sizeof(struct cherry_common_aoa_measurement));

	if (!current->aoas) {
		QLOGE("Failed to allocate AOA measurements");
		return QERR_ENOMEM;
	}

	for (unsigned int naoa = 0; naoa < current->n_aoa; naoa++) {
		struct cherry_common_aoa_measurement *cur_aoa =
			&current->aoas[naoa];
		cur_aoa->tdoa = uci_message_get_16bit(parser);
		cur_aoa->pdoa = uci_message_get_16bit(parser);
		cur_aoa->aoa = uci_message_get_16bit(parser);
		cur_aoa->fom = uci_message_get_8bit(parser);
		cur_aoa->type = uci_message_get_8bit(parser);
	}

	return QERR_SUCCESS;
}

/**
 * process_cfo_data - Process CFO data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 *
 * Return: QERR_SUCCESS (always succeeds).
 */
static enum qerr process_cfo_data(struct uci_message_parser *parser,
				  struct cherry_common_diag_frame *current)
{
	current->cfo_q26 = uci_message_get_32bit(parser);
	current->cfo_present = true;
	return QERR_SUCCESS;
}

/**
 * process_emitter_addr_data - Process emitter short address data.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 *
 * Return: QERR_SUCCESS (always succeeds).
 */
static enum qerr
process_emitter_addr_data(struct uci_message_parser *parser,
			  struct cherry_common_diag_frame *current)
{
	current->emitter_short_addr = uci_message_get_16bit(parser);
	current->emitter_short_addr_present = true;
	return QERR_SUCCESS;
}

/**
 * parse_segment_metrics_header - Parse segment metrics header and count metrics
 * @parser: UCI message parser
 * @field_size: Size of segment metrics field data in bytes
 * @out_metric_count: Pointer to store the number of metrics found
 *
 * This function counts the metrics by parsing headers and validating sizes
 * without allocating memory.
 *
 * Return: QERR_SUCCESS on success, error code otherwise
 */
static enum qerr parse_segment_metrics_header(struct uci_message_parser *parser,
					      uint16_t field_size,
					      uint8_t *out_metric_count)
{
	uint16_t current_offset = 0;
	uint8_t metric_count = 0;
	uint8_t header[2]; /* Receiver segment and control bytes. */

	/* Count segment metrics without allocating memory */
	while (current_offset < field_size) {
		uint16_t metric_size = 0;
		/* Need at least 2 bytes for the header */
		if (current_offset + 2 > field_size) {
			break;
		}

		/* Read the header to get the control byte */
		uci_message_get(parser, header, 2);
		current_offset += 2;

		/* Calculate the metric size based on control bits. */
		if (header[1] & 0x01)
			metric_size += 4; /* Timestamp metrics. */
		if (header[1] & 0x02)
			metric_size += 8; /* RSSI metrics. */
		if (header[1] & 0x04)
			metric_size += 8; /* RX path metrics. */
		if (header[1] & 0x08)
			metric_size += 10; /* RX debugging metrics. */

		/* Validate if we have enough bytes for this metric */
		if (current_offset + metric_size > field_size) {
			QLOGE("Invalid segment metric: control=%#x needs %u more bytes, only %u left",
			      header[1], metric_size,
			      field_size - current_offset);
			/* Skip any remaining data and exit loop */
			uci_message_skip(parser, field_size - current_offset);
			current_offset = field_size;
			break;
		}

		/* Skip this metric's data */
		uci_message_skip(parser, metric_size);
		current_offset += metric_size;

		/* Valid metric found */
		metric_count++;
	}

	*out_metric_count = metric_count;
	return QERR_SUCCESS;
}

/**
 * parse_segment_metrics_data - Parse segment metrics data into structures
 * @parser: UCI message parser
 * @metrics: Array of segment metrics to populate
 * @metric_count: Number of metrics to parse
 *
 * This function parses the actual metric data into the pre-allocated structures.
 *
 * Return: QERR_SUCCESS on success, error code otherwise
 */
static enum qerr
parse_segment_metrics_data(struct uci_message_parser *parser,
			   struct cherry_common_segment_metrics *metrics,
			   uint8_t metric_count)
{
	unsigned int i;

	/* Process each metric. */
	for (i = 0; i < metric_count; i++) {
		struct cherry_common_segment_metrics *cur_metrics = &metrics[i];

		/* Always read the header (receiver_segment and control). */
		cur_metrics->receiver_segment = uci_message_get_8bit(parser);
		cur_metrics->control = uci_message_get_8bit(parser);

		/* Parse fields based on control bits. */
		if (cur_metrics->control & 0x01) {
			/* Timestamp metrics group (4 bytes). */
			cur_metrics->timestamp = uci_message_get_32bit(parser);
		}

		if (cur_metrics->control & 0x02) {
			/* RSSI metrics group (8 bytes). */
			cur_metrics->noise_value =
				uci_message_get_16bit(parser);
			cur_metrics->rsl_q8 = uci_message_get_16bit(parser);
			cur_metrics->fp_rsl_q8 = uci_message_get_16bit(parser);
			cur_metrics->pp_rsl_q8 = uci_message_get_16bit(parser);
		}

		if (cur_metrics->control & 0x04) {
			/* RX path metrics group (8 bytes). */
			cur_metrics->fp_index = uci_message_get_16bit(parser);
			cur_metrics->fp_ns_q6 = uci_message_get_16bit(parser);
			cur_metrics->pp_index = uci_message_get_16bit(parser);
			cur_metrics->pp_ns_q6 = uci_message_get_16bit(parser);
		}

		if (cur_metrics->control & 0x08) {
			/* RX debugging metrics group (10 bytes). */
			cur_metrics->early_fp_index =
				uci_message_get_16bit(parser);
			cur_metrics->early_fp_ns_q6 =
				uci_message_get_16bit(parser);
			cur_metrics->dgc_decision =
				uci_message_get_8bit(parser);
			cur_metrics->fp_noise_threshold =
				uci_message_get_32bit(parser);
			cur_metrics->fp_confidence =
				uci_message_get_8bit(parser);
		}
	}

	return QERR_SUCCESS;
}

/**
 * process_segment_metrics_data - Process segment metrics data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 * @field_size: Size of segment metrics field data in bytes.
 *
 * Return: QERR_SUCCESS on success, error code otherwise.
 */
static enum qerr
process_segment_metrics_data(struct uci_message_parser *parser,
			     struct cherry_common_diag_frame *current,
			     uint16_t field_size)
{
	uint8_t metric_count = 0;
	uint16_t current_offset = 0;
	enum qerr ret;

	/* Save the original parser state for when we process data. */
	const struct uci_blk *saved_block = parser->current_block;
	uint16_t saved_offset = parser->offset;

	/* First pass: Parse headers and count metrics. */
	ret = parse_segment_metrics_header(parser, field_size, &metric_count);
	if (ret != QERR_SUCCESS) {
		return ret;
	}

	/* Restore the parser to the beginning of the segment metrics section. */
	parser->current_block = saved_block;
	parser->offset = saved_offset;

	/* Allocate storage for metrics if any were found */
	if (metric_count > 0) {
		/* Allocate array for all segment metrics at once. */
		current->n_seg_metrics = metric_count;
		current->seg_metrics =
			qcalloc(metric_count,
				sizeof(struct cherry_common_segment_metrics));

		if (!current->seg_metrics) {
			QLOGE("Failed to allocate segment metrics array");
			uci_message_skip(parser, field_size);
			return QERR_ENOMEM;
		}

		/* Second pass: Parse the actual data. */
		ret = parse_segment_metrics_data(parser, current->seg_metrics,
						 metric_count);
		if (ret != QERR_SUCCESS) {
			qfree(current->seg_metrics);
			current->seg_metrics = NULL;
			current->n_seg_metrics = 0;
			return ret;
		}
	} else {
		/* No valid metrics found. */
		current->n_seg_metrics = 0;
		current->seg_metrics = NULL;

		/* Skip any remaining data. */
		if (current_offset < field_size) {
			uci_message_skip(parser, field_size - current_offset);
		}
	}

	return QERR_SUCCESS;
}

/**
 * parse_cir_header - Parse CIR headers and count valid CIRs.
 * @parser: UCI message parser.
 * @field_size: Size of CIR field data in bytes.
 * @out_cir_count: Pointer to store the count of valid CIRs.
 *
 * Return: QERR_SUCCESS on success, error code otherwise.
 */
static enum qerr parse_cir_header(struct uci_message_parser *parser,
				  uint16_t field_size, uint8_t *out_cir_count)
{
	uint8_t cir_count = 0;
	uint16_t data_pos = 0;
	uint16_t remaining_size = field_size;
	uint8_t n_taps, tap_size;
	uint16_t tap_data_size;
	uint8_t header[CIR_FIXED_HEAD_LENGTH];

	/* Count CIRs and validate structure. */
	while (data_pos < field_size) {
		/* Check if we have enough data for a CIR header. */
		if (remaining_size < CIR_FIXED_HEAD_LENGTH) {
			QLOGE("Invalid CIR data format during count phase");
			uci_message_skip(parser, remaining_size);
			break;
		}

		/* Read CIR header (4 bytes) without advancing the parser. */
		uci_message_get(parser, header, CIR_FIXED_HEAD_LENGTH);
		n_taps = header[3];
		tap_size = header[4];

		/* Check if we have enough data for the taps. */
		tap_data_size = n_taps * tap_size;
		if (remaining_size < CIR_FIXED_HEAD_LENGTH + tap_data_size) {
			QLOGE("Invalid CIR tap data size");
			uci_message_skip(parser, remaining_size);
			break;
		}

		/* Skip the tap data. */
		uci_message_skip(parser, tap_data_size);

		/* Update position and counter. */
		data_pos += CIR_FIXED_HEAD_LENGTH + tap_data_size;
		remaining_size -= (CIR_FIXED_HEAD_LENGTH + tap_data_size);
		cir_count++;
	}

	*out_cir_count = cir_count;
	return QERR_SUCCESS;
}

/**
 * parse_cir_data - Parse CIR data into allocated structures.
 * @parser: UCI message parser.
 * @cirs: Array of CIR structures to populate.
 * @cir_count: Number of CIR structures to parse.
 *
 * Return: QERR_SUCCESS on success, error code otherwise.
 */
static enum qerr parse_cir_data(struct uci_message_parser *parser,
				struct cherry_common_cir *cirs,
				uint8_t cir_count)
{
	unsigned int i;

	/* Parse each CIR data. */
	uint32_t total_tap_data_size = 0;

	if (cir_count > MAX_CIR_PER_NTF) {
		QLOGE("cir count is too large: %u (max %d)", cir_count,
		      MAX_CIR_PER_NTF);
		return QERR_EINVAL;
	}

	for (i = 0; i < cir_count; i++) {
		uint16_t tap_data_size;

		/* Read CIR header. */
		cirs[i].receiver_segment = uci_message_get_8bit(parser);
		cirs[i].fpath_tap_offset = uci_message_get_16bit(parser);
		cirs[i].n_taps = uci_message_get_8bit(parser);
		cirs[i].tap_size = uci_message_get_8bit(parser);

		/* Allocate and read tap data. */
		tap_data_size = cirs[i].n_taps * cirs[i].tap_size;

		/* Validate tap_data_size to prevent memory exhaustion. */
		if (tap_data_size > MAX_TAP_SIZE_PER_CIR) {
			unsigned int j;
			QLOGE("tap_data_size too large: %u (max %d)",
			      tap_data_size, MAX_TAP_SIZE_PER_CIR);
			/* Free previously allocated taps */
			for (j = 0; j < i; j++) {
				if (cirs[j].taps) {
					qfree(cirs[j].taps);
					cirs[j].taps = NULL;
				}
			}
			return QERR_EINVAL;
		}

		total_tap_data_size += tap_data_size;
		if (total_tap_data_size >
		    MAX_CIR_PER_NTF * MAX_TAP_SIZE_PER_CIR) {
			unsigned int j;
			QLOGE("total tap data size too large: %u (max %d)",
			      total_tap_data_size,
			      MAX_CIR_PER_NTF * MAX_CIR_PER_NTF);
			/* Free previously allocated taps. */
			for (j = 0; j < i; j++) {
				if (cirs[j].taps) {
					qfree(cirs[j].taps);
					cirs[j].taps = NULL;
				}
			}
			return QERR_EINVAL;
		}
		cirs[i].taps = qcalloc(tap_data_size, sizeof(uint8_t));
		if (!cirs[i].taps) {
			unsigned int j;
			QLOGE("Failed to allocate CIR tap data");

			/* Free previously allocated taps. */
			for (j = 0; j < i; j++) {
				if (cirs[j].taps) {
					qfree(cirs[j].taps);
					cirs[j].taps = NULL;
				}
			}
			return QERR_ENOMEM;
		}

		/* Read tap data directly from parser. */
		uci_message_get(parser, cirs[i].taps, tap_data_size);
	}

	return QERR_SUCCESS;
}

/**
 * process_cir_data - Process CIR data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 * @field_size: Size of CIR field data in bytes.
 *
 * Return: QERR_SUCCESS on success, error code otherwise.
 */
static enum qerr process_cir_data(struct uci_message_parser *parser,
				  struct cherry_common_diag_frame *current,
				  uint16_t field_size)
{
	uint8_t cir_count = 0;
	uint16_t remaining_size = field_size;
	enum qerr ret;

	/* Save parser state to restore it after analysis. */
	const struct uci_blk *saved_block = parser->current_block;
	uint16_t saved_offset = parser->offset;

	/* First pass: Just count CIRs and validate structure. */
	ret = parse_cir_header(parser, field_size, &cir_count);
	if (ret != QERR_SUCCESS) {
		return ret;
	}

	/* Restore parser position for second pass. */
	parser->current_block = saved_block;
	parser->offset = saved_offset;

	/* If we found valid CIRs, allocate the array to hold them. */
	if (cir_count > 0) {
		current->n_cir = cir_count;
		current->cirs =
			qcalloc(cir_count, sizeof(struct cherry_common_cir));
		if (!current->cirs) {
			QLOGE("Failed to allocate CIR array");
			uci_message_skip(parser, field_size);
			return QERR_ENOMEM;
		}

		/* Second pass: Parse the actual CIR data. */
		ret = parse_cir_data(parser, current->cirs, cir_count);
		if (ret != QERR_SUCCESS) {
			/* Free the allocated array. */
			qfree(current->cirs);
			current->cirs = NULL;
			current->n_cir = 0;
			return ret;
		}
	} else {
		/* No valid CIRs found. */
		current->n_cir = 0;
		current->cirs = NULL;
		/* Make sure we skip any remaining data. */
		uci_message_skip(parser, remaining_size);
	}

	return QERR_SUCCESS;
}

enum qerr cherry_uci_client_session_diag_process_frame_reports(
	struct session_diag_ntf *diag_ntf, struct uci_message_parser *parser)
{
	uint8_t field;
	uint16_t field_size;
	enum qerr ret = QERR_SUCCESS;

	/* Process each frame report. */
	for (unsigned int i = 0; i < diag_ntf->data->n_frame_report; i++) {
		struct cherry_common_diag_frame *current =
			&diag_ntf->data->frame_report[i];
		uint8_t num_fields;

		/* Check size for minimum frame report data. */
		if (uci_message_remaining(parser) < 5) {
			QLOGE("Invalid diagnostic frame report size");
			return QERR_EINVAL;
		}

		/* Parse frame info: action, antenna_set, frame_status. */
		current->action = uci_message_get_8bit(parser);
		current->antenna_set = uci_message_get_8bit(parser);
		current->extra_status = uci_message_get_16bit(parser);
		current->extra_status_present = true;

		/* Parse number of dynamic fields. */
		num_fields = uci_message_get_8bit(parser);

		/* Process each dynamic field as a TLV. */
		for (int field_index = 0; field_index < num_fields;
		     field_index++) {
			/* Check size for field tag and length. */
			if (uci_message_remaining(parser) < 3) {
				QLOGE("Invalid QORVO diagnostic field header size");
				return QERR_EINVAL;
			}

			field = uci_message_get_8bit(parser);
			field_size = uci_message_get_16bit(parser);

			/* Check size for field data. */
			if (uci_message_remaining(parser) < field_size) {
				QLOGE("Invalid diagnostic field data size: field=%u, size=%u",
				      field, field_size);
				return QERR_EINVAL;
			}

			/* Process the field based on its tag. */
			switch (field) {
			case UCI_QORVO_DIAG_REPORT_AOAS:
				if (field_size % TLV_LENGTH_AOA != 0) {
					QLOGE("Invalid AOA field size: %u",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				ret = process_aoas_data(parser, current,
							field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;

			case UCI_QORVO_DIAG_REPORT_CFO_Q26:
				if (field_size != 4) {
					QLOGE("Invalid CFO field size: %u, expected 4",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				ret = process_cfo_data(parser, current);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;

			case UCI_QORVO_DIAG_REPORT_EMITTER_SHORT_ADDR:
				if (field_size != 2) {
					QLOGE("Invalid emitter short address field size: %u, expected 2",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				ret = process_emitter_addr_data(parser,
								current);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;

			case UCI_QORVO_DIAG_REPORT_SEGMENT_METRICS:
				if (field_size == 0) {
					QLOGE("Invalid segment metrics field size: %u",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				ret = process_segment_metrics_data(
					parser, current, field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;

			case UCI_QORVO_DIAG_REPORT_CIRS:
				if (field_size < CIR_FIXED_HEAD_LENGTH) {
					QLOGE("Invalid CIR field size: %u, expected at least %u",
					      field_size,
					      CIR_FIXED_HEAD_LENGTH);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				ret = process_cir_data(parser, current,
						       field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;

			case UCI_QORVO_DIAG_REPORT_TIMESTAMP_CONF:
				/* Timestamp confidence field (1 byte). */
				if (field_size != 1) {
					QLOGE("Invalid timestamp confidence field size: %u, expected 1",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				current->timestamp_confidence =
					uci_message_get_8bit(parser);
				current->timestamp_confidence_present = true;
				break;

			case UCI_QORVO_DIAG_REPORT_FIRA_MSG_ID:
				if (field_size != 1) {
					QLOGE("Invalid FiRa message ID field size: %u, expected 1",
					      field_size);
					uci_message_skip(parser, field_size);
					return QERR_EINVAL;
				}
				current->fira_message_id =
					uci_message_get_8bit(parser);
				current->fira_message_id_present = true;
				break;

			default:
				/* Skip unknown fields. */
				QLOGD("Skipping unknown field type : %u, skipping %d bytes",
				      field, field_size);
				uci_message_skip(parser, field_size);
				break;
			}
		}

		current->msg_id = 0;
	}
	return ret;
}

void cherry_uci_client_session_diag_free_base_report(
	struct session_diag_ntf *ntf)
{
	if (ntf)
		qfree(ntf);
}

enum qerr cherry_uci_client_session_diag_alloc_data_report(
	struct session_diag_ntf *diag_ntf, uint8_t num_reports)
{
	/* Allocate diagnostic report structure with space for all frame reports. */
	diag_ntf->data = qcalloc(
		1,
		sizeof(struct cherry_common_diag_report) +
			num_reports * sizeof(struct cherry_common_diag_frame));
	if (!diag_ntf->data) {
		QLOGE("Failed to allocate memory for diagnostics report");
		return QERR_ENOMEM;
	}

	return QERR_SUCCESS;
}

/**
 * cherry_uci_client_session_diag_free_data_report - Free memory allocated for diagnostics.
 * @data: Pointer to diagnostic report data to free.
 */
void cherry_uci_client_session_diag_free_data_report(
	struct cherry_common_diag_report *data)
{
	if (!data)
		return;

	for (unsigned int i = 0; i < data->n_frame_report; i++) {
		struct cherry_common_diag_frame *current =
			&data->frame_report[i];
		if (current->seg_metrics)
			qfree(current->seg_metrics);
		if (current->aoas)
			qfree(current->aoas);
		if (current->cirs) {
			for (unsigned int cir_index = 0;
			     cir_index < current->n_cir; cir_index++) {
				if (current->cirs[cir_index].taps)
					qfree(current->cirs[cir_index].taps);
			}
			qfree(current->cirs);
		}
	}
	qfree(data);
}
