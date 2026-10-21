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

#include "raw_intf.h"
#include "uh_uwbs.h"

#define FETCH_INTF_MACRO(_1, _2, _3, _4, _5, _6, NAME,...) NAME

#define RAW_INTF_0(macro, f, uwbs) macro(uwbs, 0, f())
#define RAW_INTF_1(macro, f, uwbs, x1) macro(uwbs, x1, f(x1))
#define RAW_INTF_2(macro, f, uwbs, x1, x2) macro(uwbs, x1, f(x1, x2))
#define RAW_INTF_3(macro, f, uwbs, x1, x2, x3) macro(uwbs, x1, f(x1, x2, x3))
#define RAW_INTF_4(macro, f, uwbs, x1, x2, x3, x4) macro(uwbs, x1, f(x1, x2, x3, x4))
#define RAW_INTF_5(macro, f, uwbs, x1, x2, x3, x4, x5) macro(uwbs, x1, f(x1, x2, x3, x4, x5))
#define RAW_INTF_6(macro, f, uwbs, x1, x2, x3, x4, x5, x6) macro(uwbs, x1, f(x1, x2, x3, x4, x5, x6))

#define RAW_INTF_NSESS(_uwbs, _d, _intf)    do {            \
        int32_t ret;                                        \
        uci_msg_pnode_t *pnode = _intf;                     \
        UH_ASSERT(pnode != NULL, "pnode is NULL");          \
        if (pnode != NULL) {                                \
            ret = uh_uwbs_add_non_sess_pnodes(_uwbs, pnode, NULL);   \
        } else {                                            \
            ret = UEC_OUT_OF_MEMORY;                        \
        }                                                   \
        UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] add pnode failed:[0x%x]", uwbs->bid, uwbs->uid, ret);  \
        return ret;                                         \
    } while(0)

#define CALL_NON_SESS(uwbs, f, ...) \
    FETCH_INTF_MACRO(__VA_ARGS__,   \
        RAW_INTF_6,           \
        RAW_INTF_5,           \
        RAW_INTF_4,           \
        RAW_INTF_3,           \
        RAW_INTF_2,           \
        RAW_INTF_1,           \
        RAW_INTF_0)           \
        (RAW_INTF_NSESS, f, uwbs, __VA_ARGS__)

#define RAW_INTF_SESS(_uwbs, _x1, _intf)    do {                \
        int32_t ret;                                            \
        uci_msg_pnode_t *pnode = _intf;                         \
        UH_ASSERT(pnode != NULL, "pnode is NULL");              \
        if (pnode != NULL) {                                    \
            ret = uh_uwbs_add_sess_pnodes(_uwbs, _x1, pnode);   \
        } else {                                                \
            ret = UEC_OUT_OF_MEMORY;                            \
        }                                                       \
        UH_ASSERT(ret == UEC_SUCCESS, "uwbs:[%u:%u] add pnode failed:[0x%x]", uwbs->bid, uwbs->uid, ret);  \
        return ret;                                             \
    } while(0)

#define CALL_SESS(uwbs, f, ...)     \
    FETCH_INTF_MACRO(__VA_ARGS__,   \
        RAW_INTF_6,           \
        RAW_INTF_5,           \
        RAW_INTF_4,           \
        RAW_INTF_3,           \
        RAW_INTF_2,           \
        RAW_INTF_1,           \
        RAW_INTF_0)           \
        (RAW_INTF_SESS, f, uwbs, __VA_ARGS__)

int32_t uh_core_get_dev_info(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_core_get_dev_info);
}

int32_t uh_core_get_caps_info(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_core_get_caps_info);
}

int32_t uh_core_set_cfg(uwbs_t *uwbs, uint8_t const *tlvs, uint8_t num, uint16_t tlen)
{
    CALL_NON_SESS(uwbs, uci_core_set_cfg, tlvs, num, tlen);
}

int32_t uh_core_get_cfg(uwbs_t *uwbs, uint8_t const *tags, uint8_t num, uint16_t tlen)
{
    CALL_NON_SESS(uwbs, uci_core_get_cfg, tags, num, tlen);
}

int32_t uh_core_query_ts(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_core_query_ts);
}

int32_t uh_sess_deinit(uwbs_t *uwbs, uint32_t handle)
{
    CALL_SESS(uwbs, uci_sess_deinit, handle);
}

int32_t uh_sess_set_app_cfg(uwbs_t *uwbs, uint32_t handle, uint8_t const *tlvs, uint8_t num, uint16_t tlen)
{
    CALL_SESS(uwbs, uci_sess_set_app_cfg, handle, tlvs, num, tlen);
}

