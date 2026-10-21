/*
 * Implementation for uci transport using qm-utils library
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#define _GNU_SOURCE 1

#include "uci_transport/uci_transport_qmutils.h"

extern unsigned int uci_log_level;
#define LOG_TAG "qorvo.uwb.uci_transport"
#define QLOG_CURRENT_LEVEL uci_log_level
#include <qlog.h>
#include <qmutils/qmchannel.h>
#include <qmutils/qmutils.h>
#include <qtils.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <uci/uci.h>

/* forward declarations */
static void qmu_attach(struct uci_transport *tr, struct uci *uci);
static void qmu_detach(struct uci_transport *tr);
static void qmu_packet_send_ready(struct uci_transport *tr);
static void qmu_send_raw(struct uci_transport *tr, struct uci_blk *p);

static int qmu_uci_channel_callback(void *cb_data, uint8_t *buf, size_t len);

static struct uci_transport_ops g_transport_qmutils_ops = {
	.attach = qmu_attach,
	.detach = qmu_detach,
	.packet_send_ready = qmu_packet_send_ready,
	.packet_send_raw = qmu_send_raw,
};

static struct uci_transport g_transport_qmutils = {
	.ops = &g_transport_qmutils_ops,
};

struct uci_transport *uci_transport_qmutils_create(int *fd_out)
{
	struct uci_transport_qmutils *transport = NULL;
	int ret;

	/* Allocate resources */
	transport = calloc(1, sizeof(*transport));
	if (!transport) {
		return NULL;
	}

	transport->base = g_transport_qmutils;
	transport->uci_channel = qmu_uci_init(
		(qmchannel_callback)qmu_uci_channel_callback, transport);
	if (!transport->uci_channel) {
		free(transport);
		return NULL;
	}
	/* The returned fd (for opened /dev/uci0) support POLL_RD event. */
	ret = qmchannel_getfd(transport->uci_channel);
	if (ret >= 0)
		*fd_out = ret;
	return &transport->base;
}

void uci_transport_qmutils_destroy(struct uci_transport *tr)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	if (s->uci_buffers) {
		QLOGE("UCI Transport destroyed without being detached!");
	}
	qmu_uci_destroy(s->uci_channel);
	free(s);
}

int uci_transport_qmutils_read(struct uci_transport *tr)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	/* Since this function is called only when POLL_RD event occurs, the
	 * following call will never block and should not fail (except if
	 * channel is closed or signal is received). */
	return qmchannel_read(s->uci_channel);
}

int uci_transport_qmutils_reset(struct uci_transport *tr)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	return qmu_reset(s->uci_channel, false);
}

static void qmu_attach(struct uci_transport *tr, struct uci *uci)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	s->uci_buffers = NULL;
	s->uci_buffers_count = 0;
	s->uci_blks = NULL;
	s->uci_blks_count = 0;
	s->uci = uci;
}

static void qmu_detach(struct uci_transport *tr)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	int warned = 0;
	if (!s->uci) {
		QLOGW("UCI Transport detached without being attached!");
		return;
	}
	QLOGD("UCI Transport used %lu destructible UCI blk.",
	      s->uci_blks_count);
	while (s->uci_blks) {
		struct uci_blk_entry *e = s->uci_blks;
		s->uci_blks = e->next;
		if (!warned && e->db.blk.data) {
			QLOGE("UCI Transport detach with destructible UCI blk not cleaned!");
			warned = 1;
		}
		qfree(e);
	}
	s->uci_blks_count = 0;
	warned = 0;
	QLOGD("UCI Transport used %lu UCI buffer control.",
	      s->uci_buffers_count);
	while (s->uci_buffers) {
		struct uci_buffer *b = s->uci_buffers;
		s->uci_buffers = b->next;
		if (!warned && b->frame) {
			QLOGE("UCI Transport detach with received frame not cleaned!");
			warned = 1;
		}
		qfree(b);
	}
	s->uci_buffers_count = 0;
	s->uci = NULL;
}

static void qmu_packet_send_ready(struct uci_transport *tr)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);
	struct uci_blk *p;
	int r = 0;

	while ((p = uci_packet_send_get_ready(s->uci))) {
		r = qmchannel_write(s->uci_channel, p->data, p->len);
		/* The status given to uci_packet_send_done() shall be 0 if
		 * there is no error. As qmchannel_write() returns the number
		 * of written bytes or a negative error code, we need to
		 * translate it.
		 */
		uci_packet_send_done(s->uci, p, r < 0 ? r : 0);
	}
}

static void qmu_send_raw(struct uci_transport *tr, struct uci_blk *p)
{
	struct uci_transport_qmutils *s =
		qparent_of(tr, struct uci_transport_qmutils, base);

	qmchannel_write(s->uci_channel, p->data, p->len);
}

