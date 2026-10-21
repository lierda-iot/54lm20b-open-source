.. _uwb_disambiguation:

UWB 前/后消歧
#############################

.. contents::
   :local:
   :depth: 2

前/后消歧算法确定用户是站在门锁前方还是后方，从而仅为前方的用户打开门。

.. note::
   此功能仅适用于 QM35825 集成。
   消歧算法是 Qorvo 的知识产权，依赖于 QM35 特定的雷达和诊断测量。
   它不包含在第三方 UWB 移植中，也无法与其他 UWB 无线电复用。
   请参见 :ref:`uwb_custom_integration`。

.. note::
   消歧算法在很大程度上取决于天线设计以及 UWB 模块在设备中的放置位置。
   为提高可靠性，请调整校准文件（:file:`subsys/aliro/uwb/qm35_impl/calibration/`）中的参数。
   你可能还需要调整 :file:`subsys/aliro/disambiguation/Kconfig` 和 :file:`subsys/aliro/uwb/qm35_impl/front_back_detection/Kconfig` 中的 Kconfig 选项，以满足你的特定需求。

概述
********

该集成组合了来自 QM35 UWB 模块的三个测量源，并将它们输入消歧算法：

* 距离 — 来自标准 Aliro CCC 测距会话（controlee 报告）。
* PDOA 和 RSSI — 来自 CCC 会话诊断报告（controlee 回复帧）。
* CIR（Channel Impulse Response，信道冲激响应） — 来自一个专用的 Cherry 雷达会话，当用户足够接近时，该会话与测距一同启动。

该算法为每个会话输出 FRONT 或 BACK 侧分类。
核心处理由 Qorvo 消歧组件（``Q_ALIRO_DISAMBIGUATION``）提供。
其公共 API 定义在 `qm35-aliro-sdk <qm35-aliro-sdk_>`_ 仓库的 :file:`aliro_disambiguation.h` 中。

实现分为两层：

* 算法库 — :file:`subsys/aliro/disambiguation/` 暴露 ``Disambiguation::Disambiguator``（一个线程安全的单例），它缓冲样本并调用 ``aliro_disambiguation()``。
* QM35 集成 — :file:`subsys/aliro/uwb/qm35_impl/front_back_detection/` 实现 ``FrontBackDetection``，它订阅会话事件、向消歧器提供数据，并在测距活动期间运行周期性的 ``Disambiguator::Process()`` 调用。

通过设置 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION`` 启用 QM35 集成。
此选项会选择 ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION``（算法库）、``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR``（CIR 源）和 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_DIAGNOSTICS``（PDOA/RSSI 源）。

数据流
=========

#. 会话事件（状态变化、controlee 距离报告和诊断报告）通过 :file:`subsys/aliro/uwb/qm35_impl/session_event_hub.cpp` 分发给所有已注册的订阅者，包括 ``FrontBackDetection``、``UwbRadar`` 和 ``UwbDiagnostics``。
#. 距离 — ``FrontBackDetection`` 将 controlee 距离报告转发给 ``Disambiguator::AddDistanceMeasurement()``。
   超过 500 cm（``kUwbMaximumReportableDistanceCm``）的距离以及带有错误状态的帧会作为错误样本提供。
#. PDOA 和 RSSI — ``UwbDiagnostics`` 在 UWB 适配器上启用 AoA 和 RSSI 报告。
   ``FrontBackDetection`` 从每个诊断报告的 controlee 回复帧（``frame_report[1]``）中读取 PDOA 和 RSSI，并将它们转发给 ``Disambiguator::AddPdoaMeasurement()``。
#. 雷达 CIR 样本从 :file:`subsys/aliro/uwb/qm35_impl/radar/radar.cpp` 通过 :file:`subsys/aliro/uwb/qm35_impl/uwb_impl.cpp` 中注册的 ``onRadarMeasurement`` 回调转发到 ``FrontBackDetection::HandleRadarMeasurement()``，后者调用 ``Disambiguator::AddCirMeasurement()``。
#. 周期性处理 — ``FrontBackDetection`` 在可延迟工作项上，为每个测距状态为 ``Ranging`` 或 ``RangingResumed`` 的会话，每隔 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION_PROCESSING_INTERVAL_MS``（默认 48 ms）调用一次 ``Disambiguator::Process()``。
   该工作项在每次运行后重新调度自身。
