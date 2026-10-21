libqmrom Architecture
=====================

Context
-------

``libqmrom`` is a library to interact with the boot ROM of Qorvo devices. It is
used, among other things, to flash a firmware image on a device.

The main clients of the library are the QSoC-Flash command-line tool and the
Android HAL.

Architecture Overview
---------------------

The library is divided into three layers. Each layer defines an API (green boxes
in `Architecture Overview`_), which is used by the upper layer, and implemented
by several drivers (orange boxes in `Architecture Overview`_), through a
structure defining basic operations for the layer. These implementation rely in
turn on the API defined by the lower layer.

The layers are:

- ``qmrom``: The API that interacts with the boot ROM command mode of Qorvo
  devices. There is one implementation per boot ROM generation.
- ``qmrom_hsspi``: The API that implements the transport protocol used to
  communicate with the device. There are two implementations: one using the
  ``qmrom_spi`` API to access SPI interfaces, and another one using the
  ``qm-utils`` library to access the UCI character device.
- ``qmrom_spi``: The API that implements the basic hardware operations for the
  various SPI interfaces. There are several implementations, one for each family
  of SPI interfaces.

.. drawio-figure:: architecture_overview.drawio
   :name: Architecture Overview

   ``libqmrom`` Architecture Overview

``qmrom`` Layer
---------------

This layer defines functions that leverage the commands available in the boot
ROM of Qorvo devices. This includes getting device information, flashing the
firmware, unlocking debugging features, and provisioning the device.

``qmrom`` API
~~~~~~~~~~~~~

.. kernel-doc:: /src/qmrom.c

``qmrom`` Operations Structure
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. kernel-doc:: /src/qmrom_priv.h
   :symbols: qmrom_ops

``qmrom_hsspi`` Layer
---------------------

This layer defines the functions that implement the transport protocol used to
communicate with the device using a file-like interface. This includes
``poll()``, ``read()``, and ``write()`` functions.

``qmrom_hsspi`` API
~~~~~~~~~~~~~~~~~~~

.. kernel-doc:: /include/qmrom_hsspi.h

.. kernel-doc:: /src/qmrom_hsspi.c

``qmrom_hsspi`` Operations Structure
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. kernel-doc:: /src/qmrom_hsspi_priv.h
   :symbols: qmrom_hsspi_ops

``qmrom_spi`` Layer
-------------------

This layer defines the functions that implement the basic hardware operations of
SPI interfaces. These include performing full-duplex SPI transfers, setting the
clock frequency, and reading and manipulating the device's I/O lines.

Although the API is defined in the ``libqmrom`` library, implementations of
`qmrom_spi_ops`_ reside outside its repository, as part of the QSoC-Flash tool
and kernel drivers.

``qmrom_spi`` API
~~~~~~~~~~~~~~~~~

.. kernel-doc:: /src/qmrom_spi.c

``qmrom_spi`` Operations Structure
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. kernel-doc:: /include/qmrom_spi.h
   :symbols: qmrom_spi_ops
