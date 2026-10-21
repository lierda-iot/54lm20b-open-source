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

#include "uci_depack.h"
#include "depack_helper.h"

static int32_t uci_extract_caps_info(uint8_t const *src, uint16_t len, uci_dev_caps_t *caps_info)
{
    memset(caps_info, 0x00, sizeof(uci_dev_caps_t));

    uint8_t const *data = src;

    caps_info->num = *src;
    src += sizeof(caps_info->num);

    // according to UCI 4.x, the maximum number of capability parameters is 42 (41 standard parameters + 1 Vendor specific parameter)
    if (caps_info->num > 42)
    {
        return STATUS_PKT_NOT_EXPECTED;
    }

    for (int32_t i = 0; i < caps_info->num; i++)
    {
        uint8_t tag = *src;
        src += sizeof(tag);

        uint8_t length = *src;
        src += sizeof(length);

        switch (tag)
        {
        case DEV_CAPS_MAX_DATA_MESSAGE_SIZE:
            caps_info->max_msg_size = uint16_decode_le(src);
        break;

        case DEV_CAPS_MAX_DATA_PACKET_PAYLOAD_SIZE:
            caps_info->max_pkt_size = uint16_decode_le(src);
        break;

        case DEV_CAPS_FIRA_PHY_VERSION_RANGE:
            caps_info->phy_ver_range[0] = (uint16_t)((src[0] << 8) | src[1]);
            caps_info->phy_ver_range[1] = (uint16_t)((src[2] << 8) | src[3]);
        break;

        case DEV_CAPS_FIRA_MAC_VERSION_RANGE:
            caps_info->mac_ver_range[0] = (uint16_t)((src[0] << 8) | src[1]);
            caps_info->mac_ver_range[1] = (uint16_t)((src[2] << 8) | src[3]);
        break;

        case DEV_CAPS_DEVICE_TYPES:
            caps_info->dev_types = *src;
        break;

        case DEV_CAPS_DEVICE_ROLES:
            caps_info->dev_roles = uint16_decode_le(src);
        break;

        case DEV_CAPS_RANGING_ROUND_USAGE:
            caps_info->rr_usage = uint16_decode_le(src);
        break;

        case DEV_CAPS_STS_CONFIG:
            caps_info->sts_cfg = *src;
        break;

        case DEV_CAPS_MULTI_NODE_MODE:
            caps_info->multi_node_mode = *src;
        break;

        case DEV_CAPS_RANGING_TIME_STRUCT:
            caps_info->rng_time_struct = *src;
        break;

        case DEV_CAPS_SCHEDULE_MODE:
            caps_info->sche_mode = *src;
        break;

        case DEV_CAPS_HOPPING_MODE:
            caps_info->hop_mode = *src;
        break;

        case DEV_CAPS_BLOCK_STRIDING:
            caps_info->block_striding = *src;
        break;

        case DEV_CAPS_UWB_INITIATION_TIME:
            caps_info->uwb_init_time = *src;
        break;

        case DEV_CAPS_CHANNELS:
            caps_info->channels = *src;
        break;

        case DEV_CAPS_RFRAME_CONFIG:
            caps_info->rframe_cfg = *src;
        break;

        case DEV_CAPS_CC_CONSTRAINT_LENGTH:
            caps_info->cc_cstrs_len = *src;
        break;

        case DEV_CAPS_BPRF_PARAMETER_SETS:
            caps_info->bprf_param_sets = *src;
        break;

        case DEV_CAPS_HPRF_PARAMETER_SETS:
            memcpy(caps_info->hprf_param_sets, src, sizeof(caps_info->hprf_param_sets));
        break;

        case DEV_CAPS_AOA_SUPPORT:
            caps_info->aoa_supt = *src;
        break;

        case DEV_CAPS_EXTENDED_MAC_ADDRESS:
            caps_info->ext_mac_addr = *src;
        break;

        case DEV_CAPS_SUSPEND_RANGING_SUPPORT:
            caps_info->susp_rng_supt = *src;
        break;

        case DEV_CAPS_SESSION_KEY_LENGTH:
            caps_info->sess_key_len = *src;
        break;

        case DEV_CAPS_DT_ANCHOR_MAX_ACTIVE_RR:
            caps_info->dt_anch_max_active_rr = *src;
        break;

        case DEV_CAPS_DT_TAG_MAX_ACTIVE_RR:
            caps_info->dt_tag_max_active_rr = *src;
        break;

        case DEV_CAPS_DT_TAG_BLOCK_SKIPPING:
            caps_info->dt_tag_block_skipping = *src;
        break;

        case DEV_CAPS_PSDU_LENGTH_SUPPORT:
            caps_info->psdu_len_supt = *src;
        break;

        case DEV_CAPS_LL_CAPABILITY_PARAM:
          caps_info->ll_caps = uint16_decode_le(src);
        break;

        case DEV_CAPS_BYPASS_LOGICAL_LINK_MODE_SUPPORT:
          caps_info->bypass_llm = *src;
        break;

        case DEV_CAPS_MIN_SLOT_DURATION_SUPPORT:
            caps_info->min_slot_dur = uint16_decode_le(src);
        break;

        case DEV_CAPS_FIRA_LL_VERSION:
            caps_info->fira_ll_ver = *src;
        break;

        case DEV_CAPS_CCC_SLOT_BITMASK:
            caps_info->ccc_slot_bitmask = *src;
        break;

        case DEV_CAPS_CCC_SYNC_CODE_INDEX_BITMASK:
            caps_info->ccc_ci_bitmask = uint32_decode_le(src);
        break;

        case DEV_CAPS_CCC_HOPPING_CONFIG_BITMASK:
            caps_info->ccc_hop_cfg_bitmask = *src;
        break;

        case DEV_CAPS_CCC_CHANNEL_BITMASK:
            caps_info->ccc_channel_bitmask = *src;
        break;

        case DEV_CAPS_CCC_SUPPORTED_PROTOCOL_VERSION:
            caps_info->ccc_supt_prot_ver_items = length / sizeof(uint16_t);
            caps_info->ccc_supt_prot_ver = (const uint8_t (*)[2])src;
        break;

        case DEV_CAPS_CCC_SUPPORTED_UWB_CONFIG_ID:
            caps_info->ccc_supt_cfg_id_items = length / sizeof(uint16_t);
            caps_info->ccc_supt_cfg_id = (const uint8_t (*)[2])src;
        break;

        case DEV_CAPS_CCC_SUPPORTED_PULSESHAPE_COMBO:
            caps_info->ccc_supt_ps_combo_items = length / sizeof(uint8_t);
            caps_info->ccc_supt_ps_combo = src;
        break;

        case DEV_CAPS_CCC_MINIMUM_RAN_MULTIPLIER:
            caps_info->ccc_min_ran_mult = *src;
        break;

        case DEV_CAPS_ALIRO_SUPPORTED_MAC_MODES:
            caps_info->aliro_supt_mac_modes = *src;
        break;

        case DEV_CAPS_ALIRO_SUPPORTED_PROTOCOL_VERSION:
            caps_info->aliro_supt_prot_ver_items = length / sizeof(uint16_t);
            caps_info->aliro_supt_prot_ver = (const uint8_t (*)[2])src;
        break;

        case DEV_CAPS_VENDOR_SUPPORTES_MAX_SESSION_NUMBER:
            caps_info->vendor_supt_max_sess_num = *src;
        break;

        default:
            return STATUS_PKT_NOT_EXPECTED;
        break;
        }

        src += length;
    }

    if ((src - data) == len)
    {
        return STATUS_OK;
    }
    else
    {
        return STATUS_PKT_NOT_EXPECTED;
    }
}