#. 访问决策 — 在每次测距测量时，Access Manager 评估距离（``CONFIG_DOOR_LOCK_ACCESS_MANAGER_MAX_ALLOWED_DISTANCE_CM`` 和退出余量），并且当该会话尚未允许打开时，查询该会话最后一次 FRONT/BACK 结果（请参见 :ref:`uwb_disambiguation_access_manager`）。

``Disambiguator::Process()`` 仅在缓冲了足够样本后才会产生结果：每个会话至少需要 ``ALIRO_DISAMBIGUATION_WINDOW_SIZE``（40）个 CIR（雷达）、距离和 PDOA 样本。
在此之前，它返回 ``-EBUSY``，并且不存储任何结果。
在默认 48 ms 处理间隔下，第一个 FRONT 或 BACK 结果通常出现在雷达会话启动且样本开始累积后约两秒钟。

雷达生命周期
===============

雷达会话在 :file:`subsys/aliro/uwb/qm35_impl/radar/radar.cpp` 中管理。
``UwbRadar`` 直接订阅会话事件，并对 controlee 距离报告和会话状态变化做出反应。

* 启动 — 当有效的 controlee 距离报告小于或等于 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR_ACTIVATION_DISTANCE_CM``（默认 150 cm）时。
  带有错误状态或距离超过 500 cm 的报告不会触发启动。
* 停止 — ``UwbRadar::Stop()`` 在发生以下任一情况时运行：

  * CCC 测距会话从 ``ACTIVE`` 转换为 ``IDLE``。
  * CCC 测距会话从 ``IDLE`` 转换为 ``DEINIT``。
  * 发生测距会话错误（``ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_ERROR``）或雷达会话错误（``CHERRY_RADAR_EVENT_TYPE_SESSION_ERROR``）。
  * ``UnlockAction()`` 通过 ``UltraWideBandImpl::StopRadarSession()`` 停止 UWB 会话的雷达（请参见 :ref:`uwb_disambiguation_access_manager`）。

  当用户只是移动到激活距离之外时，雷达会话不会停止。
  ``UwbRadar::Stop()`` 还会取消任何待处理（已调度但尚未启动）的雷达启动，并且始终调用 ``mOnSessionStopped`` 回调。
  ``LockAction()`` 不会停止雷达会话。

前/后处理生命周期
===============================

在 :file:`subsys/aliro/uwb/qm35_impl/front_back_detection/front_back_detection.cpp` 中管理。

* 启动/重启 — 当 CCC 测距会话从 ``IDLE`` 转换为 ``ACTIVE`` 时：

  * 如果会话的测距状态为 ``Idle``（新的测距会话），则该会话的消歧器状态通过 ``Disambiguator::ResetSession()`` 重置，并调度周期性处理。
  * 如果会话的测距状态为 ``RangingSuspended``（恢复测距），则调度周期性处理而不重置会话状态。

  当处理尚未启用时，如果 controlee 距离报告到达，也会调度处理。
* 停止 — ``FrontBackDetection::CancelProcessing()`` 禁用周期性工作项，并同步取消任何待处理的运行。
  它在以下情况下被调用：

  * 直接调用，当 CCC 测距会话从 ``ACTIVE`` 转换为 ``IDLE`` 时。
  * 从 :file:`subsys/aliro/uwb/qm35_impl/uwb_impl.cpp` 中注册的雷达 ``mOnSessionStopped`` 回调调用，该回调在 ``UwbRadar::Stop()`` 运行时执行。

  ``CancelProcessing()`` 不会清除消歧器中存储的最后一次 FRONT/BACK 结果。

.. _uwb_disambiguation_access_manager:

Access Manager 集成
**************************

