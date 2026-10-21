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

#include "pack_sess_cfg.h"

static void int64_to_bit_stream(int64_t *in, uint8_t *bits, uint8_t items, uint8_t *out)
{
    uint32_t bit_pos = 0;

    for (int32_t i = 0; i < items; i++)
    {
        uint8_t v[8];
        int64_encode_le(in[i], (uint8_t *)&v);

        bool v_dirty[8];
        memset(v_dirty, 0x00, sizeof(v_dirty));

        for (int32_t j = 0; j < bits[i]; j++)
        {
            uint8_t v_idx = j / 8;

            // this is an in-complete byte and you don't want to touch the dirty data
            uint8_t l_bits = bits[i] - j;
            if (!v_dirty[v_idx] && (l_bits < 8))
            {
                v[v_idx] <<= 8 - l_bits;
            }

            if (v[v_idx] & 0x80)
            {
                uint8_t o_idx = bit_pos / 8;
                uint8_t bit_idx = bit_pos % 8;
                out[o_idx] |= 1 << (7 - bit_idx);
            }

            v_dirty[v_idx] = true;

            v[v_idx] <<= 1;
            bit_pos++;
        }
    }
}

uint16_t uci_sess_dev_type(uci_dev_type_e type, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DEVICE_TYPE, 1, (uint8_t[]){(uint8_t)type}, out, n);
}

uint16_t uci_sess_rr_usage(uci_rr_usage_e usage, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RANGING_ROUND_USAGE, 1, (uint8_t[]){(uint8_t)usage}, out, n);
}

uint16_t uci_sess_sts_cfg(uci_sts_cfg_e sts, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_STS_CONFIG, 1, (uint8_t[]){(uint8_t)sts}, out, n);
}

uint16_t uci_sess_multi_node_mode(uci_multi_node_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_MULTI_NODE_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_ch_num(uci_channel_e channel, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_CHANNEL_NUMBER, 1, (uint8_t[]){(uint8_t)channel}, out, n);
}

uint16_t uci_sess_no_of_cntrlee(uint8_t cntrlee, uint8_t *out, uint16_t n)
{
    UH_ASSERT((cntrlee >= 1) && (cntrlee <= 8), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_NUMBER_OF_CONTROLEES, 1, (uint8_t[]){cntrlee}, out, n);
}

uint16_t uci_sess_dev_mac_addr(uint8_t const *addr, uint8_t len, uint8_t *out, uint16_t n)
{
    UH_ASSERT((len == 2) || (len == 8), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_DEVICE_MAC_ADDRESS, len, addr, out, n);
}

uint16_t uci_sess_dst_mac_addr(uint8_t const *addr, uint8_t len, uint8_t *out, uint16_t n)
{
    UH_ASSERT(len % 2 == 0, "Invalid parameter");
    UH_ASSERT((len >= 2) && (len <= 16), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_DST_MAC_ADDRESS, len, addr, out, n);
}

uint16_t uci_sess_slot_duration(uint16_t rstu, uint8_t *out, uint16_t n)
{
    UH_ASSERT(rstu > 0, "Invalid parameter");

    uint8_t in_le[2];
    uint16_encode_le(rstu, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_SLOT_DURATION, 2, in_le, out, n);
}

uint16_t uci_sess_rng_duration(uint32_t ms, uint8_t *out, uint16_t n)
{
    UH_ASSERT(ms > 0, "Invalid parameter");

    uint8_t in_le[4];
    uint32_encode_le(ms, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_RANGING_DURATION, 4, in_le, out, n);
}

uint16_t uci_sess_sts_idx(uint32_t index, uint8_t *out, uint16_t n)
{
    uint8_t in_le[4];
    uint32_encode_le(index, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_STS_INDEX, 4, in_le, out, n);
}

uint16_t uci_sess_fcs_type(uci_fcs_type_e type, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_MAC_FCS_TYPE, 1, (uint8_t[]){(uint8_t)type}, out, n);
}

uint16_t uci_sess_rr_control(uint8_t control, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RANGING_ROUND_CONTROL, 1, &control, out, n);
}

uint16_t uci_sess_aoa_result_req(uci_aoa_req_e req, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_AOA_RESULT_REQ, 1, (uint8_t[]){(uint8_t)req}, out, n);
}

uint16_t uci_sess_info_ntf_cfg(uci_sess_info_ntf_cfg_e ntf, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SESSION_INFO_NTF_CONFIG, 1, (uint8_t[]){(uint8_t)ntf}, out, n);
}