static uint8_t resp_for_handle_only_stat(uint8_t const *data4, uint16_t len)
{
    if (len != 1)
    {
        return STATUS_PKT_NOT_EXPECTED;
    }

    return (*data4);
}

static uint8_t resp_for_handle_set_cfg(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4 + 1;
    uint8_t const *end = data4 + len;
    uint16_t delta = 0;

    if (len < 1)
    {
        return STATUS_PKT_NOT_EXPECTED;
    }

    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_set_params_t *set = &resp->set_params;

    set->num = *pld;
    pld += sizeof(set->num);

    uint8_t const *begin = pld;

    set->params = (uci_param_stat_t *)((uintptr_t *)&set->params + 1);
    for (int32_t i = 0; i < set->num; i++)
    {
        uci_param_stat_t *param = (uci_param_stat_t *)(&set->params[i]);

        param->tag = *pld;
        pld += 1; // wire config-id is 1 byte; do NOT use sizeof(param->tag) (uint16_t) or the pointer overshoots by 1

        param->status = *pld;
        pld += sizeof(param->status);

        if (delta == 0)
        {
            delta = pld - begin;
        }
        if ((pld + delta) > end)
        {
            break;
        }
    }

    if (pld != end)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return *data4;
    }
}

static uint8_t resp_dev_reset_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_get_dev_info_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4 + 1;
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    uint16_t vil_offset = offsetof(uci_dev_info_t, vnd_info_len);
    if (len < (vil_offset + 1))
    {
        return STATUS_PKT_NOT_EXPECTED;
    }

    memcpy(&resp->dev_info, pld, vil_offset + 1);
    pld += vil_offset;

    resp->dev_info.vnd_info = pld;

    return *data4;
}

