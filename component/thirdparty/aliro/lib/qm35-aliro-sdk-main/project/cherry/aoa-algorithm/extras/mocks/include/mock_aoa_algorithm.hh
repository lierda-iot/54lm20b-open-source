/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

extern "C" {
#include <aoa_algorithm/aoa_algorithm.h>
}

#include <gmock/gmock.h>

class MockAoaAlgorithm
{
private:
    static MockAoaAlgorithm *_instance;

public:
    MockAoaAlgorithm()
    {
        _instance = this;
    }

    ~MockAoaAlgorithm()
    {
        _instance = nullptr;
    }

    static MockAoaAlgorithm *GetInstance()
    {
        EXPECT_NE(MockAoaAlgorithm::_instance, nullptr);
        return _instance;
    }

    MOCK_METHOD(void, aoa_algorithm_func, ());
};
