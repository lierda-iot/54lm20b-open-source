/*
 * Copyright (c) 2019-2026 Beijing Hanwei Innovation Technology Ltd. Co. and
 * its subsidiaries and affiliates (collectly called MKSEMI).
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form, except as embedded into an MKSEMI
 *    integrated circuit in a product or a software update for such product,
 *    must reproduce the above copyright notice, this list of conditions and
 *    the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of MKSEMI nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * 4. This software, with or without modification, must only be used with a
 *    MKSEMI integrated circuit.
 *
 * 5. Any software provided in binary form under this license must not be
 *    reverse engineered, decompiled, modified and/or disassembled.
 *
 * THIS SOFTWARE IS PROVIDED BY MKSEMI "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, NONINFRINGEMENT, AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL MKSEMI OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "uh_uwbs.h"
#include "uh_bus.h"
#include "easy_intf.h"

static int32_t uh_sess_init(uwbs_t *uwbs,
    uint32_t sess, uci_sess_type_e type,
    uint8_t const *tlvs, uint16_t tlen,
    sess_cb_t cb)
{
    UH_ASSERT(cb != NULL, "Invalid parameter");

    uci_msg_pnode_t *msg_init = uci_sess_init(sess, type);
    if (msg_init == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc sess_init failed", uwbs->bid, uwbs->bid);
        goto __si_failed;
    }

    uint8_t tags[64];
    uint16_t no_of_tags = uci_fetch_tags_from_tlvs(tlvs, tlen, tags, sizeof(tags));

    // handle is set to 0 for temporarily and will be fixed later
    uci_msg_pnode_t *msg_set_cfg = uci_sess_set_app_cfg(0, tlvs, no_of_tags, tlen);
    if (msg_set_cfg == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc sess_set_app_cfg failed", uwbs->bid, uwbs->bid);
        goto __sc_failed;
    }
    msg_init->next = msg_set_cfg;

#if (UH_RETRV_BACK_SESS_CFG == 1)
    uci_msg_pnode_t *msg_get_cfg = uci_sess_get_app_cfg(0, tags, no_of_tags, tlen);
    if (msg_get_cfg == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc sess_get_app_cfg failed", uwbs->bid, uwbs->bid);
        goto __gc_failed;
    }
    msg_set_cfg->next = msg_get_cfg;
#endif

    int32_t ret = uh_uwbs_sess_init(uwbs, sess, cb, msg_init);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] sess init failed:[0x%x]", uwbs->bid, uwbs->bid, ret);
    return ret;

#if (UH_RETRV_BACK_SESS_CFG == 1)
__gc_failed:
    uh_free(msg_set_cfg);
#endif

__sc_failed:
    uh_free(msg_init);

__si_failed:
    return UEC_OUT_OF_MEMORY;
}

uwbs_t *uh_create_uwbs(uint32_t bid, uint32_t uid, uwbs_cb_t cb)
{
    uwbs_t *uwbs = uh_uwbs_create(bid, uid, cb);
    UH_ASSERT(uwbs != NULL, "uwbs:[%u:%u] create failed", bid, uid);

    return uwbs;
}

int32_t uh_core_dev_reset(uwbs_t *uwbs, uint8_t code)
{
    int32_t ret = uh_uwbs_dev_reset(uwbs, code);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] reset failed:[0x%x]", uwbs->bid, uwbs->uid, ret);

    return ret;
}

int32_t uh_assign_reasm_buf(uwbs_t *uwbs, uint32_t *s_buff, uint16_t s_depth)
{
    int32_t ret = uh_uwbs_assign_reasm_buf(uwbs, s_buff, s_depth);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] assign reassemble buffer failed:[0x%x]", uwbs->bid, uwbs->uid, ret);

    return ret;
}

void uh_set_tsched_params_to_def(uh_tsched_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->dev_mac = NULL;
    params->no_of_cntrlee = 1;
    params->dst_mac = NULL;
    params->priority = 50;
    params->key_rot = OPS_DISABLE;
    params->key_rot_rate = 0;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->hop_mode = HOP_MODE_DISABLE;
    params->sts_cfg = STS_STATIC;
    params->llm = LLM_BYPASS;
    params->rr_ctrl = 0x03;
    params->block_stride = 0x00;
    params->inband_term_cnt = 0x01;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->slots_per_rr = 25;
    params->max_rr_retry = 0;
    params->max_meas = 0x00;
    params->ruselt_rpt = 0x01;
    params->sub_sess_id = 0;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->rssi_rptg = OPS_DISABLE;
    params->aoa_req = AOA_REQ_ENABLE;
    params->az_lower = -180;
    params->az_upper = 180;
    params->elev_lower = -90;
    params->elev_upper = 90;
    params->near_prox = 0;
    params->far_prox = 20000;
    params->sess_key = NULL;
    params->sub_sess_key = NULL;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->rframe = RFRAME_SP3;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_aoa_params_to_def(uh_aoa_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->mac_mode = MAC_2BYTES_MHR_2BYTES;
    params->dev_mac = NULL;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->priority = 50;
    params->rng_dur = 200;
    params->max_rr_retry = 0;
    params->min_frames_per_rr = 4;
    params->inter_frame_intvl = 1;
    params->rept = 0;
    params->mtu_size = 0;
    params->max_meas = 0;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->dxfer_stat_ntf = OPS_DISABLE;
    params->meas_ntf_period = EVERY_RCVD_ADV_FRAME;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_cbased_params_to_def(uh_cbased_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->dev_mac = NULL;
    params->priority = 50;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->hop_mode = HOP_MODE_DISABLE;
    params->llm = LLM_BYPASS;
    params->rr_ctrl = 0x03;
    params->block_stride = 0x00;
    params->inband_term_cnt = 0x01;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->slots_per_rr = 25;
    params->max_rr_retry = 0;
    params->max_meas = 0x00;
    params->ruselt_rpt = 0x01;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->rssi_rptg = OPS_DISABLE;
    params->aoa_req = AOA_REQ_ENABLE;
    params->az_lower = -180;
    params->az_upper = 180;
    params->elev_lower = -90;
    params->elev_upper = 90;
    params->near_prox = 0;
    params->far_prox = 20000;
    params->cap_max = 0;
    params->cap_min = 0;
    params->jit_win = 0;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_dt_params_to_def(uh_dt_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->mac_mode = MAC_2BYTES_MHR_2BYTES;
    params->dev_mac = NULL;
    params->meth = DT_RANGING_DS_TWR;
    params->priority = 50;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->rrs_per_block = 0;
    params->skip_blocks = 0x00;
    params->rept = 0x00;
    params->tx_ts_cfg = 0x03;
    params->anch_cfo = VAL_INCLUDE;
    params->tx_active_rrs = INFO_ABSENCE;
    params->resp_tof = VAL_EXCLUDE;
    params->loca_v1 = NULL;
    params->loca_v2 = NULL;
    params->ntf_ver = DT_MEAS_NTF_V1;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->slots_per_rr = 25;
    params->max_rr_retry = 0x0;
    params->max_meas = 0x00;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->rssi_rptg = OPS_DISABLE;
    params->aoa_req = AOA_REQ_ENABLE;
    params->az_lower = -180;
    params->az_upper = 180;
    params->elev_lower = -90;
    params->elev_upper = 90;
    params->dxfer_stat_ntf = OPS_DISABLE;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_ut_params_to_def(uh_ut_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->mac_mode = MAC_2BYTES_MHR_2BYTES;
    params->dev_mac = NULL;
    params->dev_id_len = UT_ID_ABSENCE;
    params->dev_id = NULL;
    params->priority = 50;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->rept = 0;
    params->max_rr_retry = 0;
    params->aoa_req = AOA_REQ_ENABLE;
    params->az_lower = -180;
    params->az_upper = 180;
    params->elev_lower = -90;
    params->elev_upper = 90;
    params->tx_intvl = 2000;
    params->rand_win = 0;
    params->ntf_intvl = 0;
    params->ntf_blinks = 1;
    params->ntf_evts = 0;
    params->tx_ts = UT_TX_TS_ABSENCE;
    params->dxfer_stat_ntf = OPS_DISABLE;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_hus_params_to_def(uh_hus_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->mac_mode = MAC_2BYTES_MHR_2BYTES;
    params->dev_mac = NULL;
    params->priority = 50;
    params->hop_mode = HOP_MODE_DISABLE;
    params->block_stride = 0x00;
    params->inband_term_cnt = 0x01;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->slots_per_rr = 25;
    params->max_rr_retry = 0;
    params->max_meas = 0x00;
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_dxfer_params_to_def(uh_dxfer_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->mac_mode = MAC_2BYTES_MHR_2BYTES;
    params->dev_mac = NULL;
    params->priority = 50;
    params->key_rot = OPS_DISABLE;
    params->key_rot_rate = 0;
    params->vend_id = NULL;
    params->sts_iv = NULL;
    params->sts_cfg = STS_STATIC;
    params->llm = LLM_BYPASS;
    params->inband_term_cnt = 0x01;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->max_rr_retry = 0;
    params->sess_key = NULL;
    params->data_endp = (uci_sess_data_endp_e)(NON_SEC_EP_2_HOST | SEC_EP_2_HOST);
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->rframe = RFRAME_SP1;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

void uh_set_ccc_params_to_def(uh_ccc_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->priority = 50;
    params->hop_mode = HOP_MODE_DISABLE;
    params->hop_mode_key = 0;
    params->slot_dur = 2400;
    params->rng_dur = 96;
    params->slots_per_rr = 12;
    params->sts_idx = 0;
    params->ursk = NULL;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->near_prox = 0;
    params->far_prox = 20000;
    params->resp_slot_idx = 0;
    params->rng_proto_ver = 0x0100;
    params->ps_combo = PULSESHAPE_COMBO_00;
    params->ursk_ttl = 0x02D0;
    params->resp_part_cfg = OPS_ENABLE;
    params->channel = UWB_CHANNEL_9;
    params->ci = BPRF_PA_CI_10;
    params->cfg_id = 1;
}

void uh_set_aliro_params_to_def(uh_aliro_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->priority = 50;
    params->no_of_cntrlee = 1;
    params->hop_mode = HOP_MODE_DISABLE;
    params->hop_mode_key = 0;
    params->slot_dur = 2400;
    params->rng_dur = 96;
    params->slots_per_rr = 12;
    params->max_rr_retry = 0;
    params->sts_idx = 0;
    params->sess_key = NULL;
    params->near_prox = 0;
    params->far_prox = 20000;
    params->resp_slot_idx = 0;
    params->rng_proto_ver = 0x0100;
    params->max_meas = 0;
    params->sess_info_ntf = SESS_INFO_NTF_ENABLE;
    params->ps_combo = PULSESHAPE_COMBO_00;
    params->ursk_ttl = 0x02D0;
    params->resp_part_cfg = OPS_ENABLE;
    params->final_data2_flag = 0x00;
    params->aoa_req = 0;
    params->initiation_time = 0x00;
    params->mac_mode = 0x00;
    params->channel = UWB_CHANNEL_9;
    params->ci = BPRF_PA_CI_10;
    params->cfg_id = 1;
}

void uh_set_cust_params_to_def(uh_cust_params_t *params)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    params->dev_mac = NULL;
    params->no_of_cntrlee = 1;
    params->dst_mac = NULL;
    params->priority = 50;
    params->slot_dur = 2400;
    params->rng_dur = 200;
    params->aoa_req = AOA_REQ_DISABLE;
    params->channel = UWB_CHANNEL_9;
    params->prf = BPRF_PRF_62M4;
    params->rframe = RFRAME_SP0;
    params->ci = BPRF_PA_CI_10;
    params->pa_dur = PSR_SYMBOLS_64;
    params->sfd = BPRF_SFD_2;
    params->sts_segs = STS_SEGMENTS_1;
    params->sts_len = STS_LENGTH_64;
    params->phr_dr = BPRF_PHR_DR_850K;
    params->psdu_dr = PSDU_DR_6M8;
    params->fcs_type = FCS_CRC_16;
}

int32_t uh_sess_tsched_init(uwbs_t *uwbs, uint32_t sess, uh_tsched_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT((sess_type == RANGING_SESSION)
            || (sess_type == RANGING_INBAND_DATA_SESSION)
            || (sess_type == RANGING_ONLY_SECONDARY_SESSION)
            || (sess_type == RANGING_DATA_SECONDARY_SESSION),
            "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));

    uci_rr_usage_e rr_usge = params->rr_usage;
    UH_ASSERT(rr_usge <= DS_TWR_DEFER, "Invalid parameter");
    offset += uci_sess_rr_usage(params->rr_usage, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(params->sts_cfg, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_multi_node_mode((params->no_of_cntrlee == 1) ? ONE_TO_ONE : ONE_TO_MANY,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_no_of_cntrlee(params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_mac_add_mode(MAC_2BYTES_MHR_2BYTES, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr((uint8_t *)params->dev_mac, 2, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dst_mac_addr((uint8_t *)params->dst_mac, 2 * params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rr_control(params->rr_ctrl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aoa_result_req(params->aoa_req, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_near_prox_cfg(params->near_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_far_prox_cfg(params->far_prox, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->dev_role <= DEV_ROLE_INITIATOR, "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT((params->rframe == RFRAME_SP1) || (params->rframe == RFRAME_SP3), "Invalid parameter");
    offset += uci_sess_rframe_cfg(params->rframe, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rssi_rptg(params->rssi_rptg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(params->llm, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);

    if (!((params->sess_type >= RANGING_ONLY_SECONDARY_SESSION) && (params->sess_type <= RANGING_DATA_SECONDARY_SESSION)))
    {
        offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_hop_mode(params->hop_mode, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_block_stride_len(params->block_stride, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_inband_term_attemp_count(params->inband_term_cnt, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_max_no_of_meas(params->max_meas, &tlvs[offset], sizeof(tlvs) - offset);
    }

    if (params->aoa_req != AOA_REQ_DISABLE)
    {
        offset += uci_sess_aoa_bound_cfg(params->az_lower, params->az_upper,
            params->elev_lower, params->elev_upper,
            &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_key_rot(params->key_rot, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_key_rot_rate(params->key_rot_rate, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_result_rpt_cfg(params->ruselt_rpt, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->sub_sess_id != 0)
    {
        offset += uci_sess_sub_sess_id(params->sub_sess_id, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->sess_key != NULL)
    {
        offset += uci_sess_sess_key(params->sess_key_len, params->sess_key, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sub_sess_key != NULL)
    {
        offset += uci_sess_sub_sess_key(params->sess_key_len, params->sub_sess_key, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, sess_type, tlvs, offset, cb);
}

int32_t uh_sess_aoa_init(uwbs_t *uwbs, uint32_t sess, uh_aoa_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT((sess_type <= RANGING_INBAND_DATA_SESSION), "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_rr_usage(OWR_AOA, &tlvs[0], sizeof(tlvs));
    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(STS_STATIC, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_mac_add_mode(params->mac_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr(params->dev_mac,
        (params->mac_mode == MAC_2BYTES_MHR_2BYTES) ? 2 : 8,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->sess_info_ntf <= SESS_INFO_NTF_ENABLE, "Invalid parameter");
    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT((params->dev_role == DEV_ROLE_ADVERTISER) || (params->dev_role == DEV_ROLE_OBSERVER), "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rframe_cfg(RFRAME_SP1, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(LLM_BYPASS, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_data_rept_count(params->rept, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->dev_role != DEV_ROLE_ADVERTISER)
    {
        offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_min_frames_per_rr(params->min_frames_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_mtu_size(params->mtu_size, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_inter_frame_intvl(params->inter_frame_intvl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_owr_aoa_meas_ntf_period(params->meas_ntf_period, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_data_xfer_stat_ntf_conf(params->dxfer_stat_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, sess_type, tlvs, offset, cb);
}

int32_t uh_sess_cbased_init(uwbs_t *uwbs, uint32_t sess, uh_cbased_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT((sess_type == RANGING_SESSION)
            || (sess_type == RANGING_INBAND_DATA_SESSION)
            || (sess_type == RANGING_ONLY_SECONDARY_SESSION)
            || (sess_type == RANGING_DATA_SECONDARY_SESSION),
            "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));

    uci_rr_usage_e rr_usge = params->rr_usage;
    UH_ASSERT((rr_usge == SS_TWR_NON_DEFER) || (rr_usge == DS_TWR_NON_DEFER) ||
                (rr_usge == ESS_TWR_NON_DEFER) || (rr_usge == ADS_TWR_NON_DEFER),
            "Invalid parameter");
    offset += uci_sess_rr_usage(params->rr_usage, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_sche_mode(CONTENTION_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(STS_STATIC, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_mac_add_mode(MAC_2BYTES_MHR_2BYTES, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr((uint8_t *)params->dev_mac, 2, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);

    if (!((params->sess_type >= RANGING_ONLY_SECONDARY_SESSION) && (params->sess_type <= RANGING_DATA_SECONDARY_SESSION)))
    {
        offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_hop_mode(params->hop_mode, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_block_stride_len(params->block_stride, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_inband_term_attemp_count(params->inband_term_cnt, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_max_no_of_meas(params->max_meas, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rr_control(params->rr_ctrl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aoa_result_req(params->aoa_req, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->sess_info_ntf <= SESS_INFO_NTF_INSIDE_RANGE_AOA, "Invalid parameter");
    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_near_prox_cfg(params->near_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_far_prox_cfg(params->far_prox, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->dev_role <= DEV_ROLE_INITIATOR, "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rframe_cfg(RFRAME_SP1, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rssi_rptg(params->rssi_rptg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(params->llm, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->aoa_req != AOA_REQ_DISABLE)
    {
        offset += uci_sess_aoa_bound_cfg(params->az_lower, params->az_upper,
                params->elev_lower, params->elev_upper,
                &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_cap_size_range(params->cap_max, params->cap_min, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_tx_jit_win_size(params->jit_win, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_result_rpt_cfg(params->ruselt_rpt, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, sess_type, tlvs, offset, cb);
}

int32_t uh_sess_dt_init(uwbs_t *uwbs, uint32_t sess, uh_dt_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT(sess_type <= RANGING_INBAND_DATA_SESSION, "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_rr_usage(OWR_DL_TDOA, &tlvs[0], sizeof(tlvs));
    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(STS_STATIC, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_mac_add_mode(params->mac_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr(params->dev_mac,
        (params->mac_mode == MAC_2BYTES_MHR_2BYTES) ? 2 : 8,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aoa_result_req(params->aoa_req, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->sess_info_ntf <= SESS_INFO_NTF_ENABLE, "Invalid parameter");
    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT((params->dev_role == DEV_ROLE_INITIATOR) || (params->dev_role == DEV_ROLE_DT_TAG), "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rframe_cfg(RFRAME_SP1, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rssi_rptg(params->rssi_rptg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(LLM_BYPASS, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->aoa_req != AOA_REQ_DISABLE)
    {
        offset += uci_sess_aoa_bound_cfg(params->az_lower, params->az_upper,
                params->elev_lower, params->elev_upper,
                &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_dl_tdoa_rrs_per_block(params->rrs_per_block, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->dev_role != DEV_ROLE_DT_ANCHOR)
    {
        offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_no_of_meas(params->max_meas, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_rng_method(params->meth, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_tx_ts_conf(params->tx_ts_cfg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_hop_count(params->hop_count, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_anch_cfo(params->anch_cfo, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->loca_v1 != NULL)
    {
        offset += uci_sess_dl_tdoa_anch_loca(params->loca_v1, &tlvs[offset], sizeof(tlvs) - offset);
    }
    else if (params->loca_v2 != NULL)
    {
        offset += uci_sess_dl_tdoa_anch_loca_v2(params->loca_v2, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_dl_tdoa_meas_ntf_v2(params->ntf_ver, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_tx_active_rrs(params->tx_active_rrs, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_block_skipping(params->skip_blocks, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_data_xfer_stat_ntf_conf(params->dxfer_stat_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dl_tdoa_resp_tof(params->resp_tof, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, sess_type, tlvs, offset, cb);
}

int32_t uh_sess_ut_init(uwbs_t *uwbs, uint32_t sess, uh_ut_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT(sess_type <= RANGING_INBAND_DATA_SESSION, "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_rr_usage(OWR_UL_TDOA, &tlvs[0], sizeof(tlvs));
    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(STS_STATIC, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_mac_add_mode(params->mac_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr(params->dev_mac,
        (params->mac_mode == MAC_2BYTES_MHR_2BYTES) ? 2 : 8,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aoa_result_req(params->aoa_req, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT((params->dev_role >= DEV_ROLE_UT_SYNC_ANCHOR) && (params->dev_role <= DEV_ROLE_UT_TAG), "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_rframe_cfg(RFRAME_SP1, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(LLM_BYPASS, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->aoa_req != AOA_REQ_DISABLE)
    {
        offset += uci_sess_aoa_bound_cfg(params->az_lower, params->az_upper,
                params->elev_lower, params->elev_upper,
                &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ul_tdoa_tx_intvl(params->tx_intvl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ul_tdoa_rand_win(params->rand_win, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ul_tdoa_ntf_rpt_cfg(params->ntf_intvl, params->ntf_blinks, params->ntf_evts, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ul_tdoa_dev_id(params->dev_id_len, (uint8_t const *)params->dev_id, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ul_tdoa_tx_ts(params->tx_ts, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_data_xfer_stat_ntf_conf(params->dxfer_stat_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, params->sess_type, tlvs, offset, cb);
}

int32_t uh_sess_hus_init(uwbs_t *uwbs, uint32_t sess, uh_hus_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));
    offset += uci_sess_rr_usage(HYBRID_SCHEDULING, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sche_mode(HYBRID_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(STS_STATIC, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_mac_add_mode(params->mac_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr(params->dev_mac,
        (params->mac_mode == MAC_2BYTES_MHR_2BYTES) ? 2 : 8,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->dev_role <= DEV_ROLE_INITIATOR, "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->dev_type != DEV_TYPE_CONTROLLER)
    {
        offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_hop_mode(params->hop_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_block_stride_len(params->block_stride, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_inband_term_attemp_count(params->inband_term_cnt, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_no_of_meas(params->max_meas, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, HUS_PRIMARY_SESSION, tlvs, offset, cb);
}

int32_t uh_sess_dxfer_init(uwbs_t *uwbs, uint32_t sess, uh_dxfer_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uci_sess_type_e sess_type = params->sess_type;
    UH_ASSERT((sess_type == DEDICATED_DATA_XFER_SESSION) || (sess_type == INBAND_DATA_SECONDARY_SESSION), "Invalid parameter");

    uint8_t tlvs[192];
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));
    offset += uci_sess_rr_usage(DATA_XFER, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_cfg(params->sts_cfg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_mac_add_mode(params->mac_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr(params->dev_mac,
        (params->mac_mode == MAC_2BYTES_MHR_2BYTES) ? 2 : 8,
        &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);

    if (!((params->sess_type >= RANGING_ONLY_SECONDARY_SESSION) && (params->sess_type <= RANGING_DATA_SECONDARY_SESSION)))
    {
        offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
        offset += uci_sess_inband_term_attemp_count(params->inband_term_cnt, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->dev_role <= DEV_ROLE_INITIATOR, "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->rframe <= RFRAME_SP1, "Invalid parameter");
    offset += uci_sess_rframe_cfg(params->rframe, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_link_layer_mode(params->llm, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_prf_mode(params->prf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_key_rot(params->key_rot, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_key_rot_rate(params->key_rot_rate, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->vend_id != NULL)
    {
        offset += uci_sess_vend_id((uint8_t *)params->vend_id, &tlvs[offset], sizeof(tlvs) - offset);
    }
    if (params->sts_iv != NULL)
    {
        offset += uci_sess_static_sts_iv((uint8_t *)params->sts_iv, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->dev_type != DEV_TYPE_CONTROLLER)
    {
        offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->sess_key != NULL)
    {
        offset += uci_sess_sess_key(params->sess_key_len, params->sess_key, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_app_data_endp(params->data_endp, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, sess_type, tlvs, offset, cb);
}

int32_t uh_sess_ccc_init(uwbs_t *uwbs, uint32_t sess, uh_ccc_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uint8_t tlvs[192];

    UH_ASSERT((params->dev_type == DEV_TYPE_CCC_CONTROLLER) || (params->dev_type == DEV_TYPE_CCC_CONTROLEE), "Invalid parameter");
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));

    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_no_of_cntrlee(params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_hop_mode(params->hop_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_hop_mode_key(params->hop_mode_key, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_idx(params->sts_idx, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->ursk != NULL)
    {
        offset += uci_sess_sess_key(32, (uint8_t const *)params->ursk, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_near_prox_cfg(params->near_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_far_prox_cfg(params->far_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_resp_slot_idx(params->resp_slot_idx, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_rng_proto_ver(params->rng_proto_ver, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_ps_combo(params->ps_combo, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_ursk_ttl(params->ursk_ttl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_resp_part_cfg(params->resp_part_cfg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->cfg_id == 0)
    {
        offset += uci_sess_sfd_id(BPRF_SFD_0, &tlvs[offset], sizeof(tlvs) - offset);
    }
    else
    {
        offset += uci_sess_sfd_id(BPRF_SFD_2, &tlvs[offset], sizeof(tlvs) - offset);
    }
    offset += uci_sess_ccc_uwb_cfg_id(params->cfg_id, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, CCC_RANGING_SESSION, tlvs, offset, cb);
}

int32_t uh_sess_aliro_init(uwbs_t *uwbs, uint32_t sess, uh_aliro_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uint8_t tlvs[192];

    UH_ASSERT((params->dev_type == DEV_TYPE_CCC_CONTROLLER) || (params->dev_type == DEV_TYPE_CCC_CONTROLEE), "Invalid parameter");
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));

    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_no_of_cntrlee(params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_hop_mode(params->hop_mode, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_hop_mode_key(params->hop_mode_key, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slots_per_rr(params->slots_per_rr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_rr_retry(params->max_rr_retry, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_idx(params->sts_idx, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_uwb_init_time(params->initiation_time, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aoa_result_req(params->aoa_req, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->sess_key != NULL)
    {
        offset += uci_sess_sess_key(32, (uint8_t const *)params->sess_key, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_info_ntf_cfg(params->sess_info_ntf, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_max_no_of_meas(params->max_meas, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_near_prox_cfg(params->near_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_far_prox_cfg(params->far_prox, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_resp_slot_idx(params->resp_slot_idx, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_rng_proto_ver(params->rng_proto_ver, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_ps_combo(params->ps_combo, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_ursk_ttl(params->ursk_ttl, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ccc_resp_part_cfg(params->resp_part_cfg, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_aliro_mac_mode(params->mac_mode,  &tlvs[offset], sizeof(tlvs) - offset);
    /* Vendor SDK bug: this passed params->sts_idx (a 32-bit STS index) into the
     * 1-byte FINAL_DATA2_FLAG, truncating to a garbage value (e.g. 0x21). That flag
     * controls the Aliro Final-frame data2 payload / frame format, so a wrong value
     * makes the controlee's ranging frames mismatch the controller's -> session
     * starts (42 00 OK) but no SESSION_INFO_NTF ever arrives. Pass the real flag. */
    offset += uci_sess_aliro_final_data2_flag(params->final_data2_flag, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->cfg_id == 0)
    {
        offset += uci_sess_sfd_id(BPRF_SFD_0, &tlvs[offset], sizeof(tlvs) - offset);
    }
    else
    {
        offset += uci_sess_sfd_id(BPRF_SFD_2, &tlvs[offset], sizeof(tlvs) - offset);
    }
    offset += uci_sess_ccc_uwb_cfg_id(params->cfg_id, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, ALIRO_RANGING_SESSION, tlvs, offset, cb);
}