static uint8_t resp_get_caps_info_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    int32_t rstatus = uci_extract_caps_info(data4 + 1, len - 1, &resp->caps_info);
    if (rstatus == STATUS_PKT_NOT_EXPECTED)
    {
        return rstatus;
    }
    else
    {
        return *data4;
    }
}

static uint8_t resp_set_core_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    return resp_for_handle_set_cfg(data4, len, resp);
}

static uint8_t resp_get_core_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_get_params_t *get = &resp->get_params;

    get->num = *(data4 + 1);
    get->len = len - 2;
    get->tlvs = data4 + 2;

    return *data4;
}

static uint8_t resp_query_uwbs_ts_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_uwbs_ts_t *uwbs_ts = &resp->uwbs_ts;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_uwbs_ts_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        uwbs_ts->timestamp = uint64_decode_le(pld);
    }

    return *data4;
}

static uint8_t resp_sess_init_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_sess_init_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        resp->sess_init.handle = uint32_decode_le(pld);
    }

    return (*data4);
}

static uint8_t resp_sess_deinit_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_set_app_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    return resp_for_handle_set_cfg(data4, len, resp);
}

static uint8_t resp_get_app_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_get_params_t *get = &resp->get_params;

    get->num = *(data4 + 1);
    get->len = len - 2;
    get->tlvs = data4 + 2;

    return *data4;
}

static uint8_t resp_sess_get_count_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_sess_count_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        resp->sess_count.count = *pld;
    }

    return *data4;
}

static uint8_t resp_sess_get_state_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_sess_state_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        resp->sess_stat.state = *pld;
    }

    return *data4;
}

static uint8_t resp_sess_upd_cntlr_mcast_list_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4 + 1;
    uint8_t const *end = data4 + len;
    uint16_t delta = 0;

    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_sess_mcast_t *mcast = &resp->mcast;

    mcast->num = *pld;
    pld += sizeof(mcast->num);

    uint8_t const *begin = pld;

    mcast->cntrlees = (uci_mcast_stat_t *)((uintptr_t *)&mcast->cntrlees + 1);
    for (int32_t i = 0; i < mcast->num; i++)
    {
        uci_mcast_stat_t *controlee = (uci_mcast_stat_t *)(mcast->cntrlees + i);

        memcpy(controlee->mac, pld, sizeof(controlee->mac));
        pld += sizeof(controlee->mac);

        controlee->status = *pld;
        pld += sizeof(controlee->status);

        // to avoid damaging the stack by incorrect \ref mcast->num
        if (delta == 0)
        {
            delta = pld - begin;
        }
        if ((pld + delta) > end)
        {
            break;
        }
    }

    if (pld != end)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return *data4;
    }
}

static uint8_t resp_sess_upd_dt_anch_rr_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4 + 1;
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_sess_dt_anch_rr_t *dt_anch_rr = &resp->dt_anch_rr;

    dt_anch_rr->no_of_rr = *pld;
    pld += sizeof(dt_anch_rr->no_of_rr);

    dt_anch_rr->indexes = pld;
    pld += dt_anch_rr->no_of_rr;

    if (pld != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return *data4;
    }
}

static uint8_t resp_sess_upd_dt_tag_rr_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4 + 1;
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_sess_dt_tag_rr_t *dt_tag_rr = &resp->dt_tag_rr;

    dt_tag_rr->no_of_rr = *pld;
    pld += sizeof(dt_tag_rr->no_of_rr);

    dt_tag_rr->indexes = pld;
    pld += dt_tag_rr->no_of_rr;

    if (pld != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return *data4;
    }
}

