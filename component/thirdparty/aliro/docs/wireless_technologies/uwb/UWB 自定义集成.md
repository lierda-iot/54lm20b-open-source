.. _uwb_custom_integration:

集成第三方 UWB 芯片
##################################

.. contents::
   :local:
   :depth: 2

本指南说明如何将来自 Qorvo 以外供应商的 UWB 无线电集成到 |REPO_NAME| 和 Aliro 协议栈中。
本仓库随附的 Qorvo QM35825（QM35）实现是一个示例集成——它展示了一种将 Aliro 会话语义映射到供应商 SDK 的方式，但并非唯一受支持的硬件路径。

关于参考 QM35825 架构和协议栈交互，请参见 :ref:`uwb_integration`。

.. _uwb_custom_integration_prerequisites:

前提条件
*************

在开始移植之前，请确保你了解工作范围，并已准备好所需组件。

本指南假定你熟悉以下内容：

* Aliro 规范 — 特别是 Bluetooth LE 消息布局（Protocol Header、Message ID、Length、Payload）以及测距会话建立流程（M1-M4 交换）。
  若干集成点要求你原样转发完整的 Aliro 消息，因此对该布局有可用的理解至关重要。
  相关序列图请参见 :ref:`aliro_application_interactions`。
* 附加组件中使用的 Facade 模式 — 平台代码将稳定的公共 API（``UltraWideBand``）与供应商特定实现（``UltraWideBandImpl``）分离。
  你只需实现私有方法；不要修改 facade 或协议栈接口接线。
  详情请参见 :ref:`uwb_custom_integration_door_lock_addon`。
* nRF Connect SDK 和 Zephyr 构建系统 — 你通过 Kconfig 选项配置移植，并调整一到两个 CMake 文件。

供应商 SDK 要求
=======================

你的 UWB 芯片及其驱动程序或 SDK 必须能够提供以下能力，Aliro 协议栈和参考 ``AccessManager`` 依赖这些能力：

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - 能力
     - 必需
     - 说明
   * - 基于 URSK、session ID 和 protocol version 的测距会话配置
     - 是
     - 协议栈从 Bluetooth LE 会话中提取这些值，并将它们传递给 ``ConfigureRangingSession()``。
       你的 SDK 必须接受外部提供的 URSK，而不是生成自己的密钥材料。
   * - 距离报告
     - 是
     - 你通过 ``mRangingData`` 回调交付距离样本。
       参考 ``AccessManager`` 期望一个以厘米为单位的 16 位大端值，但你可以在实现中进行转换，或覆盖提取逻辑。
   * - 会话生命周期事件
     - 是
     - 你的驱动程序必须发出会话状态转换信号（例如，测距已开始、已暂停或已销毁），以便你通过 ``mRangingSessionStateChanged`` 转发它们。
   * - 转发不透明的 UWB 设置消息
     - 是
     - 在设置期间，供应商协议栈必须接受并生成 Aliro Bluetooth LE 消息内携带的 UWB 相关载荷，而无需直接访问链路。
   * - 多个并发会话
     - 推荐
     - 如果你的硬件支持同时连接多个 User Device，你的实现必须将每个 ``ConnectionHandle`` 映射到单独的供应商会话上下文。
   * - Bluetooth LE/UWB 时间同步
     - 可选
     - 仅当你的供应商要求在 Bluetooth LE 连接后进行显式时间对齐时，才实现 ``BleTimeSync()``。

如果你的 SDK 无法满足某一项必需能力，则对应的 Aliro 测距流程无法完成，协议栈可能会终止 Bluetooth LE 会话。

起点
==============

:file:`subsys/aliro/uwb/custom_impl/` 目录是你移植的起点。
它包含骨架文件 :file:`uwb_impl.h` 和 :file:`uwb_impl.cpp`，其方法返回 ``-ENOSYS``。

