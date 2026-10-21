.. _aliro_application_interactions:

Aliro 应用交互
##############################

.. contents::
   :local:
   :depth: 2

本页描述应用代码如何与 Aliro 协议栈实现交互，并展示特定交互流程的示例。
它适用于 |REPO_NAME| 中所有启用 Aliro 的应用（独立应用以及 Matter + Aliro）。
Matter 协议栈交互不在本文范围之内。

关于 Aliro 协议栈架构、协议栈库位置以及接口实现位置，请参见 :ref:`aliro_integration`。
关于访问策略和锁操作，请参见 :ref:`aliro_access_manager`。
关于传输后端，请参见 :ref:`nfc_integration`、:ref:`aliro_ble_transport` 和 :ref:`uwb_integration`。

图表约定
*******************

本节说明交互图中所示的组件和层，以及应用、Aliro 协议栈和底层硬件之间的职责划分：

* Application – 表示拥有策略决策和平台特定行为的应用层代码。
  它实现由 Aliro 协议栈定义的接口，并使用 Aliro Stack Public API 与协议栈交互。
  具体接口实现位于 :file:`applications/*/src/aliro/interface_impl/`。
* Access Manager – 应用模块，将协议栈访问结果映射到锁操作和 UWB 测距策略。
  请参见 :ref:`aliro_access_manager`。
* Aliro Stack Interface – 表示由 Aliro 协议栈定义、由应用实现的一组接口，例如 ``Interface::Os``、``Interface::Access``、``Interface::CredentialIssuerCertificate``。
  Aliro 协议栈调用这些接口，应用提供它们的具体实现。
* Aliro Stack Public API – 表示由 Aliro 协议栈定义的公共 API。
  它作为应用与 Aliro 协议栈交互的入口点。
* Aliro Stack – 表示实现会话管理、内部状态机、数据安全和 Aliro 协议逻辑的协议引擎。
  它同时定义公共 API（应用入口点）和接口契约（协议栈所需回调和服务的入口点）。
* NFC and Bluetooth LE Radio (NFC/BLE) – 表示执行 Aliro 会话数据物理发送和接收的硬件组件。

.. list-table:: 常见协议栈接口（由应用实现）
   :header-rows: 1
   :widths: 35 65

   * - 接口
     - 角色
   * - ``Interface::Os``
     - 定时器、工作排队以及向应用传递事件。
   * - ``Interface::Access``
     - Access Document 参数和凭证验证钩子。
   * - ``Interface::Session``
     - 会话生命周期，包括 Bluetooth LE 发送和 UWB 测距会话启动。
   * - ``Interface::Uwb``
     - 用于 Aliro over UWB 控制消息的供应商 UWB 协议栈集成。
   * - ``Interface::Crypto``
     - 密码学原语。
   * - ``Interface::Reader``
     - Reader 身份和证书配置。
   * - ``Interface::CredentialIssuerCertificate``
     - Credential Issuer 证书验证。
   * - ``Interface::AccessDocument``
     - Access Document 有效性验证。
   * - ``Interface::Ble``
     - Bluetooth LE 传输集成。
   * - ``Interface::Logging``
     - 协议栈消息的平台日志记录。

高层设计：层与接口契约
************************************************

本节描述 |APP_NAME| 的高层分层，以及应用、Aliro Stack 和底层无线电之间的调用方向。
它展示了职责如何分离，以及公共 API 和协议栈定义的接口如何使用。

.. figure:: sequence_diagrams/d2/app_stack_general_interaction.png
   :scale: 40%
   :alt: |APP_NAME| 组件之间的高层 API 和接口流。
   :alt: |APP_NAME| 组件之间的高层 API 和接口流。

   公共 API 和接口流。

工作流如下：

* NFC/Bluetooth LE Radio 执行 TX/RX。
  应用（包括传输抽象和其他硬件特定代码）从无线电接收数据，并通过 Aliro Stack Public API 将其交付给 Aliro Stack。
  协议栈是唯一解释协议和会话状态的组件。
  对于会话数据，应用充当 NFC/Bluetooth LE Radio 与协议栈之间的数据管道。
* 应用是 Aliro Stack Public API 的调用者。
  它调用协议栈来启动会话、处理事件并驱动协议。
  Public API 完全在 Aliro Stack 内定义和实现。
* 当 Aliro Stack 需要 OS 服务、访问决策或密码学操作时（例如，排队工作、请求 Access Document 参数、验证证书），它调用 Aliro Stack Interface。
  这些接口由 Aliro Stack 定义，由应用实现。
  协议栈保持应用无关，因为所有平台特定行为都存在于应用对这些接口的实现中。

各层清晰分离。
应用使用 Aliro Stack Public API 驱动 Aliro Stack，并实现协议栈定义的接口。
应用（传输、密码学以及其他硬件和平台代码）在 NFC/Bluetooth LE Radio 与协议栈之间承载会话数据，并提供密码学和平台服务。
Aliro Stack 同时定义公共 API 和接口契约。
它从不包含应用逻辑，仅通过 Aliro Stack Interface 调用应用。

协议栈事件处理
***********************

|APP_NAME| 在专用的 Zephyr 工作队列上处理协议栈事件。
当 Aliro Stack 通过 ``Interface::Os::QueueEvent`` 回调通知应用时，应用实现将事件排入 Zephyr FIFO，并向 Aliro 工作队列提交一个工作项。