uint16_t uci_sess_near_prox_cfg(uint16_t near, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(near, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_NEAR_PROXIMITY_CONFIG, 2, in_le, out, n);
}

uint16_t uci_sess_far_prox_cfg(uint16_t far, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(far, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_FAR_PROXIMITY_CONFIG, 2, in_le, out, n);
}

uint16_t uci_sess_dev_role(uci_dev_role_e role, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DEVICE_ROLE, 1, (uint8_t[]){(uint8_t)role}, out, n);
}

uint16_t uci_sess_rframe_cfg(uci_rframe_type_e rframe, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RFRAME_CONFIG, 1, (uint8_t[]){(uint8_t)rframe}, out, n);
}

uint16_t uci_sess_rssi_rptg(uci_ops_sw_e ops, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RSSI_REPORTING, 1, (uint8_t[]){(uint8_t)ops}, out, n);
}

uint16_t uci_sess_pa_ci(uci_pa_ci_e ci, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_PREAMBLE_CODE_INDEX, 1, (uint8_t[]){(uint8_t)ci}, out, n);
}

uint16_t uci_sess_sfd_id(uci_sfd_id_e id, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SFD_ID, 1, (uint8_t[]){(uint8_t)id}, out, n);
}

uint16_t uci_sess_psdu_dr(uci_psdu_dr_e rate, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_PSDU_DATA_RATE, 1, (uint8_t[]){(uint8_t)rate}, out, n);
}

uint16_t uci_sess_pa_dur(uci_pa_dur_e dura, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_PREAMBLE_DURATION, 1, (uint8_t[]){(uint8_t)dura}, out, n);
}

uint16_t uci_sess_link_layer_mode(uci_ll_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_LINK_LAYER_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_data_rept_count(uint8_t rept, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DATA_REPETITION_COUNT, 1, &rept, out, n);
}

uint16_t uci_sess_rng_time_struct(uci_rng_time_stru_e stru, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RANGING_TIME_STRUCT, 1, (uint8_t[]){(uint8_t)stru}, out, n);
}

uint16_t uci_sess_slots_per_rr(uint8_t slots, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SLOTS_PER_RR, 1, &slots, out, n);
}

uint16_t uci_sess_aoa_bound_cfg(float az_lower, float az_upper, float elev_lower, float elev_upper, uint8_t *out, uint16_t n)
{
    UH_ASSERT((az_lower >= -180) && (az_upper <= 180) && (az_upper > az_lower), "Invalid parameter");
    UH_ASSERT((elev_lower >= -90) && (elev_upper <= 90) && (elev_upper > elev_lower), "Invalid parameter");

    int16_t az_l = float_to_q9_7(az_lower);
    int16_t az_u = float_to_q9_7(az_upper);
    int16_t elev_l = float_to_q9_7(elev_lower);
    int16_t elev_u = float_to_q9_7(elev_upper);

    uint8_t in_le[8];

    int16_encode_le(az_l, &in_le[0]);
    int16_encode_le(az_u, &in_le[2]);
    int16_encode_le(elev_l, &in_le[4]);
    int16_encode_le(elev_u, &in_le[6]);

    return uci_pack_tlv((uint16_t)UCI_APP_AOA_BOUND_CONFIG, 8, in_le, out, n);
}

uint16_t uci_sess_prf_mode(uci_prf_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_PRF_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_cap_size_range(uint8_t max, uint8_t min, uint8_t *out, uint16_t n)
{
    UH_ASSERT((max > 0) && (min > 0) && (max > min), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_CAP_SIZE_RANGE, 2, (uint8_t[]){max, min}, out, n);
}

uint16_t uci_sess_tx_jit_win_size(uint8_t j_win, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_TX_JITTER_WINDOW_SIZE, 1, &j_win, out, n);
}

uint16_t uci_sess_sche_mode(uci_sche_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SCHEDULE_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_key_rot(uci_ops_sw_e rotation, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_KEY_ROTATION, 1, (uint8_t[]){(uint8_t)rotation}, out, n);
}

uint16_t uci_sess_key_rot_rate(uint8_t rate, uint8_t *out, uint16_t n)
{
    UH_ASSERT(rate <= 15, "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_KEY_ROTATION_RATE, 1, &rate, out, n);
}

uint16_t uci_sess_sess_priority(uint8_t priority, uint8_t *out, uint16_t n)
{
    UH_ASSERT((priority >= 1) && (priority <= 100), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_SESSION_PRIORITY, 1, &priority, out, n);
}

uint16_t uci_sess_mac_add_mode(uci_mac_addr_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_MAC_ADDRESS_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_vend_id(uint8_t const id[2], uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_VENDOR_ID, 2, id, out, n);
}

uint16_t uci_sess_static_sts_iv(uint8_t const iv[6], uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_STATIC_STS_IV, 6, &iv[0], out, n);
}

