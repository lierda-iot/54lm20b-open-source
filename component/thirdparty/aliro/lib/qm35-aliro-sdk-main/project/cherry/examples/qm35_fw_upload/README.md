<!--
SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
-->

# qm35-fw-upload

Flash a firmware on a QM35.

## Requirements

To work this tool needs the firmware present at `/lib/firmware/qorvo/qm35.bin`.

## Usage

```
qm35-fw-upload /dev/uci0
```

Where `/dev/uci0` represents the device to be flashed.
