#!/bin/zsh
set -euo pipefail

bundle_id="com.stationk9.AMDMicrophoneContinuity"
loaded=$(/usr/bin/kmutil showloaded --list-only 2>/dev/null || true)
print -- "$loaded" | /usr/bin/grep -q "$bundle_id" || {
    print -u2 -- "AMDMicrophone Continuity is not loaded. Install it and restart macOS first."
    exit 1
}

engine=$(/usr/sbin/ioreg -r -c AMDMicrophoneEngine -d 1 2>/dev/null || true)
print -- "$engine" | /usr/bin/grep -q 'ContinuityBaselineBeforeDMA.*Yes' || {
    print -u2 -- "The pre-DMA baseline fix is not active."
    exit 1
}
print -- "$engine" | /usr/bin/grep -q 'ContinuityWrapCrossingTimestamp.*Yes' || {
    print -u2 -- "The wrap-crossing timestamp fix is not active."
    exit 1
}

profile=$(print -- "$engine" | /usr/bin/sed -nE 's/.*"AMDMicrophoneProfile" = "([^"]+)".*/\1/p' | /usr/bin/head -n 1)
clock=$(print -- "$engine" | /usr/bin/sed -nE 's/.*"PDMClockControlReadback" = ([0-9]+).*/\1/p' | /usr/bin/head -n 1)
gain=$(print -- "$engine" | /usr/bin/sed -nE 's/.*"PDMHardwareGainReadback" = ([0-9]+).*/\1/p' | /usr/bin/head -n 1)
missed=$(print -- "$engine" | /usr/bin/sed -nE 's/.*"DMAMissedLoopCount" = ([0-9]+).*/\1/p' | /usr/bin/head -n 1)

print -- "AMDMicrophone Continuity is active."
print -- "  profile=${profile:-unknown} clock=${clock:-not-started} gain=${gain:-not-started} missedLoops=${missed:-not-stopped}"
