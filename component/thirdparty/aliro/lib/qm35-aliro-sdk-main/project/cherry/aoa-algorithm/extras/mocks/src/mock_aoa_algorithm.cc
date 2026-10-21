/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "mock_aoa_algorithm.hh"

MockAoaAlgorithm *MockAoaAlgorithm::_instance = nullptr;

void aoa_algorithm_func(void)
{
    MockAoaAlgorithm::GetInstance()->aoa_algorithm_func();
}
