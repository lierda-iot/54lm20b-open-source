.. \_wireless\_technologies\_uwb:



超宽带（UWB）

\####################



.. contents::

&#x20;  :local:

&#x20;  :depth: 2



超宽带（UWB）是一种短距离无线电技术，它使用低能量水平的极短脉冲，在非常宽的频谱（带宽超过 500 MHz）上传输。

这些短脉冲使接收器能够高精度地测量信号的飞行时间，因此 UWB 非常适合在两个设备之间进行精确且安全的距离测量（测距）。



在访问控制应用中，UWB 可实现免手动、基于接近的解锁：Reader 测量智能手机的距离，并在用户靠近时自动打开锁，然后在用户离开时重新上锁。

在 `Connectivity Standards Alliance`\_ (CSA) 定义的 Aliro 协议中，UWB 是 Bluetooth® LE 传输的可选扩展，提供用于做出这些基于距离的访问决策的安全测距。



关于 Aliro 的一般介绍以及 UWB 如何与其他传输方式配合，请参见 :ref:`wireless\_technologies\_aliro` 和 `Aliro Technology`\_ 页面。



.. note::



&#x20;  本参考不支持仅 Bluetooth LE 的 Aliro 传输变体。

&#x20;  在 `nRF5340 DK`\_ 和 `nRF54LM20 DK`\_ 上，通过外部 UWB 模块支持带 UWB 的 Bluetooth LE 上的 Aliro。



概述

\*\*\*\*\*\*\*\*



在 |REPO\_NAME| 中，UWB 从不单独使用。

Bluetooth LE 承载 Aliro Access Protocol 和 UWB 测距会话建立；关于该传输的 Bluetooth LE 侧，请参见 :ref:`aliro\_ble\_transport`。

UWB 执行安全测距，测量 User Device 与 Reader 之间的距离，Aliro Access Manager 使用连续距离报告来驱动锁。



UWB 非常适合免手动、基于接近的访问，原因如下：



\* 无需用户将设备触碰 Reader 即可实现走近并解锁的体验。

\* 安全距离测量，能够抵抗中继攻击。

\* 可配置的解锁和重新上锁距离，以实现稳定的免手动行为。

\* 协议栈和驱动程序支持多个 UWB 会话。

&#x20; 关于当前 Access Manager 会话限制，请参见 :ref:`known\_issues\_and\_limitations`。



在附加组件中的角色

==================



UWB 并非在 nRF SoC 本身上实现。

|REPO\_NAME| 驱动通过 SPI 连接的外部 UWB 模块，并提供应用集成层和 Aliro 协议栈接口以与其交互。



参考实现支持 Qorvo `QM35825`\_ UWB SoC，并附带一个适配器库，将 Aliro UWB 会话语义映射到 Qorvo 固件。



.. note::



&#x20;  |QM35\_EXPERIMENTAL\_NOTE|

&#x20;  关于架构和构建选项，请参见 :ref:`uwb\_integration`。



平台抽象 API 允许用其他供应商的 UWB 无线电替换默认模块；移植指南请参见 :ref:`uwb\_custom\_integration`。



关于架构、分层和默认硬件，请参见 :ref:`uwb\_integration`、:ref:`aliro\_application\_interactions` 和 :ref:`hw\_requirements\_uwb\_module`。



访问策略

=========



Aliro Access Manager 将 UWB 距离测量转换为锁操作：



\* 解锁 — 当测量距离小于或等于配置的最大允许距离时。

\* 上锁 — 当测量距离超过允许距离加上可配置的退出余量时。



退出余量可防止当测量距离在阈值附近波动时，锁与解锁快速切换。

关于 Kconfig 选项，请参见 :ref:`aliro\_access\_manager`。



前/后消歧

==========



启用前/后消歧后，额外的 UWB 雷达会话会确定用户位于门的前方还是后方。

这可防止当用户位于入口点的错误一侧时发生解锁。

关于算法细节和配置参数，请参见 :ref:`uwb\_disambiguation`。



以下页面更详细地介绍 UWB 集成：



.. toctree::

&#x20;  :maxdepth: 2

&#x20;  :glob:

&#x20;  :caption: 子页面：



&#x20;  uwb\_integration.rst

&#x20;  uwb\_custom\_integration.rst

&#x20;  uwb\_disambiguation.rst