uint16_t uci_sess_no_of_sts_segs(uci_sts_segs_e segs, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_NUMBER_OF_STS_SEGMENTS, 1, (uint8_t[]){(uint8_t)segs}, out, n);
}

uint16_t uci_sess_max_rr_retry(uint16_t times, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(times, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_MAX_RR_RETRY, 2, in_le, out, n);
}

uint16_t uci_sess_uwb_init_time(uint64_t time, uint8_t *out, uint16_t n)
{
    uint8_t in_le[8];
    uint64_encode_le(time, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_UWB_INITIATION_TIME, 8, in_le, out, n);
}

uint16_t uci_sess_hop_mode(uci_hop_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_HOPPING_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uint16_t uci_sess_block_stride_len(uint8_t length, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_BLOCK_STRIDE_LENGTH, 1, &length, out, n);
}

uint16_t uci_sess_result_rpt_cfg(uint8_t config, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RESULT_REPORT_CONFIG, 1, &config, out, n);
}

uint16_t uci_sess_inband_term_attemp_count(uint8_t count, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT, 1, &count, out, n);
}

uint16_t uci_sess_sub_sess_id(uint32_t id, uint8_t *out, uint16_t n)
{
    uint8_t in_le[4];
    uint32_encode_le(id, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_SUB_SESSION_ID, 4, in_le, out, n);
}

uint16_t uci_sess_bprf_phr_dr(uci_bprf_phr_dr_e rate, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_BPRF_PHR_DATA_RATE, 1, (uint8_t[]){(uint8_t)rate}, out, n);
}

uint16_t uci_sess_max_no_of_meas(uint16_t meas, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(meas, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_MAX_NUMBER_OF_MEASUREMENTS, 2, in_le, out, n);
}

uint16_t uci_sess_ul_tdoa_tx_intvl(uint32_t interval, uint8_t *out, uint16_t n)
{
    uint8_t in_le[4];
    uint32_encode_le(interval, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_UL_TDOA_TX_INTERVAL, 4, in_le, out, n);
}

uint16_t uci_sess_ul_tdoa_rand_win(uint32_t window, uint8_t *out, uint16_t n)
{
    uint8_t in_le[4];
    uint32_encode_le(window, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_UL_TDOA_RANDOM_WINDOW, 4, in_le, out, n);
}

uint16_t uci_sess_sts_len(uci_sts_length_e length, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_STS_LENGTH, 1, (uint8_t[]){(uint8_t)length}, out, n);
}

uint16_t uci_sess_suspend_rrs(uci_ops_sw_e ops, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SUSPEND_RANGING_ROUNDS, 1, (uint8_t[]){(uint8_t)ops}, out, n);
}

uint16_t uci_sess_ul_tdoa_ntf_rpt_cfg(uint8_t interval, uint8_t blinks, uint8_t events, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_UL_TDOA_NTF_REPORT_CONFIG, 3, (uint8_t[]){interval, blinks, events}, out, n);
}

uint16_t uci_sess_ul_tdoa_dev_id(uci_ut_dev_id_len_e len, const uint8_t id[8], uint8_t *out, uint16_t n)
{
    if (len != UT_ID_ABSENCE)
    {
        UH_ASSERT(id != NULL, "Invalid parameter");
    }

    uint8_t buf[9] = {(uint8_t)len};
    memcpy(&buf[1], id, (uint8_t)len);

    uint8_t plen;
    if (len == UT_ID_64_BIT)
    {
        plen = 9;
    }
    else
    {
        plen = 1 + 2 * (uint8_t)len;
    }

    return uci_pack_tlv((uint16_t)UCI_APP_UL_TDOA_DEVICE_ID, plen, buf, out, n);
}

uint16_t uci_sess_ul_tdoa_tx_ts(uci_ut_tx_ts_e tts, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_UL_TDOA_TX_TIMESTAMP, 1, (uint8_t[]){(uint8_t)tts}, out, n);
}

uint16_t uci_sess_min_frames_per_rr(uint8_t min, uint8_t *out, uint16_t n)
{
    UH_ASSERT((min >= 1) && (min <= 15), "Invalid parameter");

    return uci_pack_tlv((uint16_t)UCI_APP_MIN_FRAMES_PER_RR, 1, &min, out, n);
}