int32_t uh_sess_get_app_cfg(uwbs_t *uwbs, uint32_t handle, uint8_t const *tags, uint8_t num, uint16_t tlen)
{
    CALL_SESS(uwbs, uci_sess_get_app_cfg, handle, tags, num, tlen);
}

int32_t uh_sess_get_count(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_sess_get_count);
}

int32_t uh_sess_get_state(uwbs_t *uwbs, uint32_t handle)
{
    CALL_SESS(uwbs, uci_sess_get_state, handle);
}

int32_t uh_sess_upd_cntrlr_mcast_list(uwbs_t *uwbs, uint32_t handle, 
    uci_mcast_upd_type_e type, uci_mcast_ctrlee_t const *controlee, uint8_t num)
{
    CALL_SESS(uwbs, uci_sess_upd_cntrlr_mcast_list, handle, type, controlee, num);
}

int32_t uh_sess_upd_dt_anch_rrs(uwbs_t *uwbs, uint32_t handle, uci_upd_dt_anch_rr_t *rr, uint8_t num)
{
    CALL_SESS(uwbs, uci_sess_upd_dt_anch_rrs, handle, rr, num);
}

int32_t uh_sess_upd_dt_tag_rrs(uwbs_t *uwbs, uint32_t handle, uint8_t const *indexes, uint8_t rounds)
{
    CALL_SESS(uwbs, uci_sess_upd_dt_tag_rrs, handle, indexes, rounds);
}

int32_t uh_sess_q_dsize_in_rng(uwbs_t *uwbs, uint32_t conn_id)
{
    CALL_SESS(uwbs, uci_sess_q_dsize_in_rng, conn_id);
}

int32_t uh_sess_set_hus_cntrlr_cfg(uwbs_t *uwbs, uint32_t handle, uci_hus_cntrlr_cfg_t const *phases, uint8_t num)
{
    CALL_SESS(uwbs, uci_sess_set_hus_cntrlr_cfg, handle, phases, num);
}

int32_t uh_sess_set_hus_cntrlee_cfg(uwbs_t *uwbs, uint32_t handle, uint32_t const *handles, uint8_t num)
{
    CALL_SESS(uwbs, uci_sess_set_hus_cntrlee_cfg, handle, handles, num);
}

int32_t uh_sess_dtpcm_cfg(uwbs_t *uwbs, uint32_t handle, bool rept, bool ext_addr, 
    uci_dtpcm_bitmap_e bitmap, uci_dtpcm_dtpml_t const *dtpml, uint8_t num)
{
    CALL_SESS(uwbs, uci_sess_dtpcm_cfg, handle, rept, ext_addr, bitmap, dtpml, num);
}

int32_t uh_sess_start(uwbs_t *uwbs, uint32_t handle)
{
    CALL_SESS(uwbs, uci_sess_start, handle);
}

int32_t uh_sess_stop(uwbs_t *uwbs, uint32_t handle)
{
    CALL_SESS(uwbs, uci_sess_stop, handle);
}

int32_t uh_sess_get_rng_count(uwbs_t *uwbs, uint32_t handle)
{
    CALL_SESS(uwbs, uci_sess_get_rng_count, handle);
}

int32_t uh_vend_set_user_data(uwbs_t *uwbs, uint8_t const *data, uint16_t len)
{
    CALL_NON_SESS(uwbs, uci_vend_set_user_data, data, len);
}

int32_t uh_vend_get_bl_ver(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_vend_get_bl_ver);
}

int32_t uh_vend_get_app_ver(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_vend_get_app_ver);
}

int32_t uh_vend_reboot(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_vend_reboot);
}

int32_t uh_vend_flash_open(uwbs_t *uwbs, uci_ops_sw_e op)
{
    CALL_NON_SESS(uwbs, uci_vend_flash_open, op);
}

int32_t uh_vend_read_nvm(uwbs_t *uwbs, uint16_t tag, uint16_t len)
{
    CALL_NON_SESS(uwbs, uci_vend_read_nvm, tag, len);
}

int32_t uh_vend_write_nvm(uwbs_t *uwbs, uci_vend_nvm_wr_t *write)
{
    CALL_NON_SESS(uwbs, uci_vend_write_nvm, write);
}

int32_t uh_vend_enter_shelf_mode(uwbs_t *uwbs)
{
    CALL_NON_SESS(uwbs, uci_vend_enter_shelf_mode);
}

int32_t uh_vend_set_rf_switcher(uwbs_t *uwbs, uint8_t switch_val)
{
    CALL_NON_SESS(uwbs, uci_vend_set_rf_switcher, switch_val);
}


