# AMDMicrophone Continuity

[English](README.md)

这是一个实验性的 macOS 内核扩展，用于连接在 AMD Rembrandt ACP 上的数字 PDM 麦克风。它在原版 [AMDMicrophone](https://github.com/qhuyduong/AMDMicrophone) 基础上加入环形缓冲区连续性修复，并以 Rembrandt 为主要支持目标，同时保留 Renoir ACP 的兼容支持。

## 安装包

Rembrandt ACP 修订号 `0x60` 使用 `Generic` 连续性安装包。

该安装包保留上游音频信号处理，只根据 ACP 型号修正 DMA 连续性和时间戳行为。

## 适用范围

必要硬件条件：

- x86_64 黑苹果笔记本，使用兼容 Renoir/Rembrandt 的 ACP 数字 PDM 麦克风；
- ACP PCI 设备为 `1022:15e2`、类别 `0x048000`、Renoir 修订号 `0x01` 或 Rembrandt ACP6x 修订号 `0x60`；
- 麦克风输入连接到 ACP/PDM，而不是 HDA 编解码器。

Rembrandt ACP6x 是主要支持和验证目标，可使用语音备忘录或其他 CoreAudio 应用验证录音。Renoir ACP3x 修订号 `0x01` 继续作为兼容目标提供支持。

目前不支持或不保证：

- 连接在 HDA 上的麦克风；
- 除 Renoir `0x01` 和 Rembrandt `0x60` 之外的 ACP 修订版本，即使存在相似的 PCI 功能；
- Apple 芯片或真正的 Mac；
- 从 OpenCore 的 `EFI/OC/Kexts` 加载。传统 `IOAudioFamily` 依赖可能加载过晚，因此目前支持的安装位置是 `/Library/Extensions`。

## 连续性修复原理

ACP 的 DMA 线性位置计数器持续递增，不会在每次开始录音时归零。因此驱动在启用 PDM DMA **之前**记录计数器基准，让相对字节 0 与环形缓冲区字节 0 对齐。

Renoir 与 Rembrandt 使用不同的电源、外部中断和 DMA 内存映射寄存器；驱动会根据 PCI 修订号选择对应的寄存器及 SRAM 映射。

DMA 中断不保证刚好落在环形缓冲区回绕的精确字节上。如果用 `byteCount % BUFFER_SIZE == 0` 判断，可能永久错过一次回绕以及对应的 `IOAudioEngine` 时间戳。本版改为比较缓冲区循环编号，每次检测到跨越循环边界时更新时间戳，并通过 IORegistry 暴露中断数、时间戳数和漏报数。

该修复不重采样，也不会改变对外声明的 48 kHz 采样率。

## 安装

这是实验性传统 kext。请保留可启动的恢复方式和已知可用的备份。

与上游 AMDMicrophone 一样，目前从 `/Library/Extensions` 加载需要允许未受信任的 kext。上游方案使用 OpenCore NVRAM 的 `csr-active-config=01000000`（`CSR_ALLOW_UNTRUSTED_KEXTS`）。降低 macOS 安全设置存在风险，不理解或不接受风险时不要修改。

1. 从 GitHub Release 下载 `Generic` 安装包压缩包和 `SHA256SUMS.txt`。
2. 校验下载：

   ```sh
   shasum -a 256 -c SHA256SUMS.txt
   ```

3. 解压所选压缩包并执行：

   ```sh
   ./Scripts/install.sh ./AMDMicrophoneContinuity.kext
   ```

4. 重启 macOS。
5. 确认修复已经加载：

   ```sh
   ./Scripts/check.sh
   ```

安装脚本只处理 `/Library/Extensions` 下已知的 AMDMicrophone 变体，不会修改 EFI。旧版会移动到 `/Library/Extensions.disabled` 下带时间戳的备份目录。

## 回滚

在同一个解压目录中执行：

```sh
./Scripts/rollback.sh
```

回滚后重启 macOS。脚本会恢复 `install.sh` 创建的最近一次备份；如果安装前没有任何 AMDMicrophone kext，则会移除当前版本。

## 构建

需要完整 Xcode 和仓库自带的 MacKernelSDK 子模块。

```sh
git submodule update --init --recursive
./Scripts/verify.sh
```

`verify.sh` 会构建可用安装包，校验 Bundle 元数据和临时签名，检查压缩包并验证 SHA-256。输出位于 `dist/`。

Profile 常量集中在 [`AMDMicrophoneProfile.hpp`](AMDMicrophone/AMDMicrophoneProfile.hpp)。增加新机器支持时应创建新的编译期 Profile，不应静默改变 Generic 的行为。

## 诊断

应用完成一次录音并停止后，`Scripts/check.sh` 会显示当前 Profile 和最近一次 `DMAMissedLoopCount`。详细计数位于 IORegistry 的 `AMDMicrophoneEngine` 节点：

- `DMAInterruptCount`
- `DMALoopTimestampCount`
- `DMAMissedLoopCount`
- `DMAFinalLoopCount`
- `InputOverloadFrameCount`
- `AMDMicrophoneACPGeneration`

## 许可证与致谢

本项目采用 MIT 许可证，基于 Huy Duong 的 AMDMicrophone；保留原作者版权和许可信息。MacKernelSDK 子模块使用其自身许可证。
