#!/bin/bash

# Exit on error
set -e

if [ "$#" -ne 2 ]; then
    echo "Usage: $0 <input_firmware_binary_file> <output_c_file>"
    exit 1
fi

tools_dir=$(dirname $(realpath $0))
in_file=$1
out_file=$2
current_year=$(date +%Y)
in_file_size=$(stat -c %s $in_file)

echo "/*
 * SPDX-FileCopyrightText: Copyright (c) $current_year Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

const unsigned char qm35_firmware_bin[] = {" > $out_file

hexdump -v -e '12/1 "  0x%02x,"' -e '"\n"' < $in_file | sed 's/ 0x  ,//g' | sed '$ s/,$//' >> $out_file

echo "};

const unsigned int qm35_firmware_bin_len = $in_file_size;" >> $out_file
