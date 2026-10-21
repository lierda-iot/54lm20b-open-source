===============
 Low-level API
===============

The low-level API is the API that implements basic operations for a
communication channel. Multiple implementations can be made.

The first implementation is using the multichannel support of the UCI char
device. By default ``/dev/uci0`` is used but the path is configurable using
``qmchannel_setup()``.

Other implementations can be made to provide the same capability over direct
calls to bypass API, to use on embedded host where the Linux driver's common
transport API can be used. As the port of Linux driver to embedded target does
not expose the UCI char device, the exported bypass API can be used.

Last possible implementation is to use the exposed sysfs files for the core
dumps and Qtrace.

Enumerations and types
======================

The multichannel API uses a pointer to an opaque ``struct qmchannel`` as
principal argument to all low-level API. Content of this structure is defined
only in a private header file ``src/qmchannel_priv.h`` to allow high-level API to
include it in there own private control structures.

The ``qmhandle`` type is used in all defined API, this low-level API below and
also the high-level API in the next section.
See below the minimum definition of the ``struct qmchannel`` and required types:

.. code-block:: C

   enum qmchannel_type {
   	QMCHANNEL_TYPE_RESERVED_HSSPI,
   	QMCHANNEL_TYPE_BOOTLOADER,
   	QMCHANNEL_TYPE_UCI,
   	QMCHANNEL_TYPE_COREDUMP,
   	QMCHANNEL_TYPE_LOG,
   	QMCHANNEL_TYPE_QTRACE,
   	QMCHANNEL_TYPE_MAX
   };

   typedef int (*qmchannel_callback)(void *cb_data, void *buf, size_t len);

   struct qmchannel {
   	enum qmchannel_type type;
   	qmchannel_callback cb;
   	void *cb_data;
   	char *buffer;
   	size_t buffer_size;
   	int fd;
   };
   typedef struct qmchannel *qmhandle;

Functions
=========

The following functions are mostly private and implement low-level access to the
channel. These functions are called by the high-level API only and should not be
available to the application.

The ``qmhandle hnd`` pointer is always allocated by high-level function
inside their own private structure. High-level functions should use the
``container_of()`` macro to retrieve the address of their private structure.

.. code-block:: C

   int qmchannel_setup(...);
   int qmchannel_init(qmhandle hnd, enum qmchannel_type type,
                      qmchannel_callback cb, void *cb_data);
   int qmchannel_close(qmhandle hnd);
   int qmchannel_getfd(qmhandle hnd);
   int qmchannel_getpollevent(qmhandle hnd);
   int qmchannel_setbuf(qmhandle hnd, void *buf, size_t len);
   int qmchannel_read(qmhandle hnd);
   int qmchannel_write(qmhandle hnd, void *buf, size_t len);
   int qmchannel_ioctl(qmhandle hnd, unsigned long request, char *argp);

   void *qmchannel_allocbuf(size_t size);
   int qmchannel_freebuf(void *buf);

These functions implement the bare minimum to allow high-level functions to
open the channel and initialize all required field depending on the
implementation.

See description in chapters below.

``qmchannel_setup``
-------------------

Setup low-level API. Parameter is implementation specific.

``qmchannel_init``
------------------

Initialize the given ``qmhandle`` for the specified channel type.

For example, the multichannel implementation of ``qmchannel_init()`` does:

- Open the ``/dev/uci0`` char device by default,
- get the current selected channel,
- if not the requested type, switch to the correct type using the IOCTL
- and install the receive callback function and associated private data.

The sysfs implementation (to be done later) does instead:

- Retrieve sysfs path of the QM device associated to the /dev/uci0 char device,
- open the correct sysfs file according the selected channel (``coredump``,
  ``qtrace``, ``fwlogs``).
- and install the receive callback function and associated private data.

If any error occurs, returns a negative error number.

``qmchannel_close``
-------------------

Close underlying file descriptor. Channel must be reinitialized.

``qmchannel_getfd``
-------------------

