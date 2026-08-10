#!/bin/zsh
set -euo pipefail

backup_dir=$(/usr/bin/find /Library/Extensions.disabled -maxdepth 1 -type d \
    -name 'AMDMicrophoneContinuity-backup-*' -print 2>/dev/null | /usr/bin/sort | /usr/bin/tail -n 1)
[[ -n "$backup_dir" ]] || {
    print -u2 -- "No AMDMicrophone Continuity backup was found."
    exit 1
}

disabled_dir="/Library/Extensions.disabled/AMDMicrophoneContinuity-rollback-$(/bin/date +%Y%m%d-%H%M%S)"
print -- "Restoring from: $backup_dir"
/usr/bin/sudo -v
/usr/bin/sudo /bin/mkdir -p "$disabled_dir"

for name in AMDMicrophone.kext AMDMicrophoneContinuity.kext AMDMicrophoneClockMatch.kext AMDMicrophoneClockLab.kext AMDMicrophoneSourceLab.kext; do
    current="/Library/Extensions/$name"
    if [[ -e "$current" ]]; then
        /usr/bin/sudo /bin/mv "$current" "$disabled_dir/$name"
    fi
done

restored=0
for name in AMDMicrophone.kext AMDMicrophoneContinuity.kext AMDMicrophoneClockMatch.kext AMDMicrophoneClockLab.kext AMDMicrophoneSourceLab.kext; do
    if [[ -e "$backup_dir/$name" ]]; then
        /usr/bin/sudo /bin/mv "$backup_dir/$name" "/Library/Extensions/$name"
        /usr/bin/sudo /usr/sbin/chown -R root:wheel "/Library/Extensions/$name"
        /usr/bin/sudo /bin/chmod -R go-w "/Library/Extensions/$name"
        restored=1
    fi
done

if (( restored == 1 )); then
    print -- "Previous driver restored on disk. Restart macOS to load it."
else
    print -- "The previous state contained no AMDMicrophone kext."
    print -- "AMDMicrophone Continuity was removed from /Library/Extensions. Restart macOS."
fi
