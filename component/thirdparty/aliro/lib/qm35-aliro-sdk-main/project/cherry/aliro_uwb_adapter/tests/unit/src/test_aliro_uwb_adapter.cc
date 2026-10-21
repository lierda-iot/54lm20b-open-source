/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include "../src/aliro_uwb_adapter_private.h"

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <cherry/cherry.h>
#include <cherry/cherry_ccc.h>
#include <qmalloc.h>
}

#include "mock_cherry.hh"
#include "mock_qmalloc.hh"
#include "utils.hh"

using testing::StrictMock;
using testing::Return;
using testing::AllOf;
using testing::Field;
using testing::_;

void adapter_cherry_core_cb(struct cherry_core_event *event, void *user_data)
{
}

uint16_t protocol_versions = 0xDEAD;
uint16_t uwb_configs = 0xBEEF;
uint8_t pulse_shape_combos = 0xFF;
struct cherry_ccc_capabilities ccc_caps = {
	.protocol_versions = { .len = 1, .items = &protocol_versions },
	.uwb_configs = { .len = 1, .items = &uwb_configs },
	.pulse_shape_combos = { .len = 1, .items = &pulse_shape_combos },
};
struct cherry_core_event_device_capabilities caps = { .ccc_capabilities = &ccc_caps };

class AliroUwbAdapter : public ::testing::Test {
    public:
	void SetUp() override
	{
		Qmalloc.implicit_call();
		cherry_ctx = (struct cherry *)qmalloc(10);
	}

	void TearDown() override
	{
		qfree(cherry_ctx);
	}

	void
	testInvalidHoppingConfig(const struct aliro_uwb_preferred_hopping_configs &hopping_config)
	{
		struct aliro_uwb_adapter_reader_config config = {
			.min_ran_multiplier = 1,
			.preferred_hopping_configs = hopping_config,
			.mac_mode = 0x00,
			.r1_antennas = { 0x00, 0x01 },
			.r2_antennas = { 0x02, 0x03 },
		};

		EXPECT_EQ(aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &config), nullptr);
	}

	struct aliro_uwb_adapter *createValidAdapter()
	{
		struct aliro_uwb_adapter *adapter_ctx;

		adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &valid_config);

		return adapter_ctx;
	}

	StrictMock<MockQmalloc> Qmalloc;
	struct aliro_uwb_adapter_reader_config valid_config = {
		.min_ran_multiplier = 1,
		.preferred_hopping_configs = {
			.configs = { ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT },
			.count = 1,
		},
		.mac_mode = 0x00,
		.r1_antennas = { 0x00, 0x01 },
		.r2_antennas = { 0x02, 0x03 },
	};

	struct cherry *cherry_ctx;
};

TEST_F(AliroUwbAdapter, aliro_create_reader_no_cherry)
{
	EXPECT_EQ(aliro_uwb_adapter_create_reader(nullptr, nullptr, nullptr), nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_no_caps)
{
	struct cherry *cherry_ctx;
	struct aliro_uwb_adapter *adapter_ctx;
	struct aliro_uwb_adapter_reader_config config;

	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, 0, &config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_no_config)
{
	struct aliro_uwb_adapter *adapter_ctx;

	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, 0);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_empty_hopping_config_fails)
{
	testInvalidHoppingConfig({
		.configs = {},
		.count = 0,
	});
}

TEST_F(AliroUwbAdapter, aliro_create_reader_too_many_hopping_configs_fails)
{
	testInvalidHoppingConfig({
		.configs = {},
		.count = ALIRO_UWB_ADAPTER_PREFERRED_HOP_CONFIG_MAX + 1,
	});
}

TEST_F(AliroUwbAdapter, aliro_create_reader_no_default_sequence_fails)
{
	testInvalidHoppingConfig({
		.configs = { ALIRO_HOPPING_CONFIG_DISABLED },
		.count = 1,
	});
}

