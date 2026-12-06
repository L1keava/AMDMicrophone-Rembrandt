# AMDMicrophone Continuity

[简体中文](README.zh-CN.md)

An experimental macOS kernel extension for the digital PDM microphone attached to AMD Rembrandt ACPs. It adds ring-buffer continuity fixes to the original [AMDMicrophone](https://github.com/qhuyduong/AMDMicrophone) driver. Renoir ACP remains available as a compatibility target.

## Package

Use the `Generic` continuity package for Rembrandt ACP revision `0x60`.

It preserves the upstream audio signal path and replaces only the DMA continuity and timestamp behavior for the active ACP generation.

## Supported scope

Required hardware:

- x86_64 Hackintosh laptop with an AMD Renoir/Rembrandt-compatible ACP digital PDM microphone;
- ACP PCI device `1022:15e2`, class `0x048000`, revision `0x01` (Renoir) or `0x60` (Rembrandt ACP6x);
- microphone input routed through ACP/PDM rather than the HDA codec.

Rembrandt ACP6x support is the primary validated path. Recordings can be verified with Voice Memos or another CoreAudio-based application. The Renoir ACP3x revision `0x01` remains supported as a compatibility path.

Not currently supported or claimed:

- HDA-connected microphones;
- ACP revisions other than Renoir `0x01` and Rembrandt `0x60`, even if a similar PCI function is present;
- Apple silicon or genuine Macs;
- loading from OpenCore's `EFI/OC/Kexts`. The legacy `IOAudioFamily` dependency may load too late, so the supported installation path is `/Library/Extensions`.

## How the continuity fix works

The ACP DMA linear-position counter is monotonic and does not reset for each input stream. The driver therefore captures the counter baseline **before** enabling PDM DMA, aligning relative byte zero with ring-buffer byte zero. Renoir and Rembrandt use different power, interrupt and DMA-memory-map registers; the driver selects the corresponding register and SRAM mapping from the PCI revision.

DMA interrupts are not guaranteed to arrive at the exact byte where the ring buffer wraps. Testing `byteCount % BUFFER_SIZE == 0` can permanently miss a wrap and its `IOAudioEngine` timestamp. This version compares loop numbers instead and timestamps every observed wrap crossing. Runtime counters expose interrupt, timestamp and missed-loop totals through IORegistry.

The fix does not resample audio and does not change the advertised 48 kHz rate.

## Installation

This is an experimental legacy kext. Keep a bootable recovery path and a known-good backup.

As with upstream AMDMicrophone, the current `/Library/Extensions` method requires untrusted-kext loading to be allowed. The upstream configuration uses OpenCore NVRAM `csr-active-config=01000000` (`CSR_ALLOW_UNTRUSTED_KEXTS`). Lowering macOS security has consequences; do not change it unless you understand and accept the risk.

1. Download the `Generic` package zip and `SHA256SUMS.txt` from the GitHub Release.
2. Verify the download:

   ```sh
   shasum -a 256 -c SHA256SUMS.txt
   ```

3. Extract the selected zip and run:

   ```sh
   ./Scripts/install.sh ./AMDMicrophoneContinuity.kext
   ```

4. Restart macOS.
5. Confirm the loaded fix:

   ```sh
   ./Scripts/check.sh
   ```

The installer changes only known AMDMicrophone variants under `/Library/Extensions`. It does not modify EFI. Previous variants are moved to a timestamped directory under `/Library/Extensions.disabled`.

## Rollback

From the same extracted package:

```sh
./Scripts/rollback.sh
```

Restart macOS after rollback. The script restores the latest backup made by `install.sh`; if no AMDMicrophone kext existed before installation, it removes the current kext instead.

## Build

Requirements: a full Xcode installation and the included MacKernelSDK submodule.

```sh
git submodule update --init --recursive
./Scripts/verify.sh
```

`verify.sh` builds the available packages, verifies bundle metadata and ad-hoc signatures, checks the archives and validates SHA-256 checksums. Outputs are written to `dist/`.

Profile constants are defined in [`AMDMicrophoneProfile.hpp`](AMDMicrophone/AMDMicrophoneProfile.hpp). New hardware profiles should use a separate compile-time profile instead of silently changing the Generic behavior.

## Diagnostics

After an application has recorded and stopped, `Scripts/check.sh` reports the active profile and the latest `DMAMissedLoopCount`. Detailed counters are available under the `AMDMicrophoneEngine` IORegistry node:

- `DMAInterruptCount`
- `DMALoopTimestampCount`
- `DMAMissedLoopCount`
- `DMAFinalLoopCount`
- `InputOverloadFrameCount`
- `AMDMicrophoneACPGeneration`

## License and credit

MIT licensed. This project is derived from AMDMicrophone by Huy Duong; the original copyright and license are retained. MacKernelSDK has its own license in the submodule.
