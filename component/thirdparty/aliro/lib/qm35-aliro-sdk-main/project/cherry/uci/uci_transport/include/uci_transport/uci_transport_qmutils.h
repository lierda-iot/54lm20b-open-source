/*
 * Header file for uci transport using qm-utils library
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifndef UCI_TRANSPORT_QMUTILS_H
#define UCI_TRANSPORT_QMUTILS_H

#include "qmutils/qmchannel.h"
#include "uci/uci.h"

/**
 * uci_transport_qmutils_create() - Create a fd transport object.
 * @fd: File decriptor for the device.
 *
 * Return: Transport object or null on error.
 */
struct uci_transport *uci_transport_qmutils_create(int *fdout);

/**
 * uci_transport_qmutils_destroy() - Destroy a fd transport object.
 * @transport: Transport to destroy.
 */
void uci_transport_qmutils_destroy(struct uci_transport *transport);

/**
 * uci_transport_qmutils_read() - Read a packet from the transport.
 * @transport: Transport to read from.
 *
 * Return: Number of bytes read on success, or a negative error.
 */
int uci_transport_qmutils_read(struct uci_transport *transport);

/**
 * uci_transport_qmutils_reset() - Read a packet from the transport.
 * @transport: Transport to read from.
 *
 * Return: Number of bytes read on success, or a negative error.
 */
int uci_transport_qmutils_reset(struct uci_transport *transport);

/**
 * struct uci_buffer - Active buffer referenced by destructible uci_blk.
 */
struct uci_buffer {
	struct uci_buffer *next;
	void *frame;
	int usage;
};

/**
 * struct uci_blk_entry - Entry in cache of destructible UCI blk.
 */
struct uci_blk_entry {
	struct uci_blk_entry *next;
	struct uci_blk_destructible db;
};

/**
 * struct uci_transport_qmutils - UCI generic transport channel for qm-utils library.
 */
struct uci_transport_qmutils {
	/**
	 * @uci: UCI context used for transport.
	 */
	struct uci *uci;
	/**
	 * @base: Basic transport we inherit from, must be first.
	 */
	struct uci_transport base;
	/**
	 * @uci_channel: Opaque UCI channel.
	 */
	qmhandle uci_channel;
	/**
	 * @uci_buffers: Cache of UCI buffers control block.
	 */
	struct uci_buffer *uci_buffers;
	/**
	 * @uci_buffers: Number of allocated UCI blk in cache.
	 */
	size_t uci_buffers_count;
	/**
	 * @uci_blks: Cache of destructible UCI blk.
	 */
	struct uci_blk_entry *uci_blks;
	/**
	 * @uci_blks_count: Number of allocated destructible UCI blk in cache.
	 */
	size_t uci_blks_count;
};

#define UCI_TRANSPORT_QMUTILS_MAX_BUFFERS 512
#define UCI_TRANSPORT_QMUTILS_MAX_BLKS (UCI_TRANSPORT_QMUTILS_MAX_BUFFERS * 2)

#endif // UCI_TRANSPORT_QMUTILS_H
