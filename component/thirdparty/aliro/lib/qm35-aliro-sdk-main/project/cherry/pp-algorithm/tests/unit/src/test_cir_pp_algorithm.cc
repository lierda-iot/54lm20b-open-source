/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include <cir_pp_algorithm/cir_pp_algorithm.h>
}

class CirPostProcessingAlgorithm : public ::testing::Test
{
};

TEST_F(CirPostProcessingAlgorithm, cir_pp_algorithm_func)
{
    cir_pp_algorithm_func();
}