uint16_t uci_sess_mtu_size(uint16_t mtu, uint8_t *out, uint16_t n)
{
    UH_ASSERT(mtu > 0, "Invalid parameter");

    uint8_t in_le[2];
    uint16_encode_le(mtu, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_MTU_SIZE, 2, in_le, out, n);
}

uint16_t uci_sess_inter_frame_intvl(uint8_t interval, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_INTER_FRAME_INTERVAL, 1, &interval, out, n);
}

uint16_t uci_sess_dl_tdoa_rng_method(uci_dt_rng_meth_e meth, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_RANGING_METHOD, 1, (uint8_t[]){(uint8_t)meth}, out, n);
}

uint16_t uci_sess_dl_tdoa_tx_ts_conf(uint8_t cfg, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_TX_TIMESTAMP_CONF, 1, &cfg, out, n);
}

uint16_t uci_sess_dl_tdoa_hop_count(uci_ops_sw_e inc, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_HOP_COUNT, 1, (uint8_t[]){(uint8_t)inc}, out, n);
}

uint16_t uci_sess_dl_tdoa_anch_cfo(uci_ops_sw_e inc, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_ANCHOR_CFO, 1, (uint8_t[]){(uint8_t)inc}, out, n);
}

uint16_t uci_sess_dl_tdoa_anch_loca(uci_dt_anch_loca_v1_t *loca, uint8_t *out, uint16_t n)
{
    uint8_t in_le[14];
    uint8_t plen;

    memset(in_le, 0x00, sizeof(in_le));

    if (loca->type == COORD_V1_NONE)
    {
        in_le[0] = 0x00;
        plen = 1;
    }
    else
    {
        in_le[0] = ((uint8_t)loca->type << 1) | (1 << 0);
    }

    if (loca->type == COORD_V1_WGS84)
    {
        UH_ASSERT((loca->u.wgs84.lat >= -90) && (loca->u.wgs84.lat <= 90), "Invalid parameter");
        UH_ASSERT((loca->u.wgs84.lon >= -180) && (loca->u.wgs84.lon <= 180), "Invalid parameter");
        UH_ASSERT((loca->u.wgs84.alt >= MIN_Q9_21) && (loca->u.wgs84.alt <= MAX_Q9_21), "Invalid parameter");

        int64_t wgs84[] = {
            double_to_q9_24(loca->u.wgs84.lat),
            double_to_q9_24(loca->u.wgs84.lon),
            float_to_q9_21(loca->u.wgs84.alt)
        };
        uint8_t bits[] = {33, 33, 30};
        int64_to_bit_stream(wgs84, bits, 3, &in_le[1]);

        plen = 13;
    }
    else
    {
        UH_ASSERT((loca->u.rel.x >= MIN_Q28_0) && (loca->u.rel.x <= MAX_Q28_0), "Invalid parameter");
        UH_ASSERT((loca->u.rel.y >= MIN_Q28_0) && (loca->u.rel.y < MAX_Q28_0), "Invalid parameter");
        UH_ASSERT((loca->u.rel.z >= MIN_Q24_0) && (loca->u.rel.z < MAX_Q24_0), "Invalid parameter");

        int64_t rel[] = {
            int32_to_q_28_0(loca->u.rel.x),
            int32_to_q_28_0(loca->u.rel.y),
            int32_to_q_24_0(loca->u.rel.z)
        };
        uint8_t bits[] = {28, 28, 24};
        int64_to_bit_stream(rel, bits, 3, &in_le[1]);

        plen = 11;
    }

    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_ANCHOR_LOCATION, plen, in_le, out, n);
}

uint16_t uci_sess_dl_tdoa_tx_active_rrs(uci_ops_sw_e present, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_TX_ACTIVE_RANGING_ROUNDS, 1, (uint8_t[]){(uint8_t)present}, out, n);
}

uint16_t uci_sess_dl_tdoa_block_skipping(uint8_t skip, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_BLOCK_SKIPPING, 1, &skip, out, n);
}

uint16_t uci_sess_dl_tdoa_time_ref_anch(uci_ops_sw_e ops, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_TIME_REFERENCE_ANCHOR, 1, (uint8_t[]){(uint8_t)ops}, out, n);
}

uint16_t uci_sess_sess_key(uint8_t key_len, uint8_t const *key, uint8_t *out, uint16_t n)
{
    UH_ASSERT((key_len == 16) || (key_len == 32), "Invalid parameter");
    return uci_pack_tlv((uint16_t)UCI_APP_SESSION_KEY, key_len, key, out, n);
}

