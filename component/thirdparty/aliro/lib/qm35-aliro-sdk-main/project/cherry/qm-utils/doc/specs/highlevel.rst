================
 High-level API
================

The high-level API provides an easy way for application to receive specific
data stream from QM firmware.

The high-level API is organized per type of expected data stream the application
want to receive.


Common API
==========

The following common API is available for all stream types. The `TYPE` can be
 `Qtrace`, `core dump`, `logs` or `UCI` in the following declarations:

.. code-block:: C

   qmhandle qmu_TYPE_init(qmchannel_callback cb, void *cb_data);
   int qmu_TYPE_start(qmhandle hnd);
   int qmu_TYPE_destroy(qmhandle hnd);

The following low-level API functions can be called by the application on
any ``qmhandle``:

.. code-block:: C

   int qmchannel_getfd(qmhandle hnd);
   int qmchannel_getpollevent(qmhandle hnd);
   int qmchannel_setbuf(qmhandle hnd, void *buf, size_t len);
   int qmchannel_read(qmhandle hnd);

This is especially useful for application which want to use ``poll()`` or
``select()`` API or to configure the maximum buffer size the application can
handle.

``qmu_TYPE_init``
-----------------

Instantiate a new channel for the given `TYPE` and return the corresponding
``qmhandle`` pointer.

The application must poll the file descriptor and call the ``qmchannel_read()``
function manually or start the thread by calling ``qmu_TYPE_start()``.

The underlying file descriptor and poll event type can be retrieved by the
application by calling the ``qmchannel_getfd()`` and ``qmchannel_getpollevent()``
functions after this function has returned a valid handle.

``qmu_TYPE_start``
------------------

This function create a new thread that calls ``qmchannel_read()`` in a loop.

When some data is read, the low-level type specific callback is called and in
turn, the application provided callback is called.

``qmu_TYPE_destroy``
--------------------

Kill running thread if one started by ``qmu_TYPE_start()`` then destroy the
specified instance.

Qtrace API
==========

The following functions are implemented for the Qtrace stream:

.. code-block:: C

   qmhandle qmu_qtrace_init(qmchannel_callback cb, void *cb_data);
   int qmu_qtrace_start(qmhandle hnd);
   int qmu_qtrace_destroy(qmhandle hnd);
   int qmu_qtrace_set_level(qmhandle hnd, int module, int level);
   int qmu_qtrace_set_state(qmhandle hnd, enum qtrace_state state);

The ``qmu_qtrace_init()`` function instantiates a new ``qmchannel`` for Qtrace
stream. Every Qtrace dump packets received by the channel is forwarded to the
application.

.. note::

   It is left to the application the job to extract and/or decode the received
   Qtrace packets, by using the ``qtrace_reader`` and ``qtrace_extrator`` APIs
   provided by the Qtrace library.

Core dump API
=============

The following functions are also implemented for the Qtrace stream:

.. code-block:: C

   qmhandle qmu_coredump_init(qmchannel_callback cb, void *cb_data);
   int qmu_coredump_start(qmhandle hnd);
   int qmu_coredump_destroy(qmhandle hnd);
   int qmu_coredump_force(qmhandle hnd);

The ``qmu_coredump_init()`` function instantiates a new ``qmchannel`` for core dump
stream reception. If no buffer size limit is given by the application using the
``qmchannel_setbuf()`` function, the whole core dump is collected in one
dynamically allocated buffer and the application receives the whole core dump
in one call of the provided application callback.

If the application need to receive small chunks of core dump (for example in 1 kB
chunks), the application callback is called for all chunks, allowing application
to send these chunks over network or compress them.

Once all core dump chunks are received, the ``ACK`` (or ``NAK``) packet is
automatically sent by the ``coredump_handle_data()`` callback.

When a new core dump is received, any previous unfinished core dump is discarded.
If application wanted to receive core dump in chunks, the application callback is
called with a ``NULL`` buffer.

If thread mode isn't used and application use ``poll()`` and direct call to
``qmchannel_read()``, the application MUST manage by itself the core dump reception
timeout. If thread mode is used, the ``coredump_thread()`` manages timeout by
itself.

.. note::

   If the QM firmware sends encrypted core dump, no compression can be applied.
   Compression should happen before encryption for better performance.


Miscellaneous API
=================

The following functions are also implemented for any channels over the UCI
char device:

.. code-block:: C

   int qmu_reset(qmhandle hnd);
   int qmu_fwupdate(qmhandle hnd, char *name, bool force);

Flashing API
============

Since the QM boot ROM uses the same HSSPI STC protocol as the QM firmware, it
does not require a specific API to implement flashing. Communication is done via
the common API on an HSSPI channel (UL = 0).

However, the following API is required when the QM357xx firmware updater is
used, as it does not comply with the HSSPI STC protocol:

.. code-block:: C

   int qmu_disable_irq(qmhandle hnd);
   int qmu_enable_irq(qmhandle hnd);
   int qmu_wait_for_irq_line(qmhandle hnd, int timeout_ms);
   int qmu_raw_transfer(qmhandle hnd, void *tx_buf, void *rx_buf, size_t rx_len);

