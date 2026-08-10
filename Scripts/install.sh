#!/bin/zsh
set -euo pipefail

[[ $# == 1 ]] || {
    print -u2 -- "Usage: $0 /path/to/AMDMicrophoneContinuity.kext"
    exit 2
}

kext="${1:A}"
plist="$kext/Contents/Info.plist"
executable="$kext/Contents/MacOS/AMDMicrophone"
install_path="/Library/Extensions/AMDMicrophoneContinuity.kext"
backup_root="/Library/Extensions.disabled"
backup_dir="$backup_root/AMDMicrophoneContinuity-backup-$(/bin/date +%Y%m%d-%H%M%S)"
expected_id="com.stationk9.AMDMicrophoneContinuity"
committed=0

fail() {
    print -u2 -- "Error: $1"
    exit 1
}

[[ -d "$kext" && -f "$plist" && -f "$executable" ]] || fail "Invalid kext bundle: $kext"
bundle_id=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist")
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")
[[ "$bundle_id" == "$expected_id" ]] || fail "Unexpected bundle identifier: $bundle_id"
[[ "$version" == "1.0.0" ]] || fail "Unexpected version: $version"
/usr/bin/codesign --verify --deep --strict "$kext" || fail "Code signature verification failed"

if /usr/bin/strings "$executable" | /usr/bin/grep -q 'ryzen-5500u-right-gain2'; then
    profile="Ryzen5500U"
elif /usr/bin/strings "$executable" | /usr/bin/grep -q 'generic-continuity'; then
    profile="Generic"
else
    fail "The build profile could not be identified"
fi

print -- "Installing AMDMicrophone Continuity v$version ($profile)."
print -- "Only /Library/Extensions AMDMicrophone variants are changed; EFI is not modified."
/usr/bin/sudo -v
/usr/bin/sudo /bin/mkdir -p "$backup_dir"

rollback_on_error() {
    local status=$?
    if (( status != 0 && committed == 0 )); then
        print -u2 -- "Installation failed; restoring the previous driver."
        if [[ -e "$install_path" ]]; then
            /usr/bin/sudo /bin/mv "$install_path" "$backup_dir/failed-AMDMicrophoneContinuity.kext" || true
        fi
        for name in AMDMicrophone.kext AMDMicrophoneContinuity.kext AMDMicrophoneClockMatch.kext AMDMicrophoneClockLab.kext AMDMicrophoneSourceLab.kext; do
            if [[ -e "$backup_dir/$name" && ! -e "/Library/Extensions/$name" ]]; then
                /usr/bin/sudo /bin/mv "$backup_dir/$name" "/Library/Extensions/$name" || true
            fi
        done
    fi
    return $status
}
trap rollback_on_error EXIT

for name in AMDMicrophone.kext AMDMicrophoneContinuity.kext AMDMicrophoneClockMatch.kext AMDMicrophoneClockLab.kext AMDMicrophoneSourceLab.kext; do
    current="/Library/Extensions/$name"
    if [[ -e "$current" ]]; then
        /usr/bin/sudo /bin/mv "$current" "$backup_dir/$name"
    fi
done

/usr/bin/sudo /usr/bin/ditto "$kext" "$install_path"
/usr/bin/sudo /usr/sbin/chown -R root:wheel "$install_path"
/usr/bin/sudo /bin/chmod -R go-w "$install_path"
/usr/bin/sudo /usr/bin/codesign --verify --deep --strict "$install_path"
/usr/bin/sudo /usr/bin/kmutil print-diagnostics -z -p "$install_path"

set +e
stage_output=$(/usr/bin/sudo /usr/bin/kmutil load -z -e -p "$install_path" 2>&1)
stage_status=$?
set -e
print -- "$stage_output"
if (( stage_status != 0 && stage_status != 28 )); then
    fail "kmutil returned $stage_status"
fi

committed=1
trap - EXIT
print -- "Installed on disk. Backup: $backup_dir"
print -- "Restart macOS, then run Scripts/check.sh."