当 ``CONFIG_DOOR_LOCK_BLE_UWB`` 启用时，Access Manager 在允许来自 UWB 测距的解锁之前应用距离门控。
当额外启用 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION`` 时，它还会应用前/后门控。
两个门控都在 ``AccessManagerImpl::EvaluateUwbOpenAllowed()`` 中评估。

.. list-table::
   :header-rows: 1
   :widths: 18 26 36 20

   * - 门控
     - 评估时机
     - 通过条件
     - Kconfig（默认值）
   * - 距离（进入）
     - 在尚未允许打开时的每次测距报告
     - 距离 ≤ ``MAX_ALLOWED_DISTANCE_CM``
     - ``CONFIG_DOOR_LOCK_ACCESS_MANAGER_MAX_ALLOWED_DISTANCE_CM``（100 cm）
   * - 距离（退出）
     - 在已允许打开时的每次测距报告
     - 距离 > ``MAX_ALLOWED_DISTANCE_CM + EXIT_MARGIN_CM``
     - ``CONFIG_DOOR_LOCK_ACCESS_MANAGER_MAX_ALLOWED_DISTANCE_EXIT_MARGIN_CM``（50 cm）
   * - 前/后
     - 每次测距报告，仅在首次解锁之前
     - 该会话最后一次消歧结果为 FRONT
     - 需要 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION``
   * - 解锁
     - 当所有门控通过时
     - ``UnlockAction()`` 运行；UWB 雷达会话停止
     - —
   * - 上锁
     - 当满足距离退出条件时
     - ``LockAction()`` 运行
     - 除非 ``CONFIG_DOOR_LOCK_ALIRO_LOCK_SIM_AUTO_RELOCK``（锁模拟器定时器）

关于距离阈值详情，请参见 :ref:`aliro_access_manager`。

实现细节
======================

``AccessManagerImpl::DisambiguationAllowsOpen()`` 通过 ``UltraWideBandImpl::GetDisambiguationSessionIdx()`` 解析会话索引，并使用 ``Disambiguator::TryGetLastResult()`` 读取最后一次结果。
如果尚无可用结果，或最后一次结果为 BACK，则前/后门控阻止打开。

解锁时，``SetOpenAllowed()`` 调用 ``UnlockAction(false)``，后者为 UWB 会话调用 ``UltraWideBandImpl::StopRadarSession()``。
这会停止雷达，并通过雷达 ``mOnSessionStopped`` 回调触发 ``FrontBackDetection::CancelProcessing()``。
``LockAction()`` 不会直接停止雷达或前/后处理。

配置参数
************************

以下表格列出了 QM35 集成层、Cherry 雷达会话、诊断、核心消歧算法以及 UWB 访问距离阈值的 Kconfig 选项。
除非另有说明，请在 :file:`prj.conf` 中设置它们。

集成与定时
======================

:file:`subsys/aliro/uwb/qm35_impl/front_back_detection/Kconfig` 中的选项：

.. list-table::
   :header-rows: 1

   * - Kconfig 选项
     - 默认值
     - 描述
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION``
     - disabled
     - 启用 QM35 前/后检测集成。
       选择消歧库（``DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION``）、雷达支持（``DOOR_LOCK_ALIRO_UWB_QM35_RADAR``）和诊断（``DOOR_LOCK_ALIRO_UWB_QM35_DIAGNOSTICS``）。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION_PROCESSING_INTERVAL_MS``
     - 48
     - 测距活动期间 ``Disambiguator::Process()`` 运行之间的间隔。

雷达会话
=============

:file:`subsys/aliro/uwb/qm35_impl/radar/Kconfig` 中的选项：

.. list-table::
   :header-rows: 1

   * - Kconfig 选项
     - 默认值
     - 描述
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR_ANT_SET_ID``
     - 3
     - Cherry 雷达会话使用的天线组（范围 2-3）。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR_CHANNEL``
     - 9
     - 雷达会话的 UWB RF 信道（范围 5-9，通常为 5 或 9）。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR_ACTIVATION_DISTANCE_CM``
     - 150
     - 调度雷达启动的测距距离阈值（范围 30-500）。

