# Flashing sample app

## Overview

This directory contains a simple Zephyr application that can be used to flash
and verify running firmware version on supported boards.

It is non-interactive and prints its output to the console.

## Building

In order to build the application in a meaningful way, the path to a firmware
image needs to be provided. This can be done by setting the
`CONFIG_QM_FIRMWARE_PATH` config option, either by modifying the `prj.conf` file
or by passing it as a command line argument to `west build`:

```sh
west build -b <board_name> manifest/flash_app -p -DCONFIG_QM_FIRMWARE_PATH=\"~/firmware/qm35_icv_enc_l2_fast.fwpkg\"
```