This function returns the file descriptor to allow application to use single
threaded architecture with non-blocking read.

``qmchannel_getpollevent``
--------------------------

This function returns the expected poll event to monitor to receive data. Some
implementation just returns ``POLLIN``. Other implementation may need to
return something else. For example, sysfs files required to poll for
``POLLPRI|POLLERR`` events.

``qmchannel_setbuf``
--------------------

Set the buffer used to read available data. The buffer is then used for all
read operation by ``qmchannel_read()`` and given as buffer parameter when the
provided callback is called.

If this function isn't used, a new buffer is allocated in ``qmchannel_read()``
by calling ``qmchannel_allocbuf()`` and given to the application through the
callback. The application takes ownership of the buffer and must call the
``qmchannel_freebuf()`` to free it later.

This function may be called to set the maximum buffer size without setting
the buffer itself when ``buf`` parameter is `NULL`.

.. note::

   Buffer ownership is subject to change to take care of specific use case, for
   example with core dump.

``qmchannel_read``
------------------

Called by the thread created by the high-level API or if an event was detected
when single-threaded mode is required. It reads the available data and gives it
to the high-level API by calling provided callback.

``qmchannel_write``
-------------------

This function allows the high-level API to send data back to the QM firmware
to be able to acknowledge received data (core dump) and configure something (Qtrace).

Call is synchronous from caller perspective. So provided buffer is kept by
the caller. This API just has temporary access to it.

``qmchannel_ioctl``
-------------------

Execute an IOCTL on the underlying file descriptor. This may result in error
if a bad ``qmhandle`` is used.

For example, if sysfs implementation is used, only a ``qmhandle`` with UCI
channel type can be used for reset or firmware update ioctls.

If multichannel implementation is used, all channel type can be used for
the UCI char device ioctls.

Implementations
===============

These low-level API must be implemented in a single file with the structure
defined in a private header files, selected by conditional compilation flags.

See below expected files organisation for low-level API implementation.

All files must start with the correct license identifier like this one:

.. code-block:: C

   /*
    * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
    * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
    */

All header files must include the following pragma:

.. code-block:: C

   #pragma once

``include/qmutils/qmchannel.h``
-------------------------------

Declare all low-level functions. It must not declare the ``struct qmchannel``.
Only forward declaration of this structure is needed to declare the functions.

``src/qmchannel_priv.h``
------------------------

Private header file included by high-level API implementation files to select
the correct definition of the ``struct qmchannel`` to allow using it as field
in private high-level API structures.

Implementation example:

.. code-block:: C

   #if defined(QMCHANNEL_USE_SYSFS)
   #include "qmchannel_sysfs.h"
   #elif defined(QMCHANNEL_USE_BYPASS)
   #include "qmchannel_bypass.h"
   #else /* Fallback to multichannel implementation. */
   #include "qmchannel_multichannel.h"
   #endif

It uses the preprocessor symbols defined by the ``CMakeList.txt``.

``src/qmchannel_multichannel.h``
--------------------------------

Defines the ``struct qmchannel`` for the multichannel implementation.

``src/qmchannel_sysfs.h``
-------------------------

Defines the ``struct qmchannel`` for the sysfs implementation.

``src/qmchannel_bypass.h``
--------------------------

Define the ``struct qmchannel`` for the bypass implementation (for embedded target).

``src/multichan.c``
-------------------

This file implements all the low-level ``qmchannel`` API for the multichannel UCI
char device (supported from the tag `R2.0.0` of the driver).

``src/sysfs.c``
---------------

This file implements all the low-level ``qmchannel`` API for the sysfs files
exposed by optional modules `qm35_logs.ko` and `qm35_coredump.ko` (supported
from the tag `R1.9.0` of the driver).

This allows application using this library to work also with previous
driver.

``src/bypass.c``
----------------

This file implements all the low-level ``qmchannel`` API for the bypass API
exposed by the ``qm35_bypass.c`` source module of the modular driver.