Implementations
===============

The high-level API is implemented in the following files.

``include/qmutils/qmutils.h``
-----------------------------

Declares all high-level API functions. For example:

.. code-block:: C

   enum qtrace_state{
	QTRACE_STATE_OFF = 0,
	QTRACE_STATE_ON = 1,
	QTRACE_STATE_TRIG_ERROR = 2,
   };

   qmhandle qmu_qtrace_init(qmchannel_callback cb, void *cb_data);
   int qmu_qtrace_start(qmhandle hnd);
   int qmu_qtrace_destroy(qmhandle hnd);
   int qmu_qtrace_set_level(qmhandle hnd, int module, int level);
   int qmu_qtrace_set_state(qmhandle hnd, enum qtrace_state state);

   qmhandle qmu_coredump_init(qmchannel_callback cb, void *cb_data);
   int qmu_coredump_start(qmhandle hnd);
   int qmu_coredump_destroy(qmhandle hnd);
   int qmu_coredump_force(qmhandle hnd);

   int qmu_reset(qmhandle hnd);
   int qmu_fwupdate(qmhandle hnd, char *name);


``src/qtrace.c``
----------------

This file implements all the Qtrace specific functions. It also declares the
required structure to handle the required protocol processing.

At least, the following functions must be implemented and used by the public
API:

.. code-block:: C

   static int qtrace_handle_data(void *priv, void *buf, size_t len);

This function is called by ``qmchannel_read()`` with received data. It forwards
them to the application.

As the Qtrace stream does not require specific processing, it can used the default
generic thread function ``qmchannel_thread()``.
For example, it should look similar to this template:

.. code-block:: C

   /*
    * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
    * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
    */

   #include "qmutils/qmchannel.h"
   #include "qmchannel_priv.h"

   struct qtrace_channel {
   	qmchannel_callback app_cb;
   	void *app_cb_data;
   	pthread_t pid;
   	struct qmchannel ll;
   };

   static int qtrace_handle_data(void *priv, void *buf, size_t len);

   qmhandle qmu_qtrace_init(qmchannel_callback cb, void *cb_data)
   {
   	struct qtrace_channel *ch;
   	int ret;

   	ch = calloc(1, sizeof(*ch));
   	if (!ch)
   		return NULL;
   	ch->app_cb = cb
   	ch->app_cb_data = cb_data;
   	/* ... */
   	ret = qmchannel_init(&ch->ll, QMCHANNEL_TYPE_QTRACE,
   	                     qtrace_handle_data, ch);
   	if (ret) {
   		free(ch);
   		return NULL;
   	}

   	return &ch->ll;
   }

   int qmu_qtrace_start(qmhandle hnd) {
   	struct qtrace_channel *ch;
   	int ret;
   	ch = container_of(hnd, struct qtrace_channel, ll);
   	ret = pthread_create(&ch->pid, NULL, qmchannel_thread, hnd);
   	/* ... */
   	return ret;
   }


Please note the ``hnd`` parameter is converted back to correct struct by using
the ``container_of()`` macro.

``src/coredump.c``
------------------

Implements all the core dump specific functions.

At least, the following functions must be implemented and used by the public
API:

.. code-block:: C

   static int coredump_handle_data(void *priv, void *buf, size_t len);
   static void *coredump_thread(void *param);

The ``coredump_handle_data()`` function is called by ``qmchannel_read()`` with
received data. It forwards them to the application when required. It should be
called also when a timeout occurs. It process the received packet to detect
a new core dump is coming, stores the expected checksum and size in ``struct
coredump_channel`` and calculates the absolute timeout time.
Since the core dump stream requires specific processing, it cannot use the default
generic thread function ``qmchannel_thread()``. So the ``coredump_thread()``
function must be defined. It uses ``poll()`` with absolute timeout to wait for
new packet and calls ``coredump_handle_data()`` with NULL buffer in case of
timeout.

For example, it should look similar to this template:

.. code-block:: C

   /*
    * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
    * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
    */

   #include "qmutils/qmchannel.h"
   #include "qmchannel_priv.h"

   struct coredump_channel {
   	qmchannel_callback app_cb;
   	void *app_cb_data;
   	pthread_t pid;
   	struct timespec start;
   	unsigned length;
   	unsigned checksum;
   	struct qmchannel ll;
   };

   static int coredump_handle_data(void *priv, void *buf, size_t len) {
   	struct coredump_channel *ch = (struct coredump_channel *)priv;
   	char *pkt = (char *)buf;
   	if (pkt[0] == 0) {
    	/* TODO: handle header packet */
   	} else {
    	/* TODO: handle body packet */
   	}
   }

   /* ... */

``src/common.c``
----------------

Implements all functions not bound to a specific channel type. For example
``qmu_reset()`` and ``qmu_fwupdate()`` which call ``qmchannel_ioctl()``.