当 QM35 Kconfig 选项被禁用时，构建系统会自动选择此目录，因此你可以在编写任何供应商代码之前构建、链接并运行参考应用。
这是 :ref:`移植工作流 <uwb_custom_integration_sequence>` 第一步的基础。

要确认你的环境已就绪，请使用 :ref:`特定选项设置 <uwb_custom_integration_door_lock_addon>` 构建一个参考应用，并验证其能够链接并记录 ``UWB is not implemented``。

解决方案架构
*********************

你的代码位于 ``UltraWideBandImpl`` 中，它在面向 Aliro 的 API 与你的供应商驱动程序或 SDK 之间进行转换。
要详细了解 Aliro 协议栈与应用之间的交互，请参见 :ref:`aliro_application_interactions` 文档页面。

下表总结了每个层、其在代码库中的位置及其职责。
后续章节将移植分为协议栈集成和应用集成，以便你可以独立实现和测试每个部分。

.. list-table::
   :header-rows: 1

   * - 组件
     - 位置
     - 职责
   * - Aliro 协议栈状态机
     - nRF Connect SDK Aliro 协议栈（预编译二进制库）
     - 进入 ``UwbRanging`` 状态，将 UWB Ranging Service 和 Notification/Ranging Bluetooth LE 消息委托给 ``Interface::Uwb::HandleBleMessage()``（完整 Aliro 消息缓冲区），并通过 ``Interface::Session::StartRangingSession()`` 请求创建测距会话。
   * - ``Interface::Uwb``
     - :file:`include/aliro/interface.h`
     - 入站 Bluetooth LE/UWB 流量的单一协议栈入口点。
       协议栈仅将 UWB Ranging Service 和 Notification/Ranging 消息作为完整 Aliro 消息转发。
   * - ``Interface::Session``
     - :file:`include/aliro/interface.h`
     - 当协议栈具有 URSK 和 session ID，并且需要平台配置硬件测距时，调用 ``AccessManager::StartRangingSession()``。
       因此，``AccessManager`` 会调用 ``UltraWideBandInstance().ConfigureRangingSession()``。
   * - ``UltraWideBand`` facade
     - :file:`subsys/aliro/uwb/uwb.h`, :file:`subsys/aliro/uwb/uwb.cpp`
     - 应用使用的稳定公共 API；转发到私有 ``UltraWideBandImpl`` 方法。
   * - ``UltraWideBandImpl``
     - :file:`subsys/aliro/uwb/custom_impl/`（你的代码）或 :file:`qm35_impl/`（示例）
     - 供应商特定驱动程序和 SDK 粘合层、会话簿记以及回调调用。
   * - ``AccessManager``
     - :file:`applications/*/src/aliro/access_manager/`
     - 通过评估距离阈值、决定解锁和上锁操作以及处理 UWB 会话生命周期来应用访问策略。
   * - 应用 ``main``
     - :file:`applications/*/src/main.cpp`
     - 在 ``AliroInit()`` 之前注册 UWB 回调并初始化模块。

集成步骤
*****************

第三方 UWB 芯片的集成包括以下步骤：

#. :ref:`与 Aliro 协议栈集成 <uwb_custom_integration_aliro_stack>`
#. :ref:`与门锁附加组件集成 <uwb_custom_integration_door_lock_addon>`

完成这两个步骤后，请遵循 :ref:`推荐的调通顺序 <uwb_custom_integration_sequence>`，以增量方式实现并验证移植。

.. rst-class:: numbered-step

.. _uwb_custom_integration_aliro_stack:

与 Aliro 协议栈集成
*********************************

Aliro 协议栈保持供应商无关。
它从不包含特定的 UWB 驱动程序头文件。
所有硬件访问都通过应用树中实现的两个接口函数进行。

协议栈接口契约
========================

当 ``CONFIG_NCS_ALIRO_BLE_UWB`` Kconfig 选项启用时（当选择 ``CONFIG_DOOR_LOCK_BLE_UWB`` Kconfig 选项时自动启用），协议栈期望以下实现（由相同的 Kconfig 符号保护）：