static uint8_t uci_sess_q_dsize_in_rng_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4;
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_sess_q_rng_dsize_t *dsize = &resp->rng_dsize;

    dsize->conn_id = uint32_decode_le(pld);
    pld += sizeof(dsize->conn_id);

    dsize->status = *pld;
    pld += sizeof(dsize->status);

    dsize->size = uint16_decode_le(pld);
    pld += sizeof(dsize->size);

    if (pld != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t uci_sess_set_hus_cntlr_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t uci_sess_set_hus_cntrlee_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t uci_sess_dtpcm_cfg_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_sess_start_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_sess_stop_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_sess_get_rng_count_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_sess_rng_cnt_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        resp->rng_cnt.count = uint32_decode_le(pld);
    }

    return *data4;
}

static uint8_t resp_sess_ll_crt_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        if ((len - 1) != sizeof(uci_sess_crt_ll_t))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        uint8_t const *pld = data4 + 1;
        resp->crt_ll.conn_id = uint32_decode_le(pld);
    }

    return *data4;
}

static uint8_t resp_sess_ll_cls_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_sess_ll_get_param_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uint8_t const *pld = data4;
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    uci_sess_ll_param_t *ll_param = &resp->ll_param;

    ll_param->status = *pld;
    pld += sizeof(ll_param->status);

    ll_param->ctrl_field = uint16_decode_le(pld);
    pld += sizeof(ll_param->ctrl_field);

    ll_param->max_ll_sdu = uint16_decode_le(pld);
    pld += sizeof(ll_param->max_ll_sdu);

    ll_param->max_ll_pdu = uint16_decode_le(pld);
    pld += sizeof(ll_param->max_ll_pdu);

    ll_param->tx_win = *pld;
    pld += sizeof(ll_param->tx_win);

    ll_param->rx_win = *pld;
    pld += sizeof(ll_param->rx_win);

    ll_param->max_rep_cnt = *pld;
    pld += sizeof(ll_param->max_rep_cnt);

    ll_param->link_to = *pld;
    pld += sizeof(ll_param->link_to);

    ll_param->port = *pld;
    pld += sizeof(ll_param->port);

    if (pld != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t resp_user_defined_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) len;

    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;
    resp->vend_set.code = *(data4 + 1);

    return *data4;
}

static uint8_t resp_debug_get_bl_ver_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (len != sizeof(resp->bl_ver))
    {
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        memcpy(&resp->bl_ver, data4, len);
    }

    return STATUS_OK;
}

static uint8_t resp_debug_get_app_ver_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (len != sizeof(resp->app_ver))
    {
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        resp->app_ver.major = data4[2];
        resp->app_ver.mid = data4[1];
        resp->app_ver.minor = data4[0];
        resp->app_ver.rev = data4[3];
    }

    return STATUS_OK;
}

static uint8_t resp_flash_open_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_reboot_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_shelf_mode_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_flash_write_nvm_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static uint8_t resp_flash_read_nvm_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    uci_uwbs_resp_t *resp = (uci_uwbs_resp_t *)_resp;

    if (*data4 == STATUS_OK)
    {
        uint8_t nvm_len = *(data4 + 1);

        if ((len - 1) != (sizeof(nvm_len) + nvm_len))
        {
            return STATUS_PKT_NOT_EXPECTED;
        }

        resp->nvm.len = nvm_len;
        resp->nvm.data = data4 + 2;
    }

    return *data4;
}

static uint8_t resp_set_rf_switcher_handle(uint8_t const *data4, uint16_t len, void *_resp)
{
    (void) _resp;

    return resp_for_handle_only_stat(data4, len);
}

static const uci_depack_handle_map_t resp_core_handle_map[] = {
    {OID_CORE_DEVICE_RESET,         resp_dev_reset_handle},
    {OID_CORE_GET_DEVICE_INFO,      resp_get_dev_info_handle},
    {OID_CORE_GET_CAPS_INFO,        resp_get_caps_info_handle},
    {OID_CORE_SET_CONFIG,           resp_set_core_cfg_handle},
    {OID_CORE_GET_CONFIG,           resp_get_core_cfg_handle},
    {OID_CORE_QUERY_UWBS_TIMESTAMP, resp_query_uwbs_ts_handle},
};

