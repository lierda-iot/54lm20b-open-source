==============
 Introduction
==============

The QM-Utils Library provides the required API for an application to use the
ABI files provided by the QM35 host driver.

This library provides APIs for the following operations:

- Receive Qtrace dump packets from the QM firmware
- Send commands to Qtrace backend in the QM firmware to change dump configuration
- Reset the QM (using the driver IOCTL)
- Force QM firmware upgrade (using the driver IOCTL)
- Receive core dumps from the QM firmware and acknowledge them
- Trigger a core dump in QM firmware
- And more.

The provided functions are split in two parts. The first part is the low-level
part which implements the required functions to deal with multichannel char
device, the direct bypass API access or the sysfs files.

The high-level part provides application the possibility to setup a callback
to receive data and automatically do the protocol required steps when needed.

For example, when a core dump is received, the last core dump packet must be
acknowledged to ensure the QM firmware won't retry to send it.

.. drawio-figure:: userspace_architecture.drawio
   :name: linux_architecture
   :page-index: 0
   :align: center
   :scale: 100%

   QM-Utils Library in the whole Linux system


This QM-Utils library can also be used in a Embedded Zephyr application, which
use for instance the QM35 driver common APIs and a specific SPI transport
implementation. The bypass API provided by the driver allows the application
to communicate with the device.

.. drawio-figure:: userspace_architecture.drawio
   :name: embedded_architecture
   :page-index: 1
   :align: center
   :scale: 100%

   QM-Utils Library in an embedded application