uint16_t uci_sess_sub_sess_key(uint8_t key_len, uint8_t const *key, uint8_t *out, uint16_t n)
{
    UH_ASSERT((key_len == 16) || (key_len == 32), "Invalid parameter");
    return uci_pack_tlv((uint16_t)UCI_APP_SUB_SESSION_KEY, key_len, key, out, n);
}

uint16_t uci_sess_data_xfer_stat_ntf_conf(uci_ops_sw_e ops, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG, 1, (uint8_t[]){(uint8_t)ops}, out, n);
}

uint16_t uci_sess_time_base(uci_sess_ref_tb_e tb, uint32_t handle, uint32_t offset, uint8_t *out, uint16_t n)
{
    uint8_t in_le[9];

    in_le[0] = (uint8_t)tb;
    uint32_encode_le(handle, &in_le[1]);
    uint32_encode_le(offset, &in_le[5]);

    return uci_pack_tlv((uint16_t)UCI_APP_SESSION_TIME_BASE, 9, in_le, out, n);
}

uint16_t uci_sess_dl_tdoa_resp_tof(uci_ops_sw_e inc, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_RESPONDER_TOF, 1, (uint8_t[]){(uint8_t)inc}, out, n);
}

uint16_t uci_sess_secure_rng_nefa_level(uci_sec_nefa_level_e level, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SECURE_RANGING_NEFA_LEVEL, 1, (uint8_t[]){(uint8_t)level}, out, n);
}

uint16_t uci_sess_secure_rng_csw_len(uint8_t length, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_SECURE_RANGING_CSW_LENGTH, 1, &length, out, n);
}

uint16_t uci_sess_app_data_endp(uci_sess_data_endp_e ep, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_APPLICATION_DATA_ENDPOINT, 1, (uint8_t[]){(uint8_t)ep}, out, n);
}

uint16_t uci_sess_owr_aoa_meas_ntf_period(uci_aoa_meas_ntf_prd_e period, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_OWR_AOA_MEASUREMENT_NTF_PERIOD, 1, (uint8_t[]){(uint8_t)period}, out, n);
}

uint16_t uci_sess_dl_tdoa_anch_loca_v2(uci_dt_anch_loca_v2_t *loca, uint8_t *out, uint16_t n)
{
    uint8_t in_le[20];
    uint8_t plen;

    memset(in_le, 0x00, sizeof(in_le));

    if (loca->type == COORD_V2_NONE)
    {
        in_le[0] = 0x00;
        plen = 1;
    }
    else
    {
       in_le[0] = ((uint8_t)loca->type << 1) | (1 << 0);
    }

    if ((loca->type == COORD_V2_WGS84) || (loca->type ==  COORD_V2_WGS84_Z))
    {
        UH_ASSERT((loca->u.wgs84.lat >= -90) && (loca->u.wgs84.lat <= 90), "Invalid parameter");
        UH_ASSERT((loca->u.wgs84.lon >= -180) && (loca->u.wgs84.lon <= 180), "Invalid parameter");
        UH_ASSERT((loca->u.wgs84.alt >= MIN_Q9_21) && (loca->u.wgs84.alt <= MAX_Q9_21), "Invalid parameter");

        int64_t wgs84[] = {
            double_to_q9_24(loca->u.wgs84.lat),
            double_to_q9_24(loca->u.wgs84.lon),
            float_to_q9_21(loca->u.wgs84.alt)
        };
        uint8_t bits[] = {33, 33, 30};
        int64_to_bit_stream(wgs84, bits, 3, &in_le[1]);

        plen = 13;
    }
    else
    {
        UH_ASSERT((loca->u.rel.x >= MIN_Q28_0) && (loca->u.rel.x <= MAX_Q28_0), "Invalid parameter");
        UH_ASSERT((loca->u.rel.y >= MIN_Q28_0) && (loca->u.rel.y < MAX_Q28_0), "Invalid parameter");
        UH_ASSERT((loca->u.rel.z >= MIN_Q24_0) && (loca->u.rel.z < MAX_Q24_0), "Invalid parameter");

        int64_t rel[] = {
            int32_to_q_28_0(loca->u.rel.x),
            int32_to_q_28_0(loca->u.rel.y),
            int32_to_q_24_0(loca->u.rel.z)
        };
        uint8_t bits[] = {28, 28, 24};
        int64_to_bit_stream(rel, bits, 3, &in_le[1]);

        plen = 11;
    }

    if (loca->type == COORD_V2_WGS84_Z)
    {
        UH_ASSERT((loca->u.wgs84_z.floor >= MIN_Q10_4) && (loca->u.wgs84_z.floor <= MAX_Q10_4), "Invalid parameter");
        UH_ASSERT((loca->u.wgs84_z.abv_floor >= MIN_Q12_12) && (loca->u.wgs84_z.abv_floor <= MAX_Q12_12), "Invalid parameter");

        int64_t z_element[] = {
            float_to_q10_4(loca->u.wgs84_z.floor),
            loca->u.wgs84_z.move,
            float_to_q12_12(loca->u.wgs84_z.abv_floor),
            loca->u.wgs84_z.abv_floor_fom
        };
        uint8_t bits[] = {14, 2, 24, 8};

        int64_to_bit_stream(z_element, bits, 4, &in_le[13]);
        plen = 19;
    }
    else if (loca->type !=  COORD_V2_REL)
    {
        UH_ASSERT((loca->u.rel_z.floor >= MIN_Q10_4) && (loca->u.rel_z.floor <= MAX_Q10_4), "Invalid parameter");
        UH_ASSERT((loca->u.rel_z.abv_floor >= MIN_Q12_12) && (loca->u.rel_z.abv_floor <= MAX_Q12_12), "Invalid parameter");

        int64_t z_element[] = {
            float_to_q10_4(loca->u.rel_z.floor),
            loca->u.rel_z.move,
            float_to_q12_12(loca->u.rel_z.abv_floor),
            loca->u.rel_z.abv_floor_fom
        };
        uint8_t bits[] = {14, 2, 24, 8};

        int64_to_bit_stream(z_element, bits, 4, &in_le[11]);
        plen = 17;
    }

    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_ANCHOR_LOCATION_V2, plen, in_le, out, n);
}

