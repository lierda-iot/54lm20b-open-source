.. _uwb_integration:

参考应用中的 UWB 集成
#############################################

.. contents::
   :local:
   :depth: 2

本页说明超宽带（UWB）如何集成到 |REPO_NAME| 中：分层架构、Aliro 协议栈如何驱动 ``UltraWideBand`` facade，以及如何选择和构建 Qorvo QM35825 实现。

关于 UWB 如何融入访问控制和基于接近的解锁，请参见 :ref:`wireless_technologies_uwb`。
关于该传输的 Bluetooth LE 侧，请参见 :ref:`aliro_ble_transport`。

架构概述
*********************

UWB 集成遵循分层架构，将 Aliro 协议逻辑与硬件特定实现分离。
下图展示了基于 Qorvo QM35825 模块的示例实现，该模块可以替换为任何兼容的 UWB IC。

.. code-block:: none

   ┌───────────────────────────────────────┐
   │ Aliro stack                           │
   │ (protocol and session state machines) │
   └─────────────┬─────────────────────────┘
                 │  Aliro stack interface
   ┌─────────────▼─────────────────────────┐
   │ Application glue                      │
   │ (interface_impl, AccessManager, main) │
   └─────────────┬─────────────────────────┘
                 │  UltraWideBandInstance()
   ┌─────────────▼─────────────────────────┐
   │ UltraWideBand facade                  │
   │ (subsys/aliro/uwb/uwb.cpp)            │
   └─────────────┬─────────────────────────┘
                 │  private methods prefixed with '_'
   ┌─────────────▼─────────────────────────┐
   │ UltraWideBandImpl                     │
   │ (example: qm35_impl)                  │ ← replaceable with custom driver integration
   └─────────────┬─────────────────────────┘
                 │  vendor SDK and SPI/GPIO
   ┌─────────────▼─────────────────────────┐
   │ UWB module                            │
   │ (example: Qorvo QM35825)              │ ← any Aliro-capable UWB radio
   └───────────────────────────────────────┘

Aliro 协议栈从不包含 UWB 驱动程序头文件。
所有硬件访问都通过 ``UltraWideBand`` facade（:file:`subsys/aliro/uwb/uwb.h` 和 :file:`subsys/aliro/uwb/uwb.cpp`）进行，该 facade 转发到供应商特定的 ``UltraWideBandImpl`` 类。
参考应用将 Aliro 协议栈、facade 和 :ref:`aliro_access_manager` 连接在一起。

Aliro 协议栈交互
=======================

当 Bluetooth LE + UWB 传输启用时，Aliro 协议栈和你的实现通过 :file:`applications/*/src/aliro/interface_impl/` 中的接口函数以及 :file:`applications/*/src/main.cpp` 中在 ``AliroInit()`` 之前注册的回调来交换数据。

.. list-table::
   :header-rows: 1
   :widths: 18 38 44

   * - 方向
     - 接口调用
     - 操作
   * - 入站
     - ``Aliro::Interface::Uwb::HandleBleMessage()``
     - 将 UWB 设置流量（通过 Bluetooth LE 的 M1–M4 消息）转发到 ``UltraWideBandInstance().HandleBleMessage()``。
   * - 入站
     - ``Aliro::Interface::Session::StartRangingSession()``
     - 委托给 Access Manager，后者在 URSK、session ID 和 protocol version 可用后调用 ``UltraWideBandInstance().ConfigureRangingSession()``。
   * - 出站
     - ``mRangingData``
     - 将距离样本交付给 ``AccessManager::HandleRangingSessionData()``。
   * - 出站
     - ``mRangingSessionStateChanged``
     - 向 ``AccessManager::HandleRangingSessionStateChanged()`` 报告会话生命周期转换。
   * - 出站
     - ``mBleMessageTransmit``
     - 通过 ``AliroStack::SendBleMessage()`` 经 Bluetooth LE 发送 UWB 设置响应。

Access Manager 根据其访问策略评估报告的距离，以决定何时解锁和重新上锁。
关于完整的协议栈接口契约和移植工作流，请参见 :ref:`uwb_custom_integration`。
关于序列图，请参见 :ref:`aliro_application_interactions`。

示例 UWB 实现（Qorvo QM35825）
******************************************

.. note::

   |QM35_EXPERIMENTAL_NOTE|

|REPO_NAME| 在 :file:`subsys/aliro/uwb/qm35_impl/` 中为 Qorvo QM35825 UWB SoC 包含一个示例 ``UltraWideBandImpl``。
它通过 ``aliro_uwb_adapter`` 库将 Aliro UWB 会话语义映射到 Qorvo 固件。
该库以及 Cherry、QOSAL 和 qmrom 组件由 `qm35-aliro-sdk <qm35-aliro-sdk_>`_ 仓库提供。
该实现维护一个活动会话列表，使每个 Aliro Bluetooth LE 会话映射到自己的 UWB 测距会话。

可选的 QM35 功能（如前/后消歧）记录在 :ref:`uwb_disambiguation` 中。

通过应用 ``uwb_qm35`` snippet（设置 ``CONFIG_QM35_UWB_ALIRO_ZEPHYR``）启用 Qorvo QM35 实现。
这要求你的工作区中包含 `qm35-aliro-sdk <qm35-aliro-sdk_>`_ 仓库；请参见 :ref:`aliro_qm35_sdk_repository`。

该 snippet 还会启用：

* Bluetooth LE + UWB 传输（``CONFIG_DOOR_LOCK_BLE_UWB``）。
* 平台 UWB 模块（``CONFIG_DOOR_LOCK_ALIRO_UWB``）和 Aliro 协议栈 UWB 支持（``CONFIG_NCS_ALIRO_BLE_UWB``）。
* 通过 SPI 连接 UWB 模块的板级 overlay。

Qorvo QM35 实现在 nRF5340 和 nRF54LM20 SoC 上受支持。
关于受支持的 UWB 模块、扩展板和接线，请参见 :ref:`hw_requirements_uwb_module`。

构建时实现选择
===================================

构建在 :file:`subsys/aliro/uwb/CMakeLists.txt` 中选择 UWB 实现：

.. code-block:: cmake

   if(CONFIG_QM35_UWB_ALIRO_ZEPHYR)
     add_subdirectory(qm35_impl)    # Qorvo example implementation
   else()
     add_subdirectory(custom_impl)  # Starting point for a third-party radio
   endif()

共享的 ``UltraWideBand`` facade（:file:`uwb.cpp`）始终会被构建。
只会编译和链接一个 ``UltraWideBandImpl``（来自 :file:`qm35_impl/` 或 :file:`custom_impl/`）。

集成第三方 UWB 无线电
***********************************

当 Qorvo Kconfig 选项被禁用时，构建会选择 :file:`subsys/aliro/uwb/custom_impl/` 中的骨架。
其方法返回 ``-ENOSYS``，允许参考应用在不进行测距的情况下构建。

将桩 ``UltraWideBandImpl`` 方法替换为对供应商驱动程序或 SDK 的调用。
关于完整的移植指南、Kconfig 检查清单和推荐的调通顺序，请参见 :ref:`uwb_custom_integration`。

相关文档
*********************

* :ref:`wireless_technologies_uwb` — 附加组件中的 UWB、访问策略和子页面概述。
* :ref:`uwb_custom_integration` — 移植第三方 UWB 模块。
* :ref:`uwb_disambiguation` — QM35 前/后检测（可选）。
* :ref:`aliro_application_interactions` — UWB 会话建立的序列图。
* :ref:`hw_requirements_uwb_module` — 受支持的模块、扩展板和接线。