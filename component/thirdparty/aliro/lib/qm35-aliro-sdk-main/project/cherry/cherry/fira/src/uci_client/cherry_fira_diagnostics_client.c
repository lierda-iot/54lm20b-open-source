/*
 * Implementation for fira client functions
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "cherry_fira_diagnostics_client.h"

#include "cherry/cherry_common.h"
#include "qlog.h"

/**
 * struct tmp_cir - Temporary structure to hold CIR data during parsing.
 * @cir: Common CIR structure.
 * @next: Pointer to the next temporary CIR structure.
 */
struct tmp_cir {
	struct cherry_common_cir cir;
	struct tmp_cir *next;
};

/**
 * free_tmp_cirs - Free temporary CIR structures.
 * @cir: Pointer to the head of the temporary CIR linked list.
 *
 * Return: None.
 */
static void free_tmp_cirs(struct tmp_cir *cir)
{
	struct tmp_cir *todel;
	while (cir != NULL) {
		todel = cir;
		cir = cir->next;
		if (todel->cir.taps != NULL)
			qfree(todel->cir.taps);
		qfree(todel);
	}
}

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
 * process_extra_status_data - Process extra status data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 *
 * Return: None.
 */
static void process_extra_status_data(struct uci_message_parser *parser,
				      struct cherry_common_diag_frame *current)
{
	current->extra_status = uci_message_get_16bit(parser);
	current->extra_status_present = true;
}

/**
 * process_cfo_data - Process CFO data from diagnostics.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 *
 * Return: None.
 */
static void process_cfo_data(struct uci_message_parser *parser,
			     struct cherry_common_diag_frame *current)
{
	current->cfo_q26 = uci_message_get_32bit(parser);
	current->cfo_present = true;
}

/**
 * process_emitter_short_addr_data - Process emitter short address data.
 * @parser: UCI message parser.
 * @current: Current frame report to populate.
 *
 * Return: None.
 */
static void
process_emitter_short_addr_data(struct uci_message_parser *parser,
				struct cherry_common_diag_frame *current)
{
	current->emitter_short_addr = uci_message_get_16bit(parser);
	current->emitter_short_addr_present = true;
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
	current->n_seg_metrics = field_size / TLV_LENGTH_SEG_METRICS_FIRA;
	current->seg_metrics = (struct cherry_common_segment_metrics *)qcalloc(
		1, sizeof(struct cherry_common_segment_metrics) *
			   current->n_seg_metrics);

	if (!current->seg_metrics) {
		QLOGE("Failed to allocate segment metrics array");
		return QERR_ENOMEM;
	}

