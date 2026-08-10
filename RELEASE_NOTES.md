# AMDMicrophone Continuity v1.0.0

Initial public release / 首个公开版本。

## English

- Generic build with the upstream audio signal path and the common DMA continuity fix.
- Ryzen 5 5500U build with the validated right-channel, 48 kHz, clock 7, decimation 2 and hardware-gain-2 profile.
- Pre-DMA position baseline and loop-crossing timestamps.
- Runtime continuity and overload counters in IORegistry.
- Bilingual documentation, guarded installer, rollback and runtime check scripts.

Choose exactly one profile. `Ryzen5500U` is the hardware-validated profile; `Generic` is the compatibility starting point for other supported Renoir systems.

## 中文

- Generic 版本保留上游音频处理，并加入通用 DMA 连续性修复。
- Ryzen 5 5500U 版本采用已验证的右声道、48 kHz、时钟 7、抽取率 2、硬件增益 2 配置。
- 在 DMA 启用前建立位置基准，按环形缓冲区跨圈更新时间戳。
- 通过 IORegistry 提供连续性与过载计数。
- 提供中英双语文档、安全安装、回滚和运行状态检查脚本。

两个 Profile 只能选择一个。`Ryzen5500U` 是经过实机验证的配置；其他受支持的 Renoir 设备应从 `Generic` 开始。
