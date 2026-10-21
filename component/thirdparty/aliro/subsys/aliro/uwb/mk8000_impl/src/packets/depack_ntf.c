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

static int64_t bit_stream_to_int64(uint8_t const *data, int32_t offset, int32_t bits)
{
    uint64_t v = 0;

    for (int32_t i = 0; i < bits; i += 8)
    {
        int32_t bit_idx = offset + i;
        int32_t byte_idx = bit_idx / 8;
        uint8_t shift = bit_idx % 8;

        uint8_t d;

        // strip the irrelevant part while we reach the last bits of this Q data
        if (bits < (i + 8))
        {
            if (i != 0)
            {
                d = data[byte_idx] >> (8 - (bits - i));
            }
            else
            {
                d = data[byte_idx] & ((1 << bits) - 1);
            }
        }
        else if (shift != 0)
        {
            // combine and get a complete 8-bits data
            d = data[byte_idx] << shift;
            d |= data[byte_idx + 1] >> (8 - shift);
        }
        else
        {
            d = data[byte_idx];
        }

        v |= (uint64_t)d << i;
    }

    // sign extension
    bool sign = v & (1ULL << (bits - 1));
    if (sign)
    {
        v |= ~0ULL << bits;
    }

    return (int64_t)v;
}

static void bit_stream_to_coord_wgs84(uci_coord_wgs84_t *wgs84, uint8_t const *data)
{
    int64_t u_lat = bit_stream_to_int64(data, 0, 33);
    wgs84->lat = q9_24_to_double(u_lat);

    int64_t u_lon = bit_stream_to_int64(data, 33, 33);
    wgs84->lon = q9_24_to_double(u_lon);

    int32_t u_alt = (int32_t)bit_stream_to_int64(data, 66, 30);
    wgs84->alt = q9_21_to_float(u_alt);
}

static void bit_stream_to_coord_wgs84_z(uci_coord_wgs84_z_t *wgs84_z, uint8_t const *data)
{
    bit_stream_to_coord_wgs84((uci_coord_wgs84_t *)wgs84_z, data);

    int16_t u_floor = (int16_t)bit_stream_to_int64(data, 96, 14);
    if (u_floor == -8192)
    {
        wgs84_z->floor = NAN;
    }
    else if (u_floor == -8191)
    {
        wgs84_z->floor = -INFINITY;
    }
    else if (u_floor == 8191)
    {
        wgs84_z->floor = INFINITY;
    }
    else
    {
        wgs84_z->floor = q10_4_to_float(u_floor);
    }

    wgs84_z->move = (uint8_t)bit_stream_to_int64(data, 110, 2) & 0x03;

    int32_t u_abv_floor = (int32_t)bit_stream_to_int64(data, 112, 24);
    if (u_abv_floor == -8388608)
    {
        wgs84_z->abv_floor = NAN;
    }
    else if (u_abv_floor == -8388607)
    {
        wgs84_z->abv_floor = -INFINITY;
    }
    else if (u_abv_floor == 8388607)
    {
        wgs84_z->abv_floor = INFINITY;
    }
    else
    {
        wgs84_z->abv_floor = q12_12_to_float(u_abv_floor);
    }

    wgs84_z->abv_floor_fom = (uint8_t)bit_stream_to_int64(data, 136, 8);
}

static void bit_stream_to_coord_rel(uci_coord_rel_t *rel, uint8_t const *data)
{
    int32_t u_x = (int32_t)bit_stream_to_int64(data, 0, 28);
    rel->x = q28_0_to_int32(u_x);

    int32_t u_y = (int32_t)bit_stream_to_int64(data, 28, 28);
    rel->y = q28_0_to_int32(u_y);

    int32_t u_z = (int32_t)bit_stream_to_int64(data, 56, 24);
    rel->z = q24_0_to_int32(u_z);
}

static void bit_stream_to_coord_rel_z(uci_coord_rel_z_t *rel_z, uint8_t const *data)
{
    bit_stream_to_coord_rel((uci_coord_rel_t *)rel_z, data);

    int16_t u_floor = (int16_t)bit_stream_to_int64(data, 80, 14);
    if (u_floor == -8192)
    {
        rel_z->floor = NAN;
    }
    else if (u_floor == -8191)
    {
        rel_z->floor = -INFINITY;
    }
    else if (u_floor == 8191)
    {
        rel_z->floor = INFINITY;
    }
    else
    {
        rel_z->floor = q10_4_to_float(u_floor);
    }

    rel_z->move = (uint8_t)bit_stream_to_int64(data, 94, 2) & 0x03;

    int32_t u_abv_floor = (int32_t)bit_stream_to_int64(data, 96, 24);
    if (u_abv_floor == -8388608)
    {
        rel_z->abv_floor = NAN;
    }
    else if (u_abv_floor == -8388607)
    {
        rel_z->abv_floor = -INFINITY;
    }
    else if (u_abv_floor == 8388607)
    {
        rel_z->abv_floor = INFINITY;
    }
    else
    {
        rel_z->abv_floor = q12_12_to_float(u_abv_floor);
    }

    rel_z->abv_floor_fom = (uint8_t)bit_stream_to_int64(data, 120, 8);
}