	for (size_t nmetrics = 0; nmetrics < current->n_seg_metrics;
	     nmetrics++) {
		struct cherry_common_segment_metrics *cur_segment_metrics =
			&current->seg_metrics[nmetrics];
		cur_segment_metrics->receiver_segment =
			uci_message_get_8bit(parser);
		cur_segment_metrics->noise_value =
			uci_message_get_16bit(parser);
		cur_segment_metrics->rsl_q8 = uci_message_get_16bit(parser);
		cur_segment_metrics->fp_index = uci_message_get_16bit(parser);
		cur_segment_metrics->fp_rsl_q8 = uci_message_get_16bit(parser);
		cur_segment_metrics->fp_ns_q6 = uci_message_get_16bit(parser);
		cur_segment_metrics->pp_index = uci_message_get_16bit(parser);
		cur_segment_metrics->pp_rsl_q8 = uci_message_get_16bit(parser);
		cur_segment_metrics->pp_ns_q6 = uci_message_get_16bit(parser);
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
	uint16_t remaining_size = field_size;
	uint8_t cir_number = 0;
	struct tmp_cir *head = NULL;
	struct tmp_cir *tmp;
	while (remaining_size != 0) {
		if (remaining_size < TLV_FIXED_LENGTH_CIR) {
			uci_message_skip(parser, remaining_size);
			goto free_tmp_cir_step;
		}
		cir_number++;
		remaining_size -= TLV_FIXED_LENGTH_CIR;
		tmp = head;
		head = (struct tmp_cir *)qcalloc(1, sizeof(struct tmp_cir));
		if (!head) {
			if (tmp)
				free_tmp_cirs(tmp);
			QLOGE("Failed to allocate temporary CIR");
			return QERR_ENOMEM;
		}
		head->next = tmp;
		head->cir.receiver_segment = uci_message_get_8bit(parser);
		head->cir.fpath_tap_offset = uci_message_get_8bit(parser);
		head->cir.n_taps = uci_message_get_8bit(parser);
		head->cir.tap_size = uci_message_get_8bit(parser);
		if (remaining_size < (head->cir.n_taps * head->cir.tap_size)) {
			uci_message_skip(parser, remaining_size);
			goto free_tmp_cir_step;
		}
		remaining_size -= (head->cir.n_taps * head->cir.tap_size);
		head->cir.taps =
			qcalloc((head->cir.n_taps * head->cir.tap_size),
				sizeof(uint8_t));
		if (!head->cir.taps) {
			free_tmp_cirs(head);
			QLOGE("Failed to allocate temporary CIR taps");
			return QERR_ENOMEM;
		}
		uci_message_get(parser, head->cir.taps,
				(head->cir.n_taps * head->cir.tap_size));
	}
	current->n_cir = cir_number;
	tmp = head;
	current->cirs = (struct cherry_common_cir *)qcalloc(
		cir_number, sizeof(struct cherry_common_cir));
	if (!current->cirs) {
		free_tmp_cirs(head);
		QLOGE("Failed to allocate CIR");
		return QERR_ENOMEM;
	}
	for (int cir_index = cir_number - 1; cir_index >= 0; cir_index--) {
		current->cirs[cir_index].receiver_segment =
			tmp->cir.receiver_segment;
		current->cirs[cir_index].fpath_tap_offset =
			tmp->cir.fpath_tap_offset;
		current->cirs[cir_index].n_taps = tmp->cir.n_taps;
		current->cirs[cir_index].tap_size = tmp->cir.tap_size;
		current->cirs[cir_index].taps = qcalloc(
			(tmp->cir.n_taps * tmp->cir.tap_size), sizeof(uint8_t));
		memcpy(current->cirs[cir_index].taps, tmp->cir.taps,
		       (tmp->cir.n_taps * tmp->cir.tap_size) * sizeof(uint8_t));
		tmp = tmp->next;
	}
free_tmp_cir_step:
	free_tmp_cirs(head);

	return QERR_SUCCESS;
}

void cherry_uci_client_fira_diag_free_base_report(struct diagnostic_info *diag)
{
	if (diag) {
		qfree(diag);
	}
}

enum qerr
cherry_uci_client_fira_diag_alloc_data_report(struct diagnostic_info *diag,
					      uint8_t num_reports)
{
	/* Allocate diagnostic report structure with space for all frame reports. */
	diag->data = qcalloc(
		1,
		sizeof(struct cherry_common_diag_report) +
			num_reports * sizeof(struct cherry_common_diag_frame));
	if (!diag->data) {
		QLOGE("Failed to allocate memory for diagnostics report");
		return QERR_ENOMEM;
	}

	return QERR_SUCCESS;
}

/**
 * cherry_uci_client_fira_diag_free_data_report - Free memory allocated for diagnostics.
 * @data: Pointer to diagnostic report data to free.
 */
void cherry_uci_client_fira_diag_free_data_report(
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

enum qerr cherry_uci_client_fira_diag_process_frame_reports(
	struct diagnostic_info *diag, struct uci_message_parser *parser)
{
	enum qerr ret = QERR_SUCCESS;
	uint8_t field;
	uint16_t field_size;

	for (uint32_t i = 0; i < diag->data->n_frame_report; i++) {
		struct cherry_common_diag_frame *current =
			&diag->data->frame_report[i];
		uint8_t nb_fields;

		/* Check size for minimum diag report data. */
		if (uci_message_remaining(parser) < 4) {
			QLOGE("Invalid FiRa diagnostic frame report size");
			return QERR_EINVAL;
		}

		current->msg_id = uci_message_get_8bit(parser);
		current->action = uci_message_get_8bit(parser);
		current->antenna_set = uci_message_get_8bit(parser);
		nb_fields = uci_message_get_8bit(parser);

		for (int field_index = 0; field_index < nb_fields;
		     field_index++) {
			/* Check size for field and size. */
			if (uci_message_remaining(parser) < 3) {
				QLOGE("Invalid FiRa diagnostic field header size");
				return QERR_EINVAL;
			}
			field = uci_message_get_8bit(parser);
			field_size = uci_message_get_16bit(parser);

			/* Check size for field data. */
			if (uci_message_remaining(parser) < field_size) {
				QLOGE("Invalid FiRa diagnostic field data size: field=%u, size=%u",
				      field, field_size);
				return QERR_EINVAL;
			}

			switch (field) {
			case UCI_DIAG_REPORT_AOAS:
				if (field_size % TLV_LENGTH_AOA != 0) {
					QLOGE("Invalid AOA field size: %u",
					      field_size);
					return QERR_EINVAL;
				}
				ret = process_aoas_data(parser, current,
							field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;
			case UCI_DIAG_REPORT_EXTRA_STATUS:
				if (field_size != 2) {
					QLOGE("Invalid extra status field size: %u, expected 2",
					      field_size);
					return QERR_EINVAL;
				}
				process_extra_status_data(parser, current);
				break;
			case UCI_DIAG_REPORT_CFO_Q26:
				if (field_size != 4) {
					QLOGE("Invalid CFO field size: %u, expected 4",
					      field_size);
					return QERR_EINVAL;
				}
				process_cfo_data(parser, current);
				break;
			case UCI_DIAG_REPORT_EMITTER_SHORT_ADDR:
				if (field_size != 2) {
					QLOGE("Invalid emitter short address field size: %u, expected 2",
					      field_size);
					return QERR_EINVAL;
				}
				process_emitter_short_addr_data(parser,
								current);
				break;
			case UCI_DIAG_REPORT_SEGMENT_METRICS:
				if (field_size % TLV_LENGTH_SEG_METRICS_FIRA !=
				    0) {
					QLOGE("Invalid segment metrics field size: %u",
					      field_size);
					return QERR_EINVAL;
				}
				ret = process_segment_metrics_data(
					parser, current, field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;
			case UCI_DIAG_REPORT_CIRS: {
				if (field_size < TLV_FIXED_LENGTH_CIR) {
					QLOGE("Invalid CIR field size: %u, expected at least %u",
					      field_size, TLV_FIXED_LENGTH_CIR);
					return QERR_EINVAL;
				}
				ret = process_cir_data(parser, current,
						       field_size);
				if (ret != QERR_SUCCESS) {
					return ret;
				}
				break;
			}
			default:
				uci_message_skip(parser, field_size);
				break;
			}
		}
	}
	return ret;
}