uint16_t uci_sess_dl_tdoa_meas_ntf_v2(uci_dt_meas_ntf_v_e ver, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_MEASUREMENT_NTF_V2, 1, (uint8_t[]){(uint8_t)ver}, out, n);
}

uint16_t uci_sess_dl_tdoa_rrs_per_block(uint8_t rrs, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_RRS_PER_BLOCK, 1, &rrs, out, n);
}

uint16_t uci_sess_dl_tdoa_supercluster_id(uint8_t id, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_DL_TDOA_SUPERCLUSTER_ID, 1, &id, out, n);
}

uint16_t uci_sess_ccc_hop_mode_key(uint32_t key, uint8_t *out, uint16_t n)
{
    uint8_t in_le[4];
    uint32_encode_le(key, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_CCC_HOP_MODE_KEY, 4, in_le, out, n);
}

uint16_t uci_sess_ccc_resp_slot_idx(uint8_t index, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_CCC_RESPONDER_SLOT_INDEX, 1, &index, out, n);
}

uint16_t uci_sess_ccc_rng_proto_ver(uint16_t ver, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(ver, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_CCC_RANGING_PROTOCOL_VER, 2, in_le, out, n);
}

uint16_t uci_sess_ccc_uwb_cfg_id(uint16_t id, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(id, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_CCC_UWB_CONFIG_ID, 2, in_le, out, n);
}

uint16_t uci_sess_ccc_ps_combo(uci_ccc_ps_combo_e combo, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_CCC_PULSESHAPE_COMBO, 1, (uint8_t[]){(uint8_t)combo}, out, n);
}

uint16_t uci_sess_ccc_ursk_ttl(uint16_t ttl, uint8_t *out, uint16_t n)
{
    uint8_t in_le[2];
    uint16_encode_le(ttl, in_le);

    return uci_pack_tlv((uint16_t)UCI_APP_CCC_URSK_TTL, 2, in_le, out, n);
}

uint16_t uci_sess_ccc_resp_part_cfg(uint8_t config, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_CCC_RESPONDER_PARTICIPATION_CONFIG, 1, &config, out, n);
}

uint16_t uci_sess_aliro_mac_mode(uint8_t mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_ALIRO_MAC_MODE, 1, &mode, out, n);
}

uint16_t uci_sess_aliro_final_data2_flag(uint8_t flag, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_ALIRO_FINAL_DATA2_FLAG, 1, &flag, out, n);
}

uint16_t uci_sess_filter_cfg(uint8_t enable, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_FILTER_CONFIG, 1, &enable, out, n);
}

