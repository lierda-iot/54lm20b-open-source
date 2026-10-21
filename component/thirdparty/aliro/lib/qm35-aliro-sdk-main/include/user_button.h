/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

typedef void (*user_button_clic_t)(int count);
int user_button_init(user_button_clic_t callback);