.. list-table:: 
   :header-rows: 1
   :widths: 25 30 45

   * - 函数
     - 调用时机
     - 契约与行为
   * - ``Aliro::Interface::Uwb::HandleBleMessage()``
     - 在收到 UWB Ranging Service 消息以及带有 Ranging Message ID 的 Notification 消息时。
     - ``data`` 缓冲区是完整的 Aliro 消息，而不是裸载荷。
       它必须按顺序包含：Protocol Header（1 字节）、Message ID（1 字节）、Length（16 位，大端，载荷大小）和 Payload —— 即 Aliro 规范中的 Aliro Bluetooth LE 消息布局。
       ``length`` 参数是该完整消息的总字节数（四字节头加载荷）。
       你的实现应将此缓冲区原样传递给供应商协议栈（Qorvo 示例将完整消息复制到 ``aliro_uwb_session_message_handle()``）。
       成功时返回 ``0``，失败时返回负的 ``errno`` 值。
       取决于 Aliro 会话状态机的内部状态，此函数返回的任何错误最终都可能导致协议栈终止 Bluetooth LE 会话。
   * - ``Aliro::Interface::Session::StartRangingSession()``
     - 当协议栈进入 ``UwbRanging`` HSM 状态时，在从 Bluetooth LE 会话中提取 ``sessionId``、``ursk`` 和 ``protocolVersion`` 之后。
     - 委托给 ``AccessManager``，后者最终调用 ``UltraWideBandInstance().ConfigureRangingSession()``。

这两个函数在 :file:`applications/*/src/aliro/interface_impl/` 目录下都有参考实现。
以下示例展示了 :file:`interface_impl/uwb.cpp` 中的参考 ``HandleBleMessage()`` 实现：

.. code-block:: cpp

   return ::Aliro::Uwb::UltraWideBandInstance()
       .HandleBleMessage(data, length, sessionContext);

.. note::

   在大多数移植中，你只需调整 :file:`uwb_impl.cpp`（以及 :file:`uwb_impl.h`）。
   通常不需要修改 :file:`interface_impl/uwb.cpp` 或 :file:`interface_impl/session.cpp`。
   保持该接线不变，并在 ``UltraWideBandImpl::_ConfigureRangingSession()`` 中实现测距设置。

出站路径：UWB 与 Bluetooth LE 互操作
===================================================

当你的 UWB 协议栈需要向 User Device 发送响应时（例如 M1 之后的 M2），它不得直接调用 Bluetooth LE API。
相反，应调用在 ``UltraWideBand::Init()`` 期间注册的 ``mBleMessageTransmit`` 回调。

参考应用代码将此回调连接到 Aliro 协议栈公共 API：

.. code-block:: cpp

   .mBleMessageTransmit = [](UltraWideBand::SessionContextHandle sessionContext,
                              const uint8_t *data, size_t length) {
       Aliro::AliroStack::Instance().SendBleMessage(sessionContext, data, length);
   },

``SendBleMessage()`` 接受与 ``HandleBleMessage()`` 相同的完整 Aliro 消息布局（Protocol Header、Message ID、Length、Payload）。
协议栈解析缓冲区，提取协议类型和消息 ID，加密载荷，并通过 ``Interface::Session::Send()`` 经 Bluetooth LE 发送。
因此，你通过此 API 发送的消息应使用 UWB Ranging Service 或带有 Ranging Message ID 的 Notification —— 与协议栈通过 ``HandleBleMessage()`` 入站转发的类型相同。
仅传递不带 Aliro 头的载荷是无效的，将被协议栈拒绝。

会话上下文句柄
======================

两个接口函数都会收到一个 ``Aliro::ConnectionHandle``（typedef 为 ``UltraWideBand::SessionContextHandle``）。
这个不透明句柄标识 Aliro Bluetooth LE 会话，必须存储在你的实现中，以便：