/* Helper function to get/allocate a struct uci_buffer. */
static struct uci_buffer *qmu_alloc_blk_cb(struct uci_transport_qmutils *s)
{
	struct uci_buffer *cb;

	/* Search avail buffer cb. */
	cb = s->uci_buffers;
	while (cb && cb->frame)
		cb = cb->next;
	/* Allocate one more if needed. */
	if (!cb && s->uci_buffers_count < UCI_TRANSPORT_QMUTILS_MAX_BUFFERS) {
		/* Add one buffer control structure. */
		cb = qcalloc(1, sizeof(*cb));
		if (!cb) {
			QLOGW("UCI Transport cannot allocate buffer control structure!");
			return NULL;
		}
		cb->next = s->uci_buffers;
		s->uci_buffers = cb;
		s->uci_buffers_count++;
	}
	if (!cb) {
		QLOGW("UCI Transport maximum number of buffer control structure reached!");
		return NULL;
	}
	return cb;
}

/* Helper function to release a struct uci_buffer. */
static void qmu_release_blk_cb(struct uci_buffer *cb)
{
	/* Free received buffer. */
	qmchannel_freebuf(cb->frame);
	/* Just mark this cb available in cache. */
	cb->frame = NULL;
}

/* Helper function to get/allocate a struct uci_blk_destructible. */
static struct uci_blk_destructible *
qmu_alloc_blk(struct uci_transport_qmutils *s)
{
	struct uci_blk_entry *p;

	/* Search avail buffer cb. */
	p = s->uci_blks;
	while (p && p->db.blk.data)
		p = p->next;
	/* Allocate one more if needed. */
	if (!p && s->uci_blks_count < UCI_TRANSPORT_QMUTILS_MAX_BLKS) {
		/* Add one new destructible buffer structure. */
		p = qcalloc(1, sizeof(*p));
		if (!p) {
			QLOGW("UCI Transport cannot allocate new destructible buffer!");
			return NULL;
		}
		p->next = s->uci_blks;
		s->uci_blks = p;
		s->uci_blks_count++;
	}
	if (!p) {
		QLOGW("UCI Transport maximum number of destructible buffer reached!");
		return NULL;
	}
	return &p->db;
}

/* Helper function to release a struct uci_buffer. */
static void qmu_release_blk(void *arg, struct uci_blk_destructible *blk)
{
	struct uci_buffer *cb = (struct uci_buffer *)arg;
	/* Mark free to use in cache. */
	blk->blk.data = NULL;
	/* Update buffer control structure according. */
	if (--cb->usage)
		return;
	/* Free */
	qmu_release_blk_cb(cb);
}

static int qmu_uci_channel_callback(void *cb_data, uint8_t *buf, size_t len)
{
	struct uci_transport_qmutils *s =
		(struct uci_transport_qmutils *)cb_data;
	struct uci_buffer *cb;

	/* The qmchannel_read() calls this callback with a full HSSPI packet
	 * which may contains multiple UCI packets. */

	/* Take a free buffer control structure. */
	cb = qmu_alloc_blk_cb(s);
	if (!cb) {
		/* Cannot handle the provided buffer, free it. */
		qmchannel_freebuf(buf);
		return -1;
	}

	/* Setup control structure with provided buffer. */
	cb->frame = buf;
	cb->usage = 0;

	/* Loop on all UCI frame included in provided buffer. */
	while (len >= UCI_PACKET_HEADER_SIZE) {
		size_t uci_msg_len = UCI_PACKET_HEADER_SIZE +
				     uci_packet_hdr_get_payload_size(buf);
		struct uci_blk_destructible *p;

		/* UCI message is truncated! */
		if (len < uci_msg_len)
			break;

		/* Allocate a new uci_blk_destructible. */
		p = qmu_alloc_blk(s);
		if (!p)
			break;

		p->blk.data = buf;
		p->blk.len = uci_msg_len;
		p->blk.next = NULL;
		p->blk.size = len;
		p->blk.total_len = 0;
		p->blk.flags = UCI_BLK_FLAGS_DESTRUCTIBLE;

		p->destructor_arg = cb;
		p->destructor = qmu_release_blk;

		cb->usage++;

		/* Prepare next UCI message. */
		buf += uci_msg_len;
		len -= uci_msg_len;

		/* Handle this UCI message. */
		uci_packet_recv(s->uci, &p->blk);
	}
	if (len) {
		QLOGW("Truncated UCI packet (%d bytes remain)", len);
	}
	if (!cb->usage)
		qmu_release_blk_cb(cb);
	return 0;
}