int32_t uh_sess_cust_init(uwbs_t *uwbs, uint32_t sess, uh_cust_params_t *params, sess_cb_t cb)
{
    UH_ASSERT(params != NULL, "Invalid parameter");

    uint8_t tlvs[192];

    UH_ASSERT((params->dev_type == DEV_TYPE_CCC_CONTROLLER) || (params->dev_type == DEV_TYPE_CCC_CONTROLEE), "Invalid parameter");
    uint16_t offset = uci_sess_dev_type(params->dev_type, &tlvs[0], sizeof(tlvs));

    offset += uci_sess_rr_usage(DS_TWR_NON_DEFER, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sche_mode(TIME_SCHEDULE, &tlvs[offset], sizeof(tlvs) - offset);

    if (params->no_of_cntrlee == 1)
    {
        offset += uci_sess_multi_node_mode(ONE_TO_ONE, &tlvs[offset], sizeof(tlvs) - offset);
    }
    else
    {
        offset += uci_sess_multi_node_mode(ONE_TO_MANY, &tlvs[offset], sizeof(tlvs) - offset);
    }

    offset += uci_sess_ch_num(params->channel, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_no_of_cntrlee(params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_mac_add_mode(MAC_2BYTES_MHR_2BYTES, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dev_mac_addr((uint8_t *)params->dev_mac, 2, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_dst_mac_addr((uint8_t *)params->dst_mac, 2 * params->no_of_cntrlee, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_slot_duration(params->slot_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_duration(params->rng_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_fcs_type(params->fcs_type, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT(params->dev_role <= DEV_ROLE_INITIATOR, "Invalid parameter");
    offset += uci_sess_dev_role(params->dev_role, &tlvs[offset], sizeof(tlvs) - offset);

    UH_ASSERT((params->rframe == RFRAME_SP0) || (params->rframe == RFRAME_SP1), "Invalid parameter");
    offset += uci_sess_rframe_cfg(params->rframe, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_pa_ci(params->ci, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sfd_id(params->sfd, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_psdu_dr(params->psdu_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_pa_dur(params->pa_dur, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_rng_time_struct(BLOCK_BASED, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sess_priority(params->priority, &tlvs[offset], sizeof(tlvs) - offset);

    offset += uci_sess_no_of_sts_segs(params->sts_segs, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_bprf_phr_dr(params->phr_dr, &tlvs[offset], sizeof(tlvs) - offset);
    offset += uci_sess_sts_len(params->sts_len, &tlvs[offset], sizeof(tlvs) - offset);

    return uh_sess_init(uwbs, sess, CUSTOM_RANGING_SESSION, tlvs, offset, cb);
}

int32_t uh_sess_crt_ll(uwbs_t *uwbs, uint32_t handle, uci_llm_sel_e sel, uint8_t const dest[8],
    bool msdu_set, uci_max_sdu_e tx, uci_max_sdu_e rx)
{
    UH_ASSERT(dest != NULL, "Invalid parameter");

    uci_msg_pnode_t *msg_crt = uci_sess_crt_ll(handle ,sel, dest, msdu_set, tx, rx);
    if (msg_crt == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc crt_ll failed", uwbs->bid, uwbs->bid);
        return UEC_OUT_OF_MEMORY;
    }

    int32_t ret = uh_uwbs_sess_crt_ll(uwbs, handle, msg_crt);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] create logical link failed:[0x%x]", uwbs->bid, uwbs->bid, ret);

    return ret;
}

int32_t uh_sess_cls_ll(uwbs_t *uwbs, uint32_t conn_id)
{
    uci_msg_pnode_t *msg_cls = uci_sess_cls_ll(conn_id);
    if (msg_cls == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc cls_ll failed", uwbs->bid, uwbs->bid);
        return UEC_OUT_OF_MEMORY;
    }

    int32_t ret = uh_uwbs_add_ll_pnodes(uwbs, conn_id, msg_cls);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] add ll pnodes failed:[0x%x]", uwbs->bid, uwbs->bid, ret);

    return ret;
}

int32_t uh_sess_get_ll_param(uwbs_t *uwbs, uint32_t conn_id)
{
    uci_msg_pnode_t *msg_get = uci_sess_get_ll_param(conn_id);
    if (msg_get == NULL)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] malloc get_ll_param failed", uwbs->bid, uwbs->bid);
        return UEC_OUT_OF_MEMORY;
    }

    int32_t ret = uh_uwbs_add_ll_pnodes(uwbs, conn_id, msg_get);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] add ll pnodes failed:[0x%x]", uwbs->bid, uwbs->bid, ret);

    return ret;
}

int32_t uh_send_byp_data_pkt(uwbs_t *uwbs, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes)
{
    int32_t ret = uh_uwbs_send_byp_data_pkt(uwbs, handle, dest, data, bytes);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] handle:[0x%x] send dmsg failed:[0x%x]", uwbs->bid, uwbs->bid, handle, ret);

    return ret;
}

int32_t uh_send_ll_data_pkt(uwbs_t *uwbs, uint32_t conn_id, uint8_t const *data, uint16_t bytes)
{
    int32_t ret = uh_uwbs_send_ll_data_pkt(uwbs, conn_id, data, bytes);
    UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] conn_id:[0x%x] send dmsg failed:[0x%x]", uwbs->bid, uwbs->bid, conn_id, ret);

    return ret;
}

int32_t uh_sess_id_to_handles(uwbs_t *uwbs, uint32_t id, uint32_t *handles)
{
    UH_ASSERT(handles != NULL, "handles is NULL");

    int32_t ret = uh_uwbs_sess_id_to_handles(uwbs, id, handles);
    UH_ASSERT(ret != -1, "uwbs:[%p] not found", (void *)uwbs);

    return ret;
}

int32_t uh_sess_handle_to_id(uwbs_t *uwbs, uint32_t handle, uint32_t *id)
{
    UH_ASSERT(id != NULL, "id is NULL");

    int32_t ret = uh_uwbs_sess_handle_to_id(uwbs, handle, id);
    UH_ASSERT(ret != -1, "uwbs:[%p] not found", (void *)uwbs);

    return ret;
}

uint32_t uh_easy_loop(void)
{
    return uh_kick_bus();
}