某些操作（例如预处理传输数据和管理 Aliro 会话）直接在调用者（应用）上下文中执行，而不是在专用工作队列上执行。
专用工作队列运行一个名为 ``aliroworkq`` 的单个线程。
其工作处理程序排空 FIFO，并为每个排队事件调用 Aliro Stack Public API 的 ``ProcessEvent()``。
因此，应用中所有协议栈事件处理都在此单线程上运行。
其他 Aliro 相关工作（例如 ``Interface::Os`` 定时器）也使用 ``AliroWorkqueueSubmit()`` 和 ``AliroWorkqueueReschedule()`` 提交到同一队列。
此设计确保协议栈从不在调用者上下文中阻塞，并且所有工作项都在 ``aliroworkq`` 线程上分派。

Aliro Stack 可能从不同上下文调用应用回调。
FIFO 和工作队列提交机制使协议栈保持非阻塞，同时确保事件在专用线程上按顺序处理。

下图展示了会话数据如何从接收开始，经过协议栈驱动的事件处理，再返回应用。

.. figure:: sequence_diagrams/d2/stack_events_handling.png
   :scale: 40%
   :alt: 从无线电 RX 到应用工作再返回的协议栈事件处理。

   协议栈事件处理。

工作流如下：

* NFC/Bluetooth LE Radio 接收数据并将其传递给应用。
  应用的 Transport 实现通过 ``HandleSessionData()`` 公共 API 函数将载荷交付给 Aliro Stack。
  然后协议栈执行内部会话状态机逻辑，以解释数据并更新会话状态。
  对于会话数据，应用不解释协议，而是将数据转发给协议栈。
* 当 Aliro Stack 必须通知应用某个事件时（例如，收到会话数据、会话结束），它调用 ``Interface::Os``，该接口由协议栈定义、由应用实现。
  实现将事件排入 FIFO 并提交工作，因此协议栈可以返回而不阻塞。
  协议栈不知道应用如何调度或确定工作优先级。
  它只调用相应接口。
* 当应用的工作运行时，它调用 Aliro Stack Public API 的 ``ProcessEvent()`` 函数，将事件交还给 Aliro Stack。
  然后协议栈执行事件处理（状态更新、进一步的接口调用或会话操作）。

会话数据流如下：NFC/Bluetooth LE Radio → 应用（Transport）→ 通过公共 API 到 Aliro Stack。

应用提供 Transport 和其他平台抽象的实现。
Aliro Stack 将接收到的数据转换为事件，并通过 ``Interface::Os`` 交付它们。
应用排队并调度工作，然后通过 Aliro Stack Public API 的 ``ProcessEvent()`` 驱动协议栈。
这使协议栈保持非阻塞，并将调度和排队策略留给应用。

UWB 会话建立与处理
**************************************

此图展示了当 Bluetooth LE 和 UWB 传输启用时，超宽带（UWB）测距会话如何建立和处理。
关于 UWB 和 QM35 示例集成，请参见 :ref:`uwb_integration`。

.. figure:: sequence_diagrams/d2/uwb_session_establishment_and_handling.png
   :scale: 40%
   :alt: 通过 Bluetooth LE 的 UWB 会话建立和处理。

   UWB 会话建立与处理。

工作流如下：

* 当 Aliro Stack 进入 ``UwbRanging`` 状态时（在 Bluetooth LE 会话设置之后），它调用 Aliro Stack Interface 中 ``Interface::Session`` 接口上的 ``StartRangingSession()`` 函数。
  应用的 ``AccessManager`` 创建测距会话上下文，并调用 ``UltraWideBandInstance().ConfigureRangingSession()``。
  这会在平台 UWB 实现中创建 UWB 会话。例如，Qorvo QM35 示例实现使用 Qorvo UWB 库。
  协议栈不管理 UWB 会话对象。
  应用及其 UWB 实现拥有它们。
* UWB 设置和控制消息（例如 M1-M4 和其他 Aliro UWB 协议消息）通过 Bluetooth LE Transport 承载。
* 当 Bluetooth LE 无线电从 User Device 接收到数据时，应用通过 ``HandleSessionData()`` 将其交付给 Aliro Stack。
  然后协议栈解析消息，并调用 Aliro Stack Interface 中 ``Interface::Uwb`` 接口上的 ``HandleBleMessage()`` 函数。
* 应用 UWB 实现将载荷传递给供应商 UWB 协议栈。
  协议栈生成响应。
  ``mBleMessageTransmit`` 回调调用 Aliro Stack Public API 中的 ``SendBleMessage`` 公共 API。
  然后协议栈通过 Aliro Stack Interface 中 ``Interface::Session`` 接口上的 ``Send()`` 函数经 Bluetooth 发送响应。
* 应用 Bluetooth LE 传输将载荷发送到 User Device。
  此请求和响应循环持续进行，直到 UWB 会话完全建立。
* 一旦 UWB 会话处于活动状态，UWB 实现通过 ``UltraWideBand::Init()`` 中注册的回调报告会话状态变化和测距测量。
  应用将这些映射到 ``AccessManager`` 处理程序（例如 ``HandleRangingSessionStateChanged``、``HandleRangingSessionData``）。
  ``AccessManager`` 使用此信息进行访问策略（例如，范围内检测和访问决策）。

要建立 UWB 会话，Aliro Stack 通过 ``Interface::Session::StartRangingSession`` 请求创建会话。
应用通过 ``UltraWideBandInstance()`` 配置 UWB 会话。
UWB 设置消息通过 Bluetooth LE 交换——协议栈通过 ``HandleSessionData`` 接收数据，并将处理后的数据作为事件转发给应用。
应用使用供应商 UWB 协议栈，并通过 Aliro Stack Interface 将响应发送回去。
测距状态和距离数据从 UWB 实现交付给 ``AccessManager``，因此应用可以基于 UWB 测距执行访问策略。

要了解如何集成来自 Qorvo 以外供应商的 UWB 模块，请参见 :ref:`uwb_custom_integration` 文档页面。