未通过 Kconfig 暴露的 Cherry 雷达会话参数（突发周期、扫描布局、前导码、会话 ID 等）在 :file:`subsys/aliro/uwb/qm35_impl/radar/radar.cpp` 中固定为 ``constexpr`` 常量。

诊断
===========

:file:`subsys/aliro/uwb/qm35_impl/diagnostics/Kconfig` 中的选项：

.. list-table::
   :header-rows: 1

   * - Kconfig 选项
     - 默认值
     - 描述
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_DIAGNOSTICS_DEFAULT_HANDLER``
     - enabled
     - 启用默认诊断报告处理程序，将原始 AoA 数据转换为度数并记录。
       无论此选项如何，前/后检测都会消费诊断报告。

算法参数
====================

核心算法调优选项定义在 :file:`subsys/aliro/disambiguation/Kconfig` 中。
在运行时，它们被加载到 :file:`subsys/aliro/uwb/qm35_impl/front_back_detection/front_back_detection.cpp` 中的 ``kFrontBackDetectionParams``，并传递给 ``Disambiguator::Init()``。

.. list-table::
   :header-rows: 1

   * - Kconfig 选项
     - 默认值
     - 描述
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_MAX_CIR``
     - 800
     - 最大绝对 CIR；超过此值时，复用先前的 FRONT/BACK 决策，而不是计算 ``p_ratio``。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_P_RATIO``
     - 7500（4 端口），6000（2 端口）
     - FRONT 的最小 ``p_ratio``。
       运行时该值除以 10000（例如 7500 → 0.75）。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_NB_BLOCKS``
     - 10
     - FRONT 决策允许的最大噪声块数量。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_NOISE_THRESHOLD``
     - 15
     - CIR 幅度低于此值时，块被分类为噪声。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_SHADOW_THRESHOLD``
     - 8
     - 阴影（后方）区域的噪声阈值。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_BLIND_DISTANCE_CM``
     - 30
     - 算法生效的最小距离；低于此值时结果不可靠。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_SECURE_BUBBLE_CM``
     - 150（4 端口），80（2 端口）
     - 消歧算法开始处理的最大距离（cm）。
       当仅从后方接近时无效。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_FRONT_TO_BACK_CONFIRM``
     - 8
     - 将侧别决策从 FRONT 转换为 BACK 所需的连续 BACK 结果数。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_BACK_TO_FRONT_CONFIRM``
     - 6
     - 将侧别决策从 BACK 转换为 FRONT 所需的连续 FRONT 结果数。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_PDOA_OFFSET_DEG``
     - 0
     - PDOA 校准偏移（度），在处理前从原始 PDOA 中减去。
   * - ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_DISTANCE_OFFSET_CM``
     - 0
     - 距离校准偏移（厘米），在处理前从原始范围中减去。

Access Manager 前/后门控使用 ``Result::IsFront()`` 侧别分类，而不是算法内部的 secure-bubble 开门结果。
``Disambiguator::Process()`` 存储 ``results.side`` 并忽略 ``disambiguation()`` 开门返回值，因此 ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_SECURE_BUBBLE_CM`` 不会影响 Access Manager 所消费的 FRONT/BACK 决策。

:file:`subsys/aliro/disambiguation/src/disambiguator.cpp` 中的后处理（``Disambiguator::Process()``）：

* 时间迟滞 — FRONT→BACK 需要 ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_FRONT_TO_BACK_CONFIRM``（默认 8）个连续 BACK 结果；BACK→FRONT 需要 ``CONFIG_DOOR_LOCK_ALIRO_UWB_DISAMBIGUATION_BACK_TO_FRONT_CONFIRM``（默认 6）个连续 FRONT 结果。

距离和访问阈值
==============================

UWB 解锁/上锁距离限制在 Access Manager 菜单下配置，位于 :file:`applications/aliro-access-control-app/src/aliro/access_manager/Kconfig` 和 :file:`applications/matter-aliro-door-lock-app/src/aliro/access_manager/Kconfig`。

