/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */
#include <errno.h>

#include "qmchannel_priv.h"
#include "qmutils/qmutils.h"

/**
 * enum qmu_qtrace_commands_id - Enumerate QTRACE SOC backend supported commands.
 * @QMU_QTRACE_DUMP_INFO: Tell SOC to resend modules information.
 * @QMU_QTRACE_SET_LOG_LEVEL: Set QTRACE modules level.
 * @QMU_QTRACE_SET_STATE: Set QTRACE SOC backend state.
 */
enum qmu_qtrace_commands_id {
	QMU_QTRACE_DUMP_INFO = 0,
	QMU_QTRACE_SET_LOG_LEVEL = 1,
	QMU_QTRACE_SET_STATE = 2,
};

/**
 * qmu_qtrace_init() - Initialize and return a new Qtrace channel.
 * @cb: Callback.
 * @cb_data: Callback data.
 *
 * Return: Qtrace channel qmhandle on success, else NULL.
 */
qmhandle qmu_qtrace_init(qmchannel_callback cb, void *cb_data)
{
	return common_init(QMCHANNEL_TYPE_QTRACE,
			   sizeof(struct common_channel_data),
			   common_handle_data, cb, cb_data);
}

/**
 * qmu_qtrace_start() - Start the Qtrace channel read thread.
 * @hnd: qmchannel handle.
 *
 * Return: 0 on success, else a negative error code.
 */
int qmu_qtrace_start(qmhandle hnd)
{
	/* Check that handle is QTRACE type. */
	if (hnd->type == QMCHANNEL_TYPE_QTRACE) {
		return common_start(hnd, common_thread);
	} else {
		/* Invalid channel type. */
		return -EINVAL;
	}
}

/**
 * qmu_qtrace_destroy() - Stop the Qtrace channel read thread and destroy the instance.
 * @hnd: qmchannel handle.
 *
 * Return: 0 on success, else a negative error code.
 */
int qmu_qtrace_destroy(qmhandle hnd)
{
	/* Check that handle is QTRACE type. */
	if (hnd->type == QMCHANNEL_TYPE_QTRACE) {
		return common_destroy(hnd);
	} else {
		/* Invalid channel type. */
		return -EINVAL;
	}
}

/**
 * qmu_qtrace_set_level() - Set qtrace module dump level.
 * @hnd: The qmchannel handle.
 * @module_id: Module for which to set dump level.
 * @level: Dump level to set for given module id.
 *
 * Return: Zero on success else a negative error.
 */
int qmu_qtrace_set_level(qmhandle hnd, int module_id, int level)
{
	int ret;

	/* Check that handle is QTRACE type. */
	if (hnd->type != QMCHANNEL_TYPE_QTRACE)
		/* Invalid channel type. */
		return -EINVAL;

	/* Set qtrace level for given module id. */
	ret = qmchannel_write(hnd,
			      (char[]){ 3, QMU_QTRACE_SET_LOG_LEVEL,
					(char)module_id, (char)level },
			      4);
	return ret >= 0 ? 0 : ret;
}

/**
 * qmu_qtrace_set_state() - Set the state of Qtrace channel.
 * @hnd: qmchannel handle.
 * @state: State to set for the Qtrace channel.
 *
 * Return: 0 on success, else a negative error code.
 */
int qmu_qtrace_set_state(qmhandle hnd, enum qtrace_state state)
{
	int ret;

	/* Check that handle is QTRACE type. */
	if (hnd->type != QMCHANNEL_TYPE_QTRACE)
		/* Invalid channel type. */
		return -EINVAL;

	ret = qmchannel_write(hnd, (char[]){ 2, QMU_QTRACE_SET_STATE, state },
			      3);
	return ret >= 0 ? 0 : ret;
}