static uint8_t ntf_core_dev_stat_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    (void) len;

    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;

    uci_dev_stat_ntf_t *dev_stat = &ntf->dev_stat;
    dev_stat->state = *data4;

    return STATUS_OK;
}

static uint8_t ntf_core_ger_err_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    (void) len;

    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;

    uci_stat_e status = (uci_stat_e)*data4;

    uci_ger_err_ntf_t *ger_err = &ntf->ger_err;
    ger_err->status = status;

    return STATUS_OK;
}

static uint8_t ntf_sess_stat_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_stat_ntf_t *sess_stat = &ntf->sess_stat;

    sess_stat->handle = uint32_decode_le(src);
    src += sizeof(sess_stat->handle);

    sess_stat->state = *src;
    src += sizeof(sess_stat->state);

    sess_stat->code = *src;
    src += sizeof(sess_stat->code);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_sess_upd_cntrlr_mcast_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uint8_t const *end = data4 + len;

    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_mcast_ntf_t *mcast = &ntf->mcast;

    mcast->handle = uint32_decode_le(src);
    src += sizeof(mcast->handle);

    mcast->num = *src;
    src += sizeof(mcast->num);

    mcast->cntrlees = (uci_mcast_stat_t *)((uintptr_t *)&mcast->cntrlees + 1);

    for (int32_t i = 0; i < mcast->num; i++)
    {
        uci_mcast_stat_t *cntrlee = (uci_mcast_stat_t *)(mcast->cntrlees + i);

        memcpy(cntrlee->mac, src, sizeof(cntrlee->mac));
        src += sizeof(cntrlee->mac);

        cntrlee->status = *src;
        src += sizeof(cntrlee->status);

        if (src > end)
        {
            break;
        }
    }

    if (src != end)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_sess_dtpcm_cfg_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_dtpcm_ntf_t *dtpcm_cfg = &ntf->dtpcm_cfg;

    dtpcm_cfg->handle = uint32_decode_le(src);
    src += sizeof(dtpcm_cfg->handle);

    dtpcm_cfg->status = *src;
    src += sizeof(dtpcm_cfg->status);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return dtpcm_cfg->status;
    }
}