TEST_F(AliroUwbAdapter, aliro_create_reader_alloc_fail)
{
	struct aliro_uwb_adapter *adapter_ctx;

	Qmalloc.qmalloc_internal_mocked = true;
	EXPECT_CALL(Qmalloc, qmalloc_internal(_)).WillOnce(Return(nullptr));
	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &valid_config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_caps_1_alloc_fail)
{
	struct aliro_uwb_adapter *adapter_ctx;

	Qmalloc.qmalloc_internal_mocked = true;
	EXPECT_CALL(Qmalloc, qmalloc_internal(_))
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce(Return(nullptr));
	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &valid_config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_caps_2_alloc_fail)
{
	struct aliro_uwb_adapter *adapter_ctx;

	Qmalloc.qmalloc_internal_mocked = true;
	EXPECT_CALL(Qmalloc, qmalloc_internal(_))
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce(Return(nullptr));
	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &valid_config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_caps_3_alloc_fail)
{
	struct aliro_uwb_adapter *adapter_ctx;

	Qmalloc.qmalloc_internal_mocked = true;
	EXPECT_CALL(Qmalloc, qmalloc_internal(_))
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce([&](size_t size) { return malloc(size); })
		.WillOnce(Return(nullptr));
	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &valid_config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_ok)
{
	struct aliro_uwb_adapter *adapter_ctx = createValidAdapter();

	EXPECT_NE(adapter_ctx, nullptr);

	aliro_uwb_adapter_destroy(adapter_ctx);
}

TEST_F(AliroUwbAdapter, aliro_create_reader_empty_caps)
{
	struct aliro_uwb_adapter *adapter_ctx;
	struct cherry_core_event_device_capabilities empty_caps = {
		.ccc_capabilities = nullptr,
	};

	adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &empty_caps, &valid_config);
	EXPECT_EQ(adapter_ctx, nullptr);
}

TEST_F(AliroUwbAdapter, aliro_uwb_adapter_set_diagnostic_with_no_adapter_skips)
{
	struct cherry_common_diag_cfg diag_config;
	// No crash
	aliro_uwb_adapter_set_diagnostics(nullptr, diag_config);
}

TEST_F(AliroUwbAdapter, aliro_uwb_adapter_set_diagnostic_saves_diag_config)
{
	const struct cherry_common_diag_cfg diag_config = {
		.aoa = true,
		.timestamp = true,
	};

	struct aliro_uwb_adapter *adapter_ctx = createValidAdapter();

	aliro_uwb_adapter_set_diagnostics(adapter_ctx, diag_config);
	EXPECT_THAT(*adapter_ctx->diag_config, DIAG_CONFIG_EQ(diag_config));

	aliro_uwb_adapter_destroy(adapter_ctx);
}

TEST_F(AliroUwbAdapter, aliro_uwb_adapter_set_diagnostic_overrides_previous)
{
	struct cherry_common_diag_cfg diag_config = {
		.aoa = true,
	};

	struct aliro_uwb_adapter *adapter_ctx = createValidAdapter();

	aliro_uwb_adapter_set_diagnostics(adapter_ctx, diag_config);
	EXPECT_THAT(*adapter_ctx->diag_config, DIAG_CONFIG_EQ(diag_config));

	diag_config.aoa = false;
	aliro_uwb_adapter_set_diagnostics(adapter_ctx, diag_config);
	EXPECT_THAT(*adapter_ctx->diag_config, DIAG_CONFIG_EQ(diag_config));

	aliro_uwb_adapter_destroy(adapter_ctx);
}

TEST_F(AliroUwbAdapter, destroy_no_adapter)
{
	// no crash
	aliro_uwb_adapter_destroy(nullptr);
}

TEST_F(AliroUwbAdapter, cherry_to_aliro_err_conversion)
{
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_NONE), ALIRO_UWB_ERR_NONE);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_INVALID_PARAMETER),
		  ALIRO_UWB_ERR_INVALID_PARAMETER);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_UWBS_TIMEOUT), ALIRO_UWB_ERR_UWBS_TIMEOUT);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_INTERNAL), ALIRO_UWB_ERR_INTERNAL);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_SESSION_INIT), ALIRO_UWB_ERR_SESSION_INIT);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_SESSION_ACTIVE), ALIRO_UWB_ERR_SESSION_ACTIVE);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_SESSION_CONFIG), ALIRO_UWB_ERR_SESSION_CONFIG);
	EXPECT_EQ(cherry_err_to_aliro(CHERRY_ERR_SESSION_TYPE_NOT_SUPPORTED),
		  ALIRO_UWB_ERR_INTERNAL);
	EXPECT_EQ(cherry_err_to_aliro((cherry_err)0xFF), ALIRO_UWB_ERR_INTERNAL);
}