* 来自 ``HandleBleMessage()`` 的入站 Bluetooth LE 载荷可以路由到正确的 UWB 会话对象。
* 出站 ``mBleMessageTransmit`` 调用可以定向到协议栈所期望的 Bluetooth LE 会话。
* 测距回调（``mRangingData``、``mRangingSessionStateChanged``）将测量结果与正确的访问控制上下文关联。

入站路径：UWB 到访问策略层
=============================================

你的实现通过 :file:`subsys/aliro/uwb/uwb.h` 文件中定义的 ``Callbacks`` 结构报告两个事件流：

.. list-table::
   :header-rows: 1
   :widths: 35 25 40

   * - 回调
     - 载荷类型
     - 用途
   * - ``mRangingSessionStateChanged``
     - ``Aliro::RangingSessionState``
     - 报告会话生命周期转换。
   * - ``mRangingData``
     - ``Aliro::UwbRangingData``
     - 交付距离样本。

``mRangingSessionStateChanged``
-------------------------------

使用 ``Aliro::RangingSessionState``（:file:`include/aliro/types.h`）通知状态转换：

.. code-block:: cpp

   enum class RangingSessionState : uint8_t {
       Uninitialized = 0x00,
       Initialized,
       Idle,
       Ranging,
       RangingSuspended,
       RangingResumed,
       Destroyed,
   };

``AccessManager`` 会对 ``Destroyed`` 和 ``RangingSuspended`` 做出反应，以更新 reader 状态并防止不希望的解锁切换。

``mRangingData``
----------------

以 ``Aliro::UwbRangingData`` 交付距离样本（该数据结构包含指向数据的指针及其长度）。

参考 ``AccessManager`` 从前两个字节读取以厘米为单位的 16 位大端距离（请参见 :file:`access_manager_impl.cpp` 文件中的 ``ExtractDistanceFromUwbData()``）。

如果你的供应商以另一种格式报告距离，请执行以下操作之一：

* 在调用回调之前，在 ``UltraWideBandImpl`` 中进行转换。
* 在你的 ``AccessManagerImpl`` 中覆盖 ``ExtractDistanceFromUwbData()``。

.. rst-class:: numbered-step

.. _uwb_custom_integration_door_lock_addon:

与门锁附加组件集成
*************************************

平台 UWB 代码位于 :file:`subsys/aliro/uwb/` 目录下。
构建按如下方式选择实现（:file:`subsys/aliro/uwb/CMakeLists.txt`）：

.. code-block:: cmake

   if(CONFIG_QM35_UWB_ALIRO_ZEPHYR)
     add_subdirectory(qm35_impl)    # Qorvo example implementation
   else()
     add_subdirectory(custom_impl)  # Your starting point
   endif()

要使用第三方芯片：

* 不要启用 ``CONFIG_QM35_UWB_ALIRO_ZEPHYR`` Kconfig 选项。
* 不要应用 ``uwb_qm35`` snippet。

仅启用以下选项：

.. code-block:: kconfig

   CONFIG_DOOR_LOCK_BLE_UWB=y
   CONFIG_DOOR_LOCK_ALIRO_UWB=y

``UltraWideBand`` facade 模式
====================================

遵循与 ``AccessManager`` 相同的设计，附加组件暴露一个单例 facade：

* ``UltraWideBand`` — 声明公共方法（``Init()``、``HandleBleMessage()`` 等）。
* ``UltraWideBandImpl`` — 实现私有方法（``_Init()``、``_HandleBleMessage()`` 等）。
* ``UltraWideBandInstance()`` — 返回整个应用中使用的 facade 引用。

外部代码应调用 ``UltraWideBandInstance()``，不应直接调用 ``UltraWideBandImpl`` 方法。

:file:`subsys/aliro/uwb/uwb.h` 中的公共 ``UltraWideBand`` API 定义了参考应用与你的实现之间的契约。

要使用它：

* 在 :file:`custom_impl/uwb_impl.h` 和 :file:`custom_impl/uwb_impl.cpp` 中实现 ``UltraWideBandImpl``，使用该目录中的文件作为骨架。
  将每个 ``-ENOSYS`` 桩替换为真实的驱动程序逻辑。