static uint8_t ntf_sess_info_extract_ul_tdoa(uint8_t addr_len, uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t dump[8];
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct ul_tdoa *ul_tdoa = (struct ul_tdoa *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        if (addr_len == 2)
        {
            memset(&ul_tdoa->mac[2], 0x00, 6);
        }
        memcpy(ul_tdoa->mac, src, addr_len);
        src += addr_len;

        ul_tdoa->status = *src;
        src += sizeof(ul_tdoa->status);

        uint8_t msg_ctrl;
        msg_ctrl = *src;
        src += sizeof(msg_ctrl);

        ul_tdoa->frame = *src;
        src += sizeof(ul_tdoa->frame);

        ul_tdoa->nlos = *src;
        src += sizeof(ul_tdoa->nlos);

        int16_t q97_angle = int16_decode_le(src);
        ul_tdoa->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        ul_tdoa->azi_fom = *src;
        src += sizeof(ul_tdoa->azi_fom);

        q97_angle = int16_decode_le(src);
        ul_tdoa->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        ul_tdoa->elev_fom = *src;
        src += sizeof(ul_tdoa->elev_fom);

        ul_tdoa->frame_num = uint32_decode_le(src);
        src += sizeof(ul_tdoa->frame_num);

        if ((msg_ctrl & 0x30) == 0x00)
        {
            memcpy(dump, src, 5);
            dump[5] = 0;
            dump[6] = 0;
            dump[7] = 0;

            ul_tdoa->rx_ts = uint64_decode_le(dump);
            src += 5 * sizeof(uint8_t);
        }
        else
        {
            ul_tdoa->rx_ts = uint64_decode_le(src);
            src += sizeof(ul_tdoa->rx_ts);
        }

        ul_tdoa->dev_id_len = 1 << (msg_ctrl & 0x03);
        if (ul_tdoa->dev_id_len != 0x00)
        {
            ul_tdoa->dev_id = (uint8_t const *)src;
            src += ul_tdoa->dev_id_len;
        }

        uint8_t tx_ts_ctrl = msg_ctrl & 0x0C;
        if (tx_ts_ctrl == 0x01)
        {
            memcpy(dump, src, 5);
            dump[5] = 0;
            dump[6] = 0;
            dump[7] = 0;

            ul_tdoa->tx_ts = uint64_decode_le(dump);
            src += 5 * sizeof(uint8_t);
        }
        else if (tx_ts_ctrl == 0x02)
        {
            ul_tdoa->tx_ts = uint64_decode_le(src);
            src += sizeof(ul_tdoa->tx_ts);
        }

        ul_tdoa++;

        // to avoid damaging the stack by incorrect \ref meas_num
        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_twr(uint8_t addr_len, uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct twr *twr = (struct twr *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        if (addr_len == 2)
        {
            memset(&twr->mac[2], 0x00, 6);
        }
        memcpy(twr->mac, src, addr_len);
        src += addr_len;

        twr->status = *src;
        src += sizeof(twr->status);

        twr->nlos = *src;
        src += sizeof(twr->nlos);

        twr->dist = int16_decode_le(src);
        src += sizeof(twr->dist);

        int16_t q97_angle = int16_decode_le(src);
        twr->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        twr->azi_fom = *src;
        src += sizeof(twr->azi_fom);

        q97_angle = int16_decode_le(src);
        twr->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        twr->elev_fom = *src;
        src += sizeof(twr->elev_fom);

        q97_angle = int16_decode_le(src);
        twr->dst_azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        twr->dst_azi_fom = *src;
        src += sizeof(twr->dst_azi_fom);

        q97_angle = int16_decode_le(src);
        twr->dst_elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        twr->dst_elev_fom = *src;
        src += sizeof(twr->dst_elev_fom);

        twr->slot_idx = *src;
        src += sizeof(twr->slot_idx);

        twr->rssi = *src * -0.5;
        src += sizeof(uint8_t);

        src += (13 - addr_len);    // RFU

        twr++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_dl_tdoa_v1(uint8_t addr_len, uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t dump[8];
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct dl_tdoa_v1 *dl_tdoa_v1 = (struct dl_tdoa_v1 *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        if (addr_len == 2)
        {
            memset(&dl_tdoa_v1->mac[2], 0x00, 6);
        }
        memcpy(dl_tdoa_v1->mac, src, addr_len);
        src += addr_len;

        dl_tdoa_v1->status = *src;
        src += sizeof(dl_tdoa_v1->status);

        dl_tdoa_v1->msg_type = *src;
        src += sizeof(dl_tdoa_v1->msg_type);

        uint16_t msg_ctrl = uint16_decode_le(src);
        src += sizeof(msg_ctrl);

        dl_tdoa_v1->block_idx = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v1->block_idx);

        dl_tdoa_v1->round_idx = *src;
        src += sizeof(dl_tdoa_v1->round_idx);

        dl_tdoa_v1->nlos = *src;
        src += sizeof(dl_tdoa_v1->nlos);

        int16_t q97_angle = int16_decode_le(src);
        dl_tdoa_v1->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        dl_tdoa_v1->azi_fom = *src;
        src += sizeof(dl_tdoa_v1->azi_fom);

        q97_angle = int16_decode_le(src);
        dl_tdoa_v1->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        dl_tdoa_v1->elev_fom = *src;
        src += sizeof(dl_tdoa_v1->elev_fom);

        dl_tdoa_v1->rssi = *src * -0.5;
        src += sizeof(uint8_t);

        if ((msg_ctrl & 0x0006) == 0x00)
        {
            memcpy(dump, src, 5);
            dump[5] = 0;
            dump[6] = 0;
            dump[7] = 0;

            dl_tdoa_v1->tx_ts = uint64_decode_le(dump);
            src += 5 * sizeof(uint8_t);
        }
        else
        {
            dl_tdoa_v1->rx_ts = uint64_decode_le(src);
            src += sizeof(dl_tdoa_v1->tx_ts);
        }

        if ((msg_ctrl & 0x0018) == 0x00)
        {
            memcpy(dump, src, 5);
            dump[5] = 0;
            dump[6] = 0;
            dump[7] = 0;

            dl_tdoa_v1->rx_ts = uint64_decode_le(dump);
            src += 5 * sizeof(uint8_t);
        }
        else
        {
            dl_tdoa_v1->rx_ts = uint64_decode_le(src);
            src += sizeof(dl_tdoa_v1->rx_ts);
        }

        dl_tdoa_v1->anch_cfo = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v1->anch_cfo);

        dl_tdoa_v1->cfo = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v1->cfo);

        dl_tdoa_v1->init_reply_time = uint32_decode_le(src);
        src += sizeof(dl_tdoa_v1->init_reply_time);

        dl_tdoa_v1->resp_reply_time = uint32_decode_le(src);
        src += sizeof(dl_tdoa_v1->resp_reply_time);

        dl_tdoa_v1->init_resp_tof = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v1->init_resp_tof);

        if ((msg_ctrl & 0x0060) == 0x00)
        {
            dl_tdoa_v1->anch_loca.type = COORD_V1_NONE;
        }
        else if ((msg_ctrl & 0x0060) == 0x20)
        {
            dl_tdoa_v1->anch_loca.type = COORD_V1_WGS84;

            bit_stream_to_coord_wgs84(&dl_tdoa_v1->anch_loca.u.wgs84, src);
            src += 12 * sizeof(uint8_t);
        }
        else
        {
            dl_tdoa_v1->anch_loca.type = COORD_V1_REL;

            bit_stream_to_coord_rel(&dl_tdoa_v1->anch_loca.u.rel, src);
            src += 10 * sizeof(uint8_t);
        }

        dl_tdoa_v1->active_rr_num = (msg_ctrl >> 7) & 0x0F;
        dl_tdoa_v1->active_rr = (uint8_t const *)src;
        src += dl_tdoa_v1->active_rr_num;

        dl_tdoa_v1++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_aoa(uint8_t addr_len, uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct aoa *aoa = (struct aoa *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        if (addr_len == 2)
        {
            memset(&aoa->mac[2], 0x00, 6);
        }
        memcpy(aoa->mac, src, addr_len);
        src += addr_len;

        aoa->status = *src;
        src += sizeof(aoa->status);

        aoa->nlos = *src;
        src += sizeof(aoa->nlos);

        aoa->frame_seq = *src;
        src += sizeof(aoa->frame_seq);

        aoa->block_idx = uint16_decode_le(src);
        src += sizeof(aoa->block_idx);

        int16_t q97_angle = int16_decode_le(src);
        aoa->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        aoa->azi_fom = *src;
        src += sizeof(aoa->azi_fom);

        q97_angle = int16_decode_le(src);
        aoa->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        aoa->elev_fom = *src;
        src += sizeof(aoa->elev_fom);

        aoa++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_ccc_cntrlr(uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct ccc_cntrlr *ccc_cntrlr = (struct ccc_cntrlr *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        ccc_cntrlr->status = *src;
        src += sizeof(ccc_cntrlr->status);

        ccc_cntrlr->slot_idx = *src;
        src += sizeof(ccc_cntrlr->slot_idx);

        ccc_cntrlr->rr_idx = uint16_decode_le(src);
        src += sizeof(ccc_cntrlr->rr_idx);

        ccc_cntrlr->sts_idx = uint32_decode_le(src);
        src += sizeof(ccc_cntrlr->sts_idx);

        src += 12 * sizeof(uint8_t);    // RFU

        ccc_cntrlr++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_ccc_cntrlee(uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct ccc_cntrlee *ccc_cntrlee = (struct ccc_cntrlee *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        ccc_cntrlee->status = *src;
        src += sizeof(ccc_cntrlee->status);

        ccc_cntrlee->slot_idx = *src;
        src += sizeof(ccc_cntrlee->slot_idx);

        ccc_cntrlee->rr_idx = uint16_decode_le(src);
        src += sizeof(ccc_cntrlee->rr_idx);

        ccc_cntrlee->sts_idx = uint32_decode_le(src);
        src += sizeof(ccc_cntrlee->sts_idx);

        ccc_cntrlee->dist = uint16_decode_le(src);
        src += sizeof(ccc_cntrlee->dist);

        ccc_cntrlee->anch_fom = *src;
        src += sizeof(ccc_cntrlee->anch_fom);

        ccc_cntrlee->init_fom = *src;
        src += sizeof(ccc_cntrlee->init_fom);

        src += 12 * sizeof(uint8_t);    // RFU

        ccc_cntrlee++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_dl_tdoa_v2(uint8_t addr_len, uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t dump[8];
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct dl_tdoa_v2 *dl_tdoa_v2 = (struct dl_tdoa_v2 *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        dl_tdoa_v2->meas_size = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v2->meas_size);

        if (addr_len == 2)
        {
            memset(&dl_tdoa_v2->mac[2], 0x00, 6);
        }
        memcpy(dl_tdoa_v2->mac, src, addr_len);
        src += addr_len;

        dl_tdoa_v2->status = *src;
        src += sizeof(dl_tdoa_v2->status);

        dl_tdoa_v2->msg_type = *src;
        src += sizeof(dl_tdoa_v2->msg_type);

        dl_tdoa_v2->block_idx = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v2->block_idx);

        dl_tdoa_v2->round_idx = *src;
        src += sizeof(dl_tdoa_v2->round_idx);

        dl_tdoa_v2->nlos = *src;
        src += sizeof(dl_tdoa_v2->nlos);

        int16_t q97_angle = int16_decode_le(src);
        dl_tdoa_v2->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        dl_tdoa_v2->azi_fom = *src;
        src += sizeof(dl_tdoa_v2->azi_fom);

        q97_angle = int16_decode_le(src);
        dl_tdoa_v2->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        dl_tdoa_v2->elev_fom = *src;
        src += sizeof(dl_tdoa_v2->elev_fom);

        dl_tdoa_v2->rssi = *src * -0.5;
        src += sizeof(uint8_t);

        dl_tdoa_v2->anch_cfo = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v2->anch_cfo);

        dl_tdoa_v2->cfo = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v2->cfo);

        dl_tdoa_v2->init_reply_time = uint32_decode_le(src);
        src += sizeof(dl_tdoa_v2->init_reply_time);

        dl_tdoa_v2->resp_reply_time = uint32_decode_le(src);
        src += sizeof(dl_tdoa_v2->resp_reply_time);

        dl_tdoa_v2->init_resp_tof = uint16_decode_le(src);
        src += sizeof(dl_tdoa_v2->init_resp_tof);

        uint8_t rx_ts_len = *src;
        src += sizeof(rx_ts_len);

        memset(dump, 0x00, sizeof(dump));
        if (rx_ts_len <= 8)
        {
            memcpy(dump, src, rx_ts_len);
            if (rx_ts_len <= 4)
            {
                dl_tdoa_v2->rx_ts = uint32_decode_le(dump);
            }
            else
            {
                dl_tdoa_v2->rx_ts = uint64_decode_le(dump);
            }
        }
        else
        {
            UH_ASSERT(0, "unexpected addressing rx_ts_len:[%d]", rx_ts_len);
        }
        src += rx_ts_len;

        dl_tdoa_v2->msg_ctrl = uint32_decode_le(src);
        src += sizeof(dl_tdoa_v2->msg_ctrl);

        uint8_t tx_ts_len = *src;
        src += sizeof(tx_ts_len);

        memset(dump, 0x00, sizeof(dump));
        if (tx_ts_len <= 8)
        {
            memcpy(dump, src, tx_ts_len);
            if (tx_ts_len <= 4)
            {
                dl_tdoa_v2->tx_ts = uint32_decode_le(dump);
            }
            else
            {
                dl_tdoa_v2->tx_ts = uint64_decode_le(dump);
            }
        }
        else
        {
            UH_ASSERT(0, "unexpected addressing tx_ts_len:[%d]", tx_ts_len);
        }
        src += tx_ts_len;

        if ((dl_tdoa_v2->msg_ctrl & 0x02) == 0x00)
        {
            dl_tdoa_v2->active_rr_num = 0;
            dl_tdoa_v2->active_rr = NULL;
        }
        else
        {
            dl_tdoa_v2->active_rr_num = *src;
            src += sizeof(dl_tdoa_v2->active_rr_num);

            dl_tdoa_v2->active_rr = (uint8_t const *)src;
            src += dl_tdoa_v2->active_rr_num;
        }

        uci_dt_anch_loca_v2_t *anch_loca = &dl_tdoa_v2->anch_loca;
        if ((dl_tdoa_v2->msg_ctrl & 0x04) == 0x00)
        {
            anch_loca->type = COORD_V2_NONE;
        }
        else
        {
            uint8_t anch_loca_len = *src;
            src += sizeof(anch_loca_len);

            anch_loca->type = *src;
            src += sizeof(anch_loca->type);

            if (anch_loca->type == COORD_V2_WGS84)
            {
                bit_stream_to_coord_wgs84(&anch_loca->u.wgs84, src);
            }
            else if (anch_loca->type == COORD_V2_WGS84_Z)
            {
                bit_stream_to_coord_wgs84_z(&anch_loca->u.wgs84_z, src);
            }
            else if (anch_loca->type == COORD_V2_REL)
            {
                bit_stream_to_coord_rel(&anch_loca->u.rel, src);
            }
            else
            {
                bit_stream_to_coord_rel_z(&anch_loca->u.rel_z, src);
            }
            src += anch_loca_len - sizeof(anch_loca_len);
        }

        dl_tdoa_v2->supercluster_id = *src;
        src += sizeof(dl_tdoa_v2->supercluster_id);

        dl_tdoa_v2++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_aliro_cntrlr(uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct aliro_cntrlr *aliro_cntrlr = (struct aliro_cntrlr *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        aliro_cntrlr->status = *src;
        src += sizeof(aliro_cntrlr->status);

        aliro_cntrlr->slot_idx = *src;
        src += sizeof(aliro_cntrlr->slot_idx);

        aliro_cntrlr->rr_idx = uint16_decode_le(src);
        src += sizeof(aliro_cntrlr->rr_idx);

        aliro_cntrlr->sts_idx = uint32_decode_le(src);
        src += sizeof(aliro_cntrlr->sts_idx);

        aliro_cntrlr->active_rr = *src;
        src += sizeof(aliro_cntrlr->active_rr);

        aliro_cntrlr++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_aliro_cntrlee(uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct aliro_cntrlee *aliro_cntrlee = (struct aliro_cntrlee *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        aliro_cntrlee->status = *src;
        src += sizeof(aliro_cntrlee->status);

        aliro_cntrlee->slot_idx = *src;
        src += sizeof(aliro_cntrlee->slot_idx);

        aliro_cntrlee->rr_idx = uint16_decode_le(src);
        src += sizeof(aliro_cntrlee->rr_idx);

        aliro_cntrlee->sts_idx = uint32_decode_le(src);
        src += sizeof(aliro_cntrlee->sts_idx);

        aliro_cntrlee->dist = uint16_decode_le(src);
        src += sizeof(aliro_cntrlee->dist);

        aliro_cntrlee->anch_fom = *src;
        src += sizeof(aliro_cntrlee->anch_fom);

        aliro_cntrlee->init_fom = *src;
        src += sizeof(aliro_cntrlee->init_fom);

        aliro_cntrlee->active_rr = *src;
        src += sizeof(aliro_cntrlee->active_rr);

        aliro_cntrlee->azi = 0;
        aliro_cntrlee->azi_fom = 0;
        aliro_cntrlee->elev = 0;
        aliro_cntrlee->elev_fom = 0;

        aliro_cntrlee++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_extract_ven_aliro_cntrlee(uint8_t meas_num, uint8_t const *data, uint8_t const *end, uci_meas_t *meas)
{
    uint8_t const *src = data;
    uint16_t delta = 0;

    struct aliro_cntrlee *aliro_cntrlee = (struct aliro_cntrlee *)meas;

    for (int32_t i = 0; i < meas_num; i++)
    {
        aliro_cntrlee->status = *src;
        src += sizeof(aliro_cntrlee->status);

        aliro_cntrlee->slot_idx = *src;
        src += sizeof(aliro_cntrlee->slot_idx);

        aliro_cntrlee->rr_idx = uint16_decode_le(src);
        src += sizeof(aliro_cntrlee->rr_idx);

        aliro_cntrlee->sts_idx = uint32_decode_le(src);
        src += sizeof(aliro_cntrlee->sts_idx);

        aliro_cntrlee->dist = uint16_decode_le(src);
        src += sizeof(aliro_cntrlee->dist);

        aliro_cntrlee->anch_fom = *src;
        src += sizeof(aliro_cntrlee->anch_fom);

        aliro_cntrlee->init_fom = *src;
        src += sizeof(aliro_cntrlee->init_fom);

        aliro_cntrlee->active_rr = *src;
        src += sizeof(aliro_cntrlee->active_rr);

        int16_t q97_angle = int16_decode_le(src);
        aliro_cntrlee->azi = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        aliro_cntrlee->azi_fom = *src;
        src += sizeof(aliro_cntrlee->azi_fom);

        q97_angle = int16_decode_le(src);
        aliro_cntrlee->elev = q9_7_to_float(q97_angle);
        src += sizeof(q97_angle);

        aliro_cntrlee->elev_fom = *src;
        src += sizeof(aliro_cntrlee->elev_fom);

        aliro_cntrlee++;

        if (delta == 0)
        {
            delta = src - data;
        }
        if ((src + delta) > end)
        {
            break;
        }
    }

    return (src - data);
}

static uint8_t ntf_sess_info_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;

    uint8_t const *src = data4;
    uint8_t const *end = data4 + len;
    uci_sess_info_ntf_t *sess_info = &ntf->sess_info;

    sess_info->seq_num = uint32_decode_le(src);
    src += sizeof(sess_info->seq_num);

    sess_info->handle = uint32_decode_le(src);
    src += sizeof(sess_info->handle);

    src += sizeof(uint8_t);     // RFU

    sess_info->intvl = uint32_decode_le(src);
    src += sizeof(sess_info->intvl);

    sess_info->meas_type = (uci_meas_type_e)*src;
    src += sizeof(uint8_t);

    src += sizeof(uint8_t);     // RFU

    sess_info->addr_mode = *src;
    src += sizeof(sess_info->addr_mode);

    sess_info->hus_prim_sess = uint32_decode_le(src);
    src += sizeof(sess_info->hus_prim_sess);

    src += 4 * sizeof(uint8_t); // RFU

    sess_info->meas_num = *src;
    src += sizeof(sess_info->meas_num);

    uint8_t addr_len;
    if (sess_info->addr_mode == 0x00)
    {
        addr_len = 2;
    }
    else if (sess_info->addr_mode == 0x01)
    {
        addr_len = 8;
    }
    else
    {
        UH_TRACE1("unexpected addressing mode:[%d]", sess_info->addr_mode);
        return STATUS_PKT_NOT_EXPECTED;
    }

    sess_info->meas = (uci_meas_t *)((uintptr_t *)&sess_info->meas + 1);
    uci_meas_t *meas = (uci_meas_t *)sess_info->meas;

    switch (sess_info->meas_type)
    {
        case UCI_MEAS_UL_TDOA:
            src += ntf_sess_info_extract_ul_tdoa(addr_len, sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_TWR:
            src += ntf_sess_info_extract_twr(addr_len, sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_DL_TDOA_V1:
            src += ntf_sess_info_extract_dl_tdoa_v1(addr_len, sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_AOA:
            src += ntf_sess_info_extract_aoa(addr_len, sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_CCC_CNTRLR:
            src += ntf_sess_info_extract_ccc_cntrlr(sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_CCC_CNTRLEE:
            src += ntf_sess_info_extract_ccc_cntrlee(sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_DL_TDOA_V2:
            src += ntf_sess_info_extract_dl_tdoa_v2(addr_len, sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_ALIRO_CNTRLR:
            src += ntf_sess_info_extract_aliro_cntrlr(sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_ALIRO_CNTRLEE:
            src += ntf_sess_info_extract_aliro_cntrlee(sess_info->meas_num, src, end, meas);
        break;

        case UCI_MEAS_VEN_ALIRO_CNTRLEE:
            src += ntf_sess_info_extract_ven_aliro_cntrlee(sess_info->meas_num, src, end, meas);
        break;

        default:
            UH_TRACE1("meas type:[%d] not supprot now", sess_info->meas_type);
            return STATUS_PKT_NOT_EXPECTED;
        break;
    }

    if (src != end)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_sess_data_credit_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_dcredit_ntf_t *data_credit = &ntf->data_credit;

    data_credit->conn_id = uint32_decode_le(src);
    src += sizeof(data_credit->conn_id);

    data_credit->avail = *src;
    src += sizeof(data_credit->avail);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_sess_dxfer_stat_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_dxfer_stat_ntf_t *dxfer_stat = &ntf->dxfer_stat;

    dxfer_stat->conn_id = uint32_decode_le(src);
    src += sizeof(dxfer_stat->conn_id);

    dxfer_stat->data_seq = uint16_decode_le(src);
    src += sizeof(dxfer_stat->data_seq);

    dxfer_stat->status = *src;
    src += sizeof(dxfer_stat->status);

    dxfer_stat->tx_count = *src;
    src += sizeof(dxfer_stat->tx_count);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_sess_role_chg_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_role_chg_ntf_t *role_chg = &ntf->role_chg;

    role_chg->handle = uint32_decode_le(src);
    src += sizeof(role_chg->handle);

    role_chg->new_role = *src;
    src += sizeof(role_chg->new_role);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_ll_crt_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_crt_ll_ntf_t *crt_ll = &ntf->crt_ll;

    crt_ll->conn_id = uint32_decode_le(src);
    src += sizeof(crt_ll->conn_id);

    crt_ll->status = *src;
    src += sizeof(crt_ll->status);

    crt_ll->msdu_exist = *src;
    src += sizeof(crt_ll->msdu_exist);

    if (crt_ll->msdu_exist != 0)
    {
        uint8_t sdu = *src;
        src += sizeof(sdu);

        crt_ll->msdu_tx = (sdu & 0x0F);
        crt_ll->msdu_rx = (sdu >> 4);
    }

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_ll_uwbs_cls_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_ll_uwbs_cls_ntf_t *ll_uwbs_cls = &ntf->ll_uwbs_cls;

    ll_uwbs_cls->conn_id = uint32_decode_le(src);
    src += sizeof(ll_uwbs_cls->conn_id);

    ll_uwbs_cls->status = *src;
    src += sizeof(ll_uwbs_cls->status);

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_ll_uwbs_crt_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_sess_ll_uwbs_crt_ntf_t *ll_uwbs_crt = &ntf->ll_uwbs_crt;

    ll_uwbs_crt->handle = uint32_decode_le(src);
    src += sizeof(ll_uwbs_crt->handle);

    ll_uwbs_crt->conn_id = uint32_decode_le(src);
    src += sizeof(ll_uwbs_crt->conn_id);

    ll_uwbs_crt->llm_sel = *src;
    src += sizeof(ll_uwbs_crt->llm_sel);

    memcpy(ll_uwbs_crt->source, src, sizeof(ll_uwbs_crt->source));
    src += sizeof(ll_uwbs_crt->source);

    ll_uwbs_crt->msdu_exist = *src;
    src += sizeof(ll_uwbs_crt->msdu_exist);

    if (ll_uwbs_crt->msdu_exist != 0)
    {
        uint8_t sdu = *src;
        src += sizeof(sdu);

        ll_uwbs_crt->msdu_tx = (sdu & 0x0F);
        ll_uwbs_crt->msdu_rx = (sdu >> 4);
    }

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static uint8_t ntf_vend_user_data_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;

    ntf->user_data.bytes = len;
    ntf->user_data.data = data4;

    return STATUS_OK;
}

static uint8_t ntf_vend_radar_rdata_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_vend_radar_rdata_ntf_t *radar_rdata = &ntf->radar_rdata;

    radar_rdata->handle = uint32_decode_le(src);
    src += sizeof(radar_rdata->handle);

    radar_rdata->bytes = len - 5;
    src += sizeof(radar_rdata->bytes);

    radar_rdata->data = src;

    return STATUS_OK;
}

static uint8_t ntf_vend_debug_csi_handle(uint8_t const *data4, uint16_t len, void *_ntf)
{
    uint8_t const *src = data4;
    uci_uwbs_ntf_t *ntf = (uci_uwbs_ntf_t *)_ntf;
    uci_vend_debug_csi_ntf_t *debug_csi = (uci_vend_debug_csi_ntf_t *)&ntf->debug_csi;

    debug_csi->handle = uint32_decode_le(src);
    src += sizeof(debug_csi->handle);

    debug_csi->sts_idx = uint32_decode_le(src);
    src += sizeof(debug_csi->sts_idx);

    debug_csi->status = uint16_decode_le(src);
    src += sizeof(debug_csi->status);

    debug_csi->block_idx = uint16_decode_le(src);
    src += sizeof(debug_csi->block_idx);

    debug_csi->round_idx = uint16_decode_le(src);
    src += sizeof(debug_csi->round_idx);

    debug_csi->dist = uint16_decode_le(src);
    src += sizeof(debug_csi->dist);

    debug_csi->azi = (float)(int16_decode_le(src) / 128.0);
    src += sizeof(int16_t);

    debug_csi->rng_fom = *src;
    src += sizeof(debug_csi->rng_fom);

    debug_csi->azi_fom = *src;
    src += sizeof(debug_csi->azi_fom);

    debug_csi->antenna = *src;
    src += sizeof(debug_csi->antenna);

    // padding
    src += 3;

    for (int32_t i = 0; i < ARRAY_SIZE(debug_csi->frame); i++)
    {
        struct frame *frame = &debug_csi->frame[i];

        frame->rssi = (int8_t)*src;
        src += sizeof(frame->rssi);

        frame->snr = (int8_t)*src;
        src += sizeof(frame->snr);

        frame->rf_gain = *src;
        src += sizeof(frame->rf_gain);

        frame->bb_gain = *src;
        src += sizeof(frame->bb_gain);

        frame->bd_cnt = uint16_decode_le(src);
        src += sizeof(frame->bd_cnt);

        frame->sfd_cnt = uint16_decode_le(src);
        src += sizeof(frame->sfd_cnt);

        frame->freq_offset = int32_decode_le(src);
        src += sizeof(frame->freq_offset);

        frame->channel_power = uint32_decode_le(src);
        src += sizeof(frame->channel_power);

        frame->noise_power = uint32_decode_le(src);
        src += sizeof(frame->noise_power);

        frame->main_tap_power = int16_decode_le(src);
        src += sizeof(frame->main_tap_power);

        frame->first_tap_power = int16_decode_le(src);
        src += sizeof(frame->first_tap_power);

        frame->fap_delta = int16_decode_le(src);
        src += sizeof(frame->fap_delta);

        frame->main_tap = *src;
        src += sizeof(frame->main_tap);

        frame->first_tap = *src;
        src += sizeof(frame->first_tap);

        frame->sts_fap_delta = int16_decode_le(src);
        src += sizeof(frame->sts_fap_delta);

        frame->sts_main_tap = *src;
        src += sizeof(frame->sts_main_tap);

        frame->sts_first_tap = *src;
        src += sizeof(frame->sts_first_tap);

        frame->error_code = uint16_decode_le(src);
        src += sizeof(frame->error_code);

        frame->nlos = *src;
        src += sizeof(frame->nlos);

        frame->fom = *src;
        src += sizeof(frame->fom);

        frame->preamble = (void *)src;
        src += sizeof(*(frame->preamble));

        for (int32_t j = 0; j < ARRAY_SIZE(frame->sts); j++)
        {
            frame->sts[j] = float_decode_le(src);
            src += sizeof(frame->sts[j]);
        }
    }

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

static const uci_depack_handle_map_t ntf_core_handle_map[] = {
    {OID_CORE_DEVICE_STATE_NTF,         ntf_core_dev_stat_handle},
    {OID_CORE_GENERIC_ERROR_NTF,        ntf_core_ger_err_handle},
};

static const uci_depack_handle_map_t ntf_sess_cfg_handle_map[] = {
    {OID_SESSION_STATUS_NTF,            ntf_sess_stat_handle},
    {OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST,
                                        ntf_sess_upd_cntrlr_mcast_handle},
    {OID_SESSION_DTPCM_CONFIG,          ntf_sess_dtpcm_cfg_handle},
};

static const uci_depack_handle_map_t ntf_sess_ctrl_handle_map[] = {
    {OID_SESSION_INFO,                  ntf_sess_info_handle},
    {OID_SESSION_DATA_CREDIT_NTF,       ntf_sess_data_credit_handle},
    {OID_SESSION_DATA_XFER_STATUS_NTF,  ntf_sess_dxfer_stat_handle},
    {OID_SESSION_ROLE_CHANGE_NTF,       ntf_sess_role_chg_handle},
    {OID_LOGICAL_LINK_CREATE,           ntf_ll_crt_handle},
    {OID_LOGICAL_LINK_UWBS_CLOSE_NTF,   ntf_ll_uwbs_cls_handle},
    {OID_LOGICAL_LINK_UWBS_CREATE_NTF,  ntf_ll_uwbs_crt_handle},
};

static const uci_depack_handle_map_t ntf_vend_handle_map[] = {
    {OID_VENDOR_USER_DEFINED_DATA,      ntf_vend_user_data_handle},
    {OID_VENDOR_RADAR_RAW_DATA,         ntf_vend_radar_rdata_handle},
    {OID_VENDOR_DEBUG_CSI,              ntf_vend_debug_csi_handle},
};

uint8_t uci_depack_ntf_msg(uint8_t const *data, uint16_t len, uci_uwbs_ntf_t *ntf)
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
        handle = uci_find_depack_handle(ntf_core_handle_map, ARRAY_SIZE(ntf_core_handle_map), oid);
    }
    else if (gid == GID_SESSION_CFG)
    {
        handle = uci_find_depack_handle(ntf_sess_cfg_handle_map, ARRAY_SIZE(ntf_sess_cfg_handle_map), oid);
    }
    else if (gid == GID_SESSION_CTRL)
    {
        handle = uci_find_depack_handle(ntf_sess_ctrl_handle_map, ARRAY_SIZE(ntf_sess_ctrl_handle_map), oid);
    }
    else if (gid == GID_VENDOR)
    {
        handle = uci_find_depack_handle(ntf_vend_handle_map, ARRAY_SIZE(ntf_vend_handle_map), oid);
    }

    if (handle == NULL)
    {
        UH_TRACE2("no func to handle notification:[0x%x:0x%x]\r\n", gid, oid);
        return STATUS_PKT_KEY_UNKNOWN;
    }

	return handle(&data[4], pld_len, (void *)ntf);
}
