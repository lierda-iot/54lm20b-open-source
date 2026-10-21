/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "aliro_state_control.h"

#include <opensdk/aliro.h>

#include <aliro/aliro.h>
#include <aliro/utils.h>
#include <aliro_workqueue/aliro_workqueue.h>
#include <reader_storage/reader.h>

#ifdef CONFIG_DOOR_LOCK_BLE_UWB
#include <aliro_service/aliro_service.h>
#endif // CONFIG_DOOR_LOCK_BLE_UWB

#include <cstdlib>

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(aliro, CONFIG_DOOR_LOCK_APP_LOG_LEVEL);

namespace {

bool IsProvisioningComplete()
{
	return DoorLock::ReaderStorage::IsIdentifierSet() && DoorLock::ReaderStorage::IsPrivateKeySet();
}

void UpdateAliroStateWorkHandler(k_work *)
{
	bool provComplete = IsProvisioningComplete();
	bool aliroRunning = (sdk_aliro_get_state() == SDK_ALIRO_RUNNING);
	LOG_INF("UpdateAliroState: provisioning=%d, running=%d", provComplete, aliroRunning);

	if (IsProvisioningComplete()) {
		if (!(sdk_aliro_get_state() == SDK_ALIRO_RUNNING)) {
			const auto rc = sdk_aliro_start();
			VerifyOrReturn(rc == 0, LOG_ERR("Failed to start Aliro: %d", rc));
		}
#ifdef CONFIG_DOOR_LOCK_BLE_UWB
		else {
			DoorLock::AliroService::RefreshAdvertising();
		}
#endif // CONFIG_DOOR_LOCK_BLE_UWB
	} else if ((sdk_aliro_get_state() == SDK_ALIRO_RUNNING)) {
		const auto rc = sdk_aliro_stop();
		VerifyOrReturn(rc == 0, LOG_ERR("Failed to stop Aliro: %d", rc));
	}
}

K_WORK_DEFINE(sUpdateAliroStateWork, UpdateAliroStateWorkHandler);

} // anonymous namespace

namespace DoorLock::AliroStateControl {

AliroError UpdateAliroState()
{
	const auto rc = AliroWorkqueueSubmit(&sUpdateAliroStateWork);
	VerifyOrReturnStatus(rc >= 0, ALIRO_ERROR_INTERNAL, LOG_ERR("Failed to submit update Aliro state work"));
	return ALIRO_NO_ERROR;
}

} // namespace DoorLock::AliroStateControl