* 仅实现 facade 中声明的方法。
  将任何额外的芯片特定类型和辅助函数保持为 ``UltraWideBandImpl`` 私有。

:ref:`实现方法表 <uwb_custom_integration_implementation_methods>` 列出了契约中的每个方法以及每个方法必须提供的行为。

.. _uwb_custom_integration_implementation_methods:

实现方法
======================

下面每一行将公共 ``UltraWideBand`` 方法映射到你实现的私有 ``UltraWideBandImpl`` 方法，并描述其必须提供的行为。
标记为 *Optional* 的方法如果你的硬件不需要，可以保持为空操作或 ``-ENOSYS`` 桩。

.. list-table::
   :header-rows: 1
   :widths: 22 38 40

   * - 公共方法（通过 facade）
     - 私有实现方法
     - 预期行为
   * - ``Init(callbacks)``
     - ``_Init()``
     - 初始化硬件，存储 ``callbacks``，在就绪时将 ``_IsInitialized()`` 设置为 true。
       成功时返回 ``0``。
       参考 ``main.cpp`` 将 ``-ENOSYS`` 视为“UWB 未实现”，并在不进行测距的情况下继续。
   * - ``Deinit()``
     - ``_Deinit()``
     - 释放会话并关闭无线电。
   * - ``BleTimeSync()``
     - ``_BleTimeSync()``
     - 可选：触发 CCC Procedure 0 Bluetooth LE/UWB 时间同步。
       如果你的 UWB 供应商要求在 Bluetooth LE 连接后进行显式时间对齐，则实现它。
   * - ``HandleBleMessage(data, length, handle)``
     - ``_HandleBleMessage()``
     - 将完整的解密 Aliro 消息（头 + 载荷）传递给你的供应商协议栈。
       这是会话设置期间（通过 Bluetooth LE 进行 M1-M4 交换）的关键路径。
       出站回复在调用 ``mBleMessageTransmit`` / ``SendBleMessage()`` 时必须使用相同的消息布局。
   * - ``ConfigureRangingSession(id, ursk, version, handle)``
     - ``_ConfigureRangingSession()``
     - 创建一个以 ``handle`` 为键的每会话上下文，将 URSK 和 protocol version 编程到供应商协议栈中。
       当 Aliro 协议栈进入测距时，由 ``AccessManager`` 调用。
   * - ``InitiateRangingSession(handle)``
     - ``_InitiateRangingSession()``
     - 在配置后启动或准备测距。
       当前参考应用未使用。
   * - ``TerminateRangingSession(handle)``
     - ``_TerminateRangingSession()``
     - 当 Bluetooth LE 会话结束或访问过程完成时，拆除 UWB 会话。
   * - ``SuspendRangingSession(handle)``
     - ``_SuspendRangingSession()``
     - 暂停活动测距（Aliro suspend 和 resume 流程）。
       当前参考应用未使用。
   * - ``ResumeRangingSession(handle)``
     - ``_ResumeRangingSession()``
     - 在暂停后恢复。
       当前参考应用未使用。
   * - ``GetFirmwareVersion()``
     - ``_GetFirmwareVersion()``
     - 可选：用于日志或 shell 命令的人类可读固件字符串。
       如果不可用，返回 ``nullptr``。
   * - ``IsInitialized()``
     - ``_IsInitialized()``
     - 返回 ``Init()`` 是否成功完成。
   * - ``StopRadarSession()``
     - ``_StopRadarSession()``
     - 可选：停止你的硬件使用的任何后台传感。
       ``custom_impl`` 桩将其保留为空操作。

.. note::

   当前，参考应用中的 UWB 设置和挂起/恢复由来自 User Device 的 Bluetooth LE 消息驱动（通过 Aliro 协议栈和 ``HandleBleMessage()`` 中继），而不是通过显式调用 ``InitiateRangingSession()``、``SuspendRangingSession()`` 或 ``ResumeRangingSession()``。
   对于那些需要应用直接发起设置或控制测距的集成者，这些方法仍是公共 API 的一部分。

