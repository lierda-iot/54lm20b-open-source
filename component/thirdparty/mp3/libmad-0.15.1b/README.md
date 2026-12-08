# libmad 0.15.1b — Zephyr / Cortex-M33 接入

来源：参考工程 `cat1.bis_opencpu_internal/components/thirdparty/mp3/libmad-0.15.1b/`。
原始许可见 COPYING、COPYRIGHT（GPL v2 或后续版本），保留各源码版权头。

目录结构：

```text
mp3/
├── CMakeLists.txt         # MP3 组件构建入口，按配置引入 libmad
├── Kconfig               # MP3 配置入口
└── libmad-0.15.1b/
    ├── CMakeLists.txt     # 解码库源码清单、src 头文件路径和链接
    ├── Kconfig
    ├── COPYING / COPYRIGHT / CREDITS
    ├── README.md
    └── src/              # C 源码、头文件、配置头和 .dat 数据表
```

codec 例程从 `component/thirdparty/mp3/` 接入 CMake 和 Kconfig。
启用 `CONFIG_OPENSDK_LIBMAD` 后编译并链接 `opensdk_libmad`，对外提供
`libmad-0.15.1b/src/` 头文件目录。当前 Zephyr 工程使用 CMake/Ninja，无需参考工程的 Makefile。

复制低层解码所需 C、头文件和数据表，未复制 CAT.1 二进制接口、旧汇编、
POSIX 高层 decoder 或参考工程生成的 mad.h。原文件统一为 LF 换行并清理少量空白格式；
`src/layer3.c` 的 fastsdct 输出形参由 `[18]` 改为实际访问所需的 `[17]`（最高下标 16），
消除传入 `&X[1]` 时的 GCC 大小告警，不改变算法或写入范围。
新增 CMakeLists.txt、Kconfig、src/mp3_config.h、src/memory.c 和本文档。

使用 FPM_64BIT 通用 C 定点乘法、OPT_SPEED 合成配置、ILP32 类型检查和
`-fwrapv`。malloc/calloc/free 映射到独立 16 KiB Zephyr heap；统计请求字节峰值，
不含分配器与分配头开销。解码主上下文和输入区由 codec 例程静态持有。
所有功能测试直接在 codec 例程上板进行。
