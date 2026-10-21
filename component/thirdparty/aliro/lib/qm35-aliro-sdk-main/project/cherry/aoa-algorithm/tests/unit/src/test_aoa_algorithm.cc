/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include <aoa_algorithm/aoa_algorithm.h>
}

class AoaAlgorithm : public ::testing::Test
{
};

TEST_F(AoaAlgorithm, aoa_algorithm_func)
{
    aoa_algorithm_func();
}
