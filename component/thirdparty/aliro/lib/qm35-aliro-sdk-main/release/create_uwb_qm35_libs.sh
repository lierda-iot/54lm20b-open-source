#!/usr/bin/env bash

# SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

set -e

usage() {
    echo "Usage: $0 [-o archive_name.tar.gz]"
    echo "  -o <archive>      Nom de l'archive tar.gz à générer (par défaut: applications.tar.gz)"
    echo "  -h                Affiche cette aide"
}

ARCHIVE="applications.tar.gz"

while getopts "o:h" opt; do
    case $opt in
        o)
            ARCHIVE="$OPTARG"
            ;;
        h)
            usage
            exit 0
            ;;
        *)
            usage
            exit 1
            ;;
    esac
done

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)"
echo "Script location: $SCRIPT_DIR"

BIN_DIR="$SCRIPT_DIR/../applications/doorlock/lib/qm35_uwb/bin"
INC_DIR="$SCRIPT_DIR/../applications/doorlock/lib/qm35_uwb/include"

if [ -d "$SCRIPT_DIR/../../project/cherry" ]; then
    CHERRY_DIR="$SCRIPT_DIR/../../project/cherry"
elif [ -d "$SCRIPT_DIR/../project/cherry" ]; then
    CHERRY_DIR="$SCRIPT_DIR/../project/cherry"
else
    echo "Error: 'project/cherry' directory not found."
    exit 1
fi

# Create include directories
mkdir -p "$INC_DIR/aliro_uwb_adapter"
mkdir -p "$INC_DIR/cherry"
mkdir -p "$INC_DIR/qosal"
mkdir -p "$INC_DIR/libqmrom"

# Copy required includes
cp -a "$CHERRY_DIR/aliro_uwb_adapter/include/aliro_uwb_adapter/." "$INC_DIR/aliro_uwb_adapter"
cp -a "$CHERRY_DIR/qosal/include/." "$INC_DIR/qosal"
cp -a "$CHERRY_DIR/cherry/core/include/cherry/." "$INC_DIR/cherry"
cp -a "$CHERRY_DIR/cherry/ccc/include/cherry/." "$INC_DIR/cherry"
cp -a "$CHERRY_DIR/../libqmrom/include/." "$INC_DIR/libqmrom"

# Create binary directory
mkdir -p "$BIN_DIR"

# List of libraries to copy
LIB_LIST=$(cat <<EOF
libaliro_uwb_adapter.a
libcherry_core_impl.a
libcherry_uci_core_client.a
libcherry_ccc_impl.a
libcherry_uci_ccc_client.a
libhsspi.a
libqmutils.a
libqosal.a
libuci.a
liblibqmrom.a
EOF
)

while IFS= read -r file; do
    # Find and copy library to binary directory
    find "$SCRIPT_DIR/../." -name "$file" -exec arm-zephyr-eabi-strip --strip-debug {} -o "$BIN_DIR/$file" \;
done <<<"$LIB_LIST"

# Création de l'archive tar.gz à partir du dossier applications
echo "Création de l'archive $ARCHIVE à partir du dossier applications..."
tar -czf "$ARCHIVE" -C "$SCRIPT_DIR/.." applications
echo "Archive créée : $ARCHIVE"