static const uci_depack_handle_map_t resp_sess_cfg_handle_map[] = {
    {OID_SESSION_INIT,              resp_sess_init_handle},
    {OID_SESSION_DEINIT,            resp_sess_deinit_handle},
    {OID_SESSION_SET_APP_CONFIG,    resp_set_app_cfg_handle},
    {OID_SESSION_GET_APP_CONFIG,    resp_get_app_cfg_handle},
    {OID_SESSION_GET_COUNT,         resp_sess_get_count_handle},
    {OID_SESSION_GET_STATE,         resp_sess_get_state_handle},
    {OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST,
                                    resp_sess_upd_cntlr_mcast_list_handle},
    {OID_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS,
                                    resp_sess_upd_dt_anch_rr_handle},
    {OID_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS,
                                    resp_sess_upd_dt_tag_rr_handle},
    {OID_SESSION_QUERY_DATA_SIZE_IN_RANGING,
                                    uci_sess_q_dsize_in_rng_handle},
    {OID_SESSION_SET_HUS_CONTROLLER_CONFIG,
                                    uci_sess_set_hus_cntlr_cfg_handle},
    {OID_SESSION_SET_HUS_CONTROLEE_CONFIG,
                                    uci_sess_set_hus_cntrlee_cfg_handle},
    {OID_SESSION_DTPCM_CONFIG,      uci_sess_dtpcm_cfg_handle},
};

static uci_depack_handle_map_t resp_sess_ctrl_handle_map[] = {
    {OID_SESSION_START,             resp_sess_start_handle},
    {OID_SESSION_STOP,              resp_sess_stop_handle},
    {OID_SESSION_GET_RANGING_COUNT, resp_sess_get_rng_count_handle},
    {OID_LOGICAL_LINK_CREATE,       resp_sess_ll_crt_handle},
    {OID_LOGICAL_LINK_CLOSE,        resp_sess_ll_cls_handle},
    {OID_LOGICAL_LINK_GET_PARAM,    resp_sess_ll_get_param_handle},
};

static uci_depack_handle_map_t resp_vend_handle_map[] = {
    {OID_VENDOR_USER_DEFINED_DATA,  resp_user_defined_handle},
    {OID_VENDOR_DEBUG_GET_BL_VER,   resp_debug_get_bl_ver_handle},
    {OID_VENDOR_DEBUG_GET_APP_VER,  resp_debug_get_app_ver_handle},
    {OID_VENDOR_DEBUG_FLASH_OPEN,   resp_flash_open_handle},
    {OID_VENDOR_REBOOT,             resp_reboot_handle},
    {OID_VENDOR_SHELF_MODE,         resp_shelf_mode_handle},
    {OID_VENDOR_DEBUG_WRITE_NVM,    resp_flash_write_nvm_handle},
    {OID_VENDOR_DEBUG_READ_NVM,     resp_flash_read_nvm_handle},
    {OID_VENDOR_SET_RF_SWITCHER,    resp_set_rf_switcher_handle},
};

uint8_t uci_depack_resp_msg(uint8_t const *data, uint16_t len, uci_uwbs_resp_t *resp)
{
    uint8_t gid = CTRL_PKT_GID(data[0]);
    uint8_t oid = CTRL_PKT_OID(data[1]);
    uint16_t pld_len = PKT_PLD_LEN(data[2], data[3]);

    if (pld_len + PKT_HDR_LEN != len)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld_len + PKT_HDR_LEN);
        return STATUS_PKT_NOT_EXPECTED;
    }

    uci_depack_handle_t handle = NULL;

    if (gid == GID_CORE)
    {
        handle = uci_find_depack_handle(resp_core_handle_map, ARRAY_SIZE(resp_core_handle_map), oid);
    }
    else if (gid == GID_SESSION_CFG)
    {
        handle = uci_find_depack_handle(resp_sess_cfg_handle_map, ARRAY_SIZE(resp_sess_cfg_handle_map), oid);
    }
    else if (gid == GID_SESSION_CTRL)
    {
        handle = uci_find_depack_handle(resp_sess_ctrl_handle_map, ARRAY_SIZE(resp_sess_ctrl_handle_map), oid);
    }
    else if (gid == GID_VENDOR)
    {
        handle = uci_find_depack_handle(resp_vend_handle_map, ARRAY_SIZE(resp_vend_handle_map), oid);
    }

    if (handle == NULL)
    {
        UH_TRACE2("no func to handle response:[0x%x:0x%x]\r\n", gid, oid);
        return STATUS_PKT_KEY_UNKNOWN;
    }

    return handle(&data[4], pld_len, (void *)resp);
}