.. list-table::
   :header-rows: 1

   * - Kconfig 选项
     - 默认值
     - 描述
   * - ``CONFIG_DOOR_LOCK_ACCESS_MANAGER_MAX_ALLOWED_DISTANCE_CM``
     - 150
     - 进入允许打开状态的最大 UWB 测距距离（cm）。
   * - ``CONFIG_DOOR_LOCK_ACCESS_MANAGER_MAX_ALLOWED_DISTANCE_EXIT_MARGIN_CM``
     - 30
     - 在门再次上锁之前，高于最大距离的额外余量（cm）（退出范围）。
       设置为 0 可禁用退出余量。

另请参见 :ref:`aliro_access_manager`。

构建
********

前/后检测需要 QM35 UWB 模块，并通过 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION`` 启用。
关于 UWB 构建和烧录步骤，请参见 :ref:`aliro_access_control_application`（|ALIRO_APP_NAME|）或 :ref:`aliro_matter_access_control_application`（|MATTER_ALIRO_APP_NAME|）。

例如，要为启用了 QM35 UWB 和前/后检测的 nRF54LM20 DK 构建 Aliro 访问控制应用，请运行：

.. code-block:: bash

   west build -p -b nrf54lm20dk/nrf54lm20b/cpuapp applications/aliro-access-control-app -- \
       -Daliro-access-control-app_SNIPPET=uwb_qm35 \
       -DCONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION=y

对于 Matter 变体，请将应用路径替换为 :file:`applications/matter-aliro-door-lock-app`（以及匹配的 ``matter-aliro-door-lock-app_SNIPPET``）。

启用 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION`` 会自动引入消歧库、雷达和诊断，因此无需设置其他 Kconfig 选项即可获得默认行为。

测试
*******

#. 构建并烧录启用了前/后检测的支持 UWB 的变体，然后打开串行终端（请参见 :ref:`aliro_access_control_application` 或 :ref:`aliro_matter_access_control_application`）。
#. 使用 User Device 启动 Aliro UWB 测距会话，并从前方接近门锁。
   当雷达启动时（在激活距离内），``FrontBackDetection`` 模块为每个已处理结果记录一行日志：

   .. code-block:: console

      [side] FRONT | dist: 65cm | pratio_u6: 420000 | cir: 312 | blk: 3 | pdoa:+58.123

   ``[side]`` 字段显示 ``FRONT`` 或 ``BACK``，后面依次是距离、``p_ratio``（按 1,000,000 缩放）、绝对 CIR、噪声块数量和平均 PDOA（度）。
#. 验证门控行为：

   * 从前方在 ``MAX_ALLOWED_DISTANCE_CM`` 范围内接近应产生 ``FRONT`` 结果，并在距离和前/后门控都通过后允许门打开。
   * 从后方接近应产生 ``BACK`` 结果，即使距离在 ``MAX_ALLOWED_DISTANCE_CM`` 范围内也会阻止解锁。
   * 解锁后移动到超过 ``MAX_ALLOWED_DISTANCE_CM + EXIT_MARGIN_CM`` 应触发上锁（或在配置了锁模拟器时自动重新上锁）。

#. 要增加日志详细程度，请提高模块日志级别（``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_FRONT_BACK_DETECTION_LOG_LEVEL``、``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_RADAR_LOG_LEVEL`` 和 ``CONFIG_DOOR_LOCK_ALIRO_UWB_QM35_DIAGNOSTICS_LOG_LEVEL``），并为会话状态转换启用 ``CONFIG_DOOR_LOCK_ALIRO_UWB_SESSION_LOGGING``。

相关文档
*********************

* :ref:`wireless_technologies_uwb` — UWB 如何融入附加组件，包括访问策略概述。
* :ref:`aliro_access_manager` — 距离阈值和退出余量 Kconfig 选项。
* :ref:`uwb_integration` — QM35825 UWB 集成架构和协议栈交互。
* :ref:`uwb_custom_integration` — 移植第三方 UWB 模块（不包含此功能）。