以 Qorvo QM35 实现为例
=================================================

QM35 移植（:file:`subsys/aliro/uwb/qm35_impl/`）展示了一个完整生产风格的集成。
研究它作为模式参考，而不是强制结构：

* 供应商 SDK 边界 — Qorvo 主机驱动程序库和 API 封装了与 QM35825 固件的通信。
  你的移植在保持相同 ``UltraWideBandImpl`` 方法签名的同时，用你的供应商的等价层替换此层。
* 会话列表 — QM35 维护一个 Zephyr ``sys_slist_t``，其中包含 ``SessionContext`` 对象，将 ``ConnectionHandle`` 映射到供应商会话指针。
  如果你的驱动程序支持多个并发会话，请复刻此模式。
* 回调转换 — ``SessionHandlerCallback()`` 将供应商会话事件映射到 ``RangingSessionState``，并在调用 ``mRangingData`` 之前将距离编码为两个大端字节。
* Bluetooth LE 中继 — ``TransmitBleMessage()`` 使用来自供应商协议栈的原始字节调用 ``mBleMessageTransmit``。

参考应用中的 UWB 集成
=============================================

参考应用已经包含用于与 Aliro 协议栈、Access Manager 和 UWB 实现集成的粘合代码。
以下条目遵循数据路径，从初始化一直到解锁决策。

初始化 — :file:`applications/*/src/main.cpp`
  在 ``AliroInit()`` **之前**注册回调并调用 ``Init()``：

  .. code-block:: cpp

     #ifdef CONFIG_DOOR_LOCK_BLE_UWB
     constexpr Aliro::Uwb::UltraWideBand::Callbacks uwbCallbacks = { /* ... */ };
     int uwbError = Aliro::Uwb::UltraWideBandInstance().Init(uwbCallbacks);
     #endif

  参考应用按如下方式连接回调：

  * ``mRangingData`` → ``AccessManagerInstance().HandleRangingSessionData()``
  * ``mRangingSessionStateChanged`` → ``AccessManagerInstance().HandleRangingSessionStateChanged()``
  * ``mBleMessageTransmit`` → ``AliroStack::Instance().SendBleMessage()``

Aliro 协议栈接口 — :file:`applications/*/src/aliro/interface_impl/uwb.cpp`
  通过转发到 ``UltraWideBandInstance().HandleBleMessage()`` 来实现 ``Interface::Uwb::HandleBleMessage()``。

会话生命周期 — :file:`applications/*/src/aliro/interface_impl/session.cpp`
  将协议栈会话事件转发到 ``AccessManager``：在 ``StartRangingSession()`` 时开始测距，在 ``HandleTermination()`` 时清理（包括 UWB 拆除）。

访问策略和测距会话 — :file:`applications/*/src/aliro/access_manager/access_manager_impl.cpp`
  * ``AddRangingSession()`` 调用 ``UltraWideBandInstance().ConfigureRangingSession()``
  * ``RemoveRangingSession()`` 调用 ``UltraWideBandInstance().TerminateRangingSession()``
  * ``EvaluateUwbOpenAllowed()`` 和 ``ExtractDistanceFromUwbData()`` 定义基于距离的解锁策略

CMake 集成
=================

构建在三个位置进行接线：

* 子系统库 — :file:`subsys/aliro/uwb/custom_impl/CMakeLists.txt` 编译你的 :file:`uwb_impl.cpp`。
  父级 :file:`subsys/aliro/uwb/CMakeLists.txt` 始终构建共享 facade :file:`uwb.cpp`。
* 应用接口 — 当设置 ``CONFIG_NCS_ALIRO_BLE_UWB`` Kconfig 选项时，:file:`applications/*/src/aliro/interface_impl/CMakeLists.txt` 添加 :file:`uwb.cpp`。
* 包含路径 — 应用代码包含 :file:`uwb_impl.h`。
  选择自定义实现后，Zephyr 从 :file:`custom_impl/` 解析该头文件。