const char *uh_whoami_to_string(uint16_t whoami)
{
    typedef struct {
        uint16_t    key;
        const char *name;
    } map_to_name_t ;

    static const map_to_name_t map_to_name[] = {
        // core
        {UH_CORE_DEV_RESET,  "core_dev_reset"},
        {UH_CORE_DEV_STATUS_NTF, "uci_core_dev_stat_ntf"},
        {UH_CORE_GET_DEV_INFO, "core_get_dev_info"},
        {UH_CORE_GET_CAPS_INFO, "core_get_caps_info"},
        {UH_CORE_SET_CFG, "core_set_cfg"},
        {UH_CORE_GET_CFG, "core_get_cfg"},
        {UH_CORE_GENERIC_ERR_NTF, "uci_ger_err_ntf_t"},
        {UH_CORE_QUERY_UWBS_TS, "core_query_ts"},

        // session configure
        {UH_SESS_INIT, "sess_init"},
        {UH_SESS_DEINIT, "sess_deinit"},
        {UH_SESS_STATUS_NTF, "uci_sess_stat_ntf_t"},
        {UH_SESS_SET_APP_CFG, "sess_set_app_cfg"},
        {UH_SESS_GET_APP_CFG, "sess_get_app_cfg"},
        {UH_SESS_GET_CNT, "sess_get_count"},
        {UH_SESS_GET_STATE, "sess_get_state"},
        {UH_SESS_UPD_MCAST_LIST, "sess_upd_cntrlr_mcast_list"},
        {UH_SESS_MCAST_STATUS_NTF, "uci_sess_mcast_ntf_t"},
        {UH_SESS_UPD_DT_TAG_RR, "sess_upd_dt_tag_rr"},
        {UH_SESS_QUERY_DSIZE_RR, "sess_q_dsize_in_rng"},
        {UH_SESS_SET_HUS_CNTRLR_CFG, "sess_set_hus_cntrlr_cfg"},
        {UH_SESS_SET_HUS_CNTRLEE_CFG, "sess_set_hus_cntrlee_cfg"},

        // session control
        {UH_SESS_START, "sess_start"},
        {UH_SESS_INFO_NTF, "uci_sess_info_ntf"},
        {UH_SESS_STOP, "sess_stop"},
        {UH_SESS_GET_RANGING_CNT, "sess_get_rng_count"},
        {UH_SESS_DCREDIT_NTF, "uci_sess_dcredit_ntf"},
        {UH_SESS_DXFER_STATUS_NTF, "uci_sess_dxfer_stat_ntf_t"},
        {UH_SESS_ROLE_CHANGE_NTF, "uci_sess_role_chg_ntf_t"},
        {UH_SESS_CRT_LL, "sess_crt_ll"},
        {UH_SESS_CRT_LL_NTF, "uci_sess_crt_ll_ntf_t"},
        {UH_SESS_CLS_LL, "sess_csl_ll"},
        {UH_SESS_LL_UWBS_CLS_NTF, "uci_sess_ll_uwbs_cls_ntf_t"},
        {UH_SESS_CRT_LL_UWBS_NTF, "uci_sess_ll_uwbs_crt_ntf_t"},
        {UH_SESS_GET_LL_PARAM, "sess_get_ll_param"},

        // vendor extension
        {UH_VEND_SET_USER_DATA, "vend_set_user_data"},
        {UH_VEND_USER_DATA_NTF, "uci_vend_user_data_ntf_t"},
        {UH_VEND_GET_BL_VER, "vend_get_bl_ver"},
        {UH_VEND_GET_APP_VER, "vend_get_app_ver"},
        {UH_VEND_REBOOT, "vend_reboot"},
        {UH_VEND_ENTER_SHELF_MODE, "vend_enter_shelf_mode"},
        {UH_VEND_FLASH_OPEN, "vend_flash_open"},
        {UH_VEND_READ_NVM, "vend_read_nvm"},
        {UH_VEND_WRITE_NVM, "vend_write_nvm"},
        {UH_VEND_RADAR_RDATA_NTF, "vend_radar_rdata_ntf"},
        {UH_VEND_DEBUG_CSI_INFO_NTF, "vend_debug_csi_info_ntf"},
        {UH_VEND_SET_RF_SWITCHER, "uh_vend_set_rf_switcher"},
        // Non UCI-Specified Events
        {UH_SESS_BYP_DATA_NTF, "uci_byp_dmsg_t"},
        {UH_SESS_LL_DATA_NTF, "uci_ll_dmsg_t"},
    };

    for (uint32_t i = 0; i < ARRAY_SIZE(map_to_name); i++)
    {
        if (map_to_name[i].key == whoami)
        {
            return map_to_name[i].name;
        }
    }

    return "UNKNOWN";
}