uint16_t uci_sess_tx_power_level_cfg(uint8_t level, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_TX_POWER_LEVEL_CONFIG, 1, &level, out, n);
}

uint16_t uci_sess_tx_antenna_mode_cfg(uci_rx_ant_mode_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)UCI_APP_RX_ANTENNA_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uci_msg_pnode_t *uci_sess_init(uint32_t session, uci_sess_type_e type)
{
    uint8_t buffer[sizeof(session) + sizeof(uint8_t)];

    uint32_encode_le(session, buffer);
    buffer[sizeof(session)] = (uint8_t)type;

    return uci_pack_ctrl_pkt(UCI_SESSION_INIT_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_deinit(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_DEINIT_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_set_app_cfg(uint32_t handle, uint8_t const *tlvs, uint8_t num, uint16_t tlen)
{
    UH_ASSERT((tlvs != NULL) && (num > 0) && (tlen >= num), "Invalid parameter");

    uint16_t plen = sizeof(handle) + sizeof(num) + tlen;
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = num;
    memcpy(&buffer[sizeof(handle) + sizeof(num)], tlvs, tlen);

    return uci_pack_ctrl_pkt(UCI_SESSION_SET_APP_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_get_app_cfg(uint32_t handle, uint8_t const *tags, uint8_t num, uint16_t tlen)
{
    UH_ASSERT((tags != NULL) && (num > 0) && (tlen >= num), "Invalid parameter");

    uint16_t plen = sizeof(handle) + sizeof(num) + num;
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = num;
    memcpy(&buffer[sizeof(handle) + sizeof(num)], tags, tlen);

    return uci_pack_ctrl_pkt(UCI_SESSION_GET_APP_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_get_count(void)
{
    return uci_pack_ctrl_pkt(UCI_SESSION_GET_COUNT_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_sess_get_state(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_GET_STATE_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_upd_cntrlr_mcast_list(uint32_t handle, uci_mcast_upd_type_e type, uci_mcast_ctrlee_t const *controlee, uint8_t num)
{
    UH_ASSERT((controlee != NULL) && (num > 0) && (num <= 8), "Invalid parameter");

    uint16_t u_offset = sizeof(handle) + sizeof(uint8_t) + sizeof(num);

    uint16_t plen;
    if (type == ADD_CONTROLEES_WITH_16B_SSK)
    {
        plen = u_offset + (sizeof(controlee->mac) + sizeof(controlee->sub_session) + 16) * num;
    }
    else if (type == ADD_CONTROLEES_WITH_32B_SSK)
    {
        plen = u_offset + (sizeof(controlee->mac) + sizeof(controlee->sub_session) + 32) * num;
    }
    else
    {
        plen = u_offset + (sizeof(controlee->mac) + sizeof(controlee->sub_session)) * num;
    }

    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = (uint8_t)type;
    buffer[sizeof(handle) + sizeof(uint8_t)] = num;

    for (int32_t i = 0; i < num; i++)
    {
        memcpy(&buffer[u_offset], controlee->mac, sizeof(controlee->mac));
        u_offset += sizeof(controlee->mac);

        uint32_encode_le(controlee->sub_session, &buffer[u_offset]);
        u_offset += sizeof(controlee->sub_session);

        if (type == ADD_CONTROLEES_WITH_16B_SSK)
        {
            memcpy(&buffer[u_offset], controlee->ssk, 16);
            u_offset += 16;
        }
        else if (type == ADD_CONTROLEES_WITH_32B_SSK)
        {
            memcpy(&buffer[u_offset], controlee->ssk, 32);
            u_offset += 32;
        }

        controlee++;
    }

    return uci_pack_ctrl_pkt(UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_upd_dt_anch_rrs(uint32_t handle, uci_upd_dt_anch_rr_t *rr, uint8_t num)
{
    UH_ASSERT((rr != NULL) && (num > 0), "Invalid parameter");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = num;

    uint16_t plen = sizeof(handle) + sizeof(num);

    for (int32_t i = 0; i < num; i++)
    {
        UH_ASSERT(plen + (4 + rr->addr_len + rr->no_of_resp) <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

        buffer[plen] = rr[i].round_idx;
        plen += 1;

        buffer[plen] = rr->role;
        plen += 1;

        if (rr->role == 0x01)
        {
            buffer[plen] = rr->no_of_resp;
            plen += 1;

            memcpy(&buffer[plen], rr->mac, rr->addr_len);
            plen += rr->addr_len;

            buffer[plen] = rr->slot_sche;
            plen += 1;

            memcpy(&buffer[plen], rr->slots, rr->no_of_resp);
            plen += rr->no_of_resp;
        }

        rr++;
    }

    return uci_pack_ctrl_pkt(UCI_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_upd_dt_tag_rrs(uint32_t handle, uint8_t const *indexes, uint8_t rounds)
{
    UH_ASSERT((indexes != NULL) && (rounds > 0), "Invalid parameter");

    uint16_t plen = sizeof(handle) + sizeof(rounds) + rounds;
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = rounds;
    memcpy(&buffer[sizeof(handle) + sizeof(rounds)], indexes, rounds);

    return uci_pack_ctrl_pkt(UCI_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_q_dsize_in_rng(uint32_t conn_id)
{
    uint8_t buffer[sizeof(conn_id)];
    uint32_encode_le(conn_id, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_QUERY_DATA_SIZE_IN_RANGING_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_set_hus_cntrlr_cfg(uint32_t handle, uci_hus_cntrlr_cfg_t const *phases, uint8_t num)
{
    UH_ASSERT((phases != NULL) && (num > 0), "Invalid parameter");

    uint16_t u_offset = sizeof(handle) + sizeof(num);

    uint16_t plen = u_offset + num * sizeof(uci_hus_cntrlr_cfg_t);
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = num;

    for (int32_t i = 0; i < num; i++)
    {
        uint32_encode_le(phases->sess, &buffer[u_offset]);
        u_offset += sizeof(phases->sess);

        uint16_encode_le(phases->start_slot_idx, &buffer[u_offset]);
        u_offset += sizeof(phases->start_slot_idx);

        uint16_encode_le(phases->end_slot_idx, &buffer[u_offset]);
        u_offset += sizeof(phases->end_slot_idx);

        buffer[u_offset] = phases->msg_ctrl;
        u_offset += sizeof(phases->msg_ctrl);

        if ((phases->msg_ctrl & 0x01) == 0x00)
        {
            memcpy(&buffer[u_offset], phases->mac, 2);
            u_offset += 2;
        }
        else
        {
            memcpy(&buffer[u_offset], phases->mac, 8);
            u_offset += 8;
        }

        phases++;
    }

    return uci_pack_ctrl_pkt(UCI_SESSION_SET_HUS_CONTROLLER_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_set_hus_cntrlee_cfg(uint32_t handle, uint32_t const *handles, uint8_t num)
{
    UH_ASSERT((handles != NULL) && (num > 0), "Invalid parameter");

    uint16_t u_offset = sizeof(handle) + sizeof(num);

    uint16_t plen = u_offset + num * sizeof(uint32_t);
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = num;

    for (int32_t i = 0; i < num; i++)
    {
        uint32_encode_le(*handles, &buffer[u_offset]);
        u_offset += sizeof(uint32_t);

        handles++;
    }

    return uci_pack_ctrl_pkt(UCI_SESSION_SET_HUS_CONTROLEE_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_sess_dtpcm_cfg(uint32_t handle, bool rept, bool ext_addr,
    uci_dtpcm_bitmap_e bitmap, uci_dtpcm_dtpml_t const *dtpml, uint8_t num)
{
    UH_ASSERT((dtpml != NULL) && (num > 0), "Invalid parameter");

    uint8_t addr_len = ext_addr ? 8 : 2;

    uint8_t bitmap_len;
    if (bitmap != DTPCM_BITMAP_SLOTS_NONE)
    {
        bitmap_len = 1 << (uint8_t)bitmap;
    }
    else
    {
        bitmap_len = 0;
    }

    uint16_t u_offset = sizeof(handle) + 3;
    uint16_t plen = u_offset + num * (addr_len + bitmap_len + 1);
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    buffer[sizeof(handle)] = rept;
    buffer[sizeof(handle) + 1] = ext_addr | ((uint8_t)bitmap << 1);
    buffer[sizeof(handle) + 2] = num;

    for (int32_t i = 0; i < num; i++)
    {
        memcpy(&buffer[u_offset], dtpml->mac, addr_len);
        u_offset += addr_len;

        if (bitmap != DTPCM_BITMAP_SLOTS_NONE)
        {
            memcpy(&buffer[u_offset], dtpml->bitmap, bitmap_len);
            u_offset += bitmap_len;
        }

        buffer[u_offset] = dtpml->stop;
        u_offset += sizeof(dtpml->stop);

        dtpml++;
    }

    return uci_pack_ctrl_pkt(UCI_SESSION_DTPCM_CONFIG_CMD, buffer, plen);
}