要使用你自己的目录而不是 ``custom_impl``，可以更改 :file:`subsys/aliro/uwb/CMakeLists.txt` 中的 ``else()`` 分支，或者就地编辑这些文件。

Kconfig 检查清单
=================

.. list-table::
   :header-rows: 1

   * - 选项
     - 自定义 UWB 是否需要
     - 说明
   * - ``CONFIG_NCS_ALIRO_BLE_UWB``
     - 是（通过 ``CONFIG_DOOR_LOCK_BLE_UWB``）
     - 启用协议栈 UWB HSM 和接口符号。
   * - ``CONFIG_DOOR_LOCK_BLE_UWB``
     - 是
     - 应用级 Bluetooth 与 UWB 集成。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB``
     - 是
     - 构建 ``subsys/aliro/uwb/`` 平台模块。
   * - ``CONFIG_QM35_UWB_ALIRO_ZEPHYR``
     - 否
     - 选择 Qorvo 示例实现而不是 ``custom_impl``。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_*``
     - 否
     - QM35 专用功能（DFU、消歧、雷达）。

.. _uwb_custom_integration_sequence:

推荐的调通顺序
*****************************

按以下顺序实现这些方法。
前几个阶段——初始化硬件、配置会话以及中继 Bluetooth LE 消息——构成 *最小可行移植*，即端到端测距会话所需的最小方法集。
有了这些，Aliro 协议栈就可以通过你的实现驱动完整的 UWB 设置交换。

后续阶段完善报告并验证集成。
每个阶段都会增加一个验证点，因此你可以在继续之前确认进展。

#. 使用桩构建 — 如 :ref:`uwb_custom_integration_prerequisites` 所述，在不使用 QM35 snippet 的情况下启用 ``CONFIG_DOOR_LOCK_BLE_UWB``。
   确认应用能够链接并记录 ``UWB is not implemented``（来自 ``_Init()`` 的 ``-ENOSYS``）。

#. 初始化硬件 — 实现 ``_Init()``、``_Deinit()`` 和 ``_IsInitialized()``。
   验证初始化后 ``IsInitialized()`` 返回 true，并可选择在日志或 shell 命令中显示 ``GetFirmwareVersion()``。

#. 配置和拆除会话 — 实现 ``_ConfigureRangingSession()`` 和 ``_TerminateRangingSession()``。
   确认来自协议栈的 ``StartRangingSession()`` 成功，并且在 Bluetooth LE 断开时会话被干净地移除。

#. 中继 Bluetooth LE 消息 — 实现 ``_HandleBleMessage()`` 并连接 ``mBleMessageTransmit``。
   使用日志确认 M1–M4 流量经过你的模块并返回 User Device。

#. 交付测距报告 — 使用 16 位大端厘米距离触发 ``mRangingData``。
   通过 ``SetMaxAllowedDistance()`` 调整 ``AccessManager`` 阈值，并确认距离到达访问策略层。

#. 发出状态通知 — 调用 ``mRangingSessionStateChanged``，以便 ``AccessManager`` 在挂起和销毁时更新 reader 状态。

#. 回归测试 — 针对经过认证的 User Device 或 :ref:`Aliro Test Harness <setting_up_the_aliro_test_harness>` 运行 Aliro Bluetooth LE + UWB 会话。

相关文档
*********************

有关 UWB 集成的更多背景信息，请参见以下资源：

* :ref:`uwb_integration` — QM35825 UWB 集成架构和协议栈交互。
* :ref:`wireless_technologies_uwb` — UWB 如何融入附加组件，包括访问策略和前/后消歧。
* :ref:`aliro_application_interactions` — UWB 会话建立的序列图。
* :ref:`uwb_disambiguation` — QM35 特定的前/后检测（通用移植不需要）。