#!/bin/zsh
set -euo pipefail

repo_dir="${0:A:h:h}"

/usr/bin/plutil -lint "$repo_dir/AMDMicrophone/Info.plist"
/usr/bin/grep -q 'MIT License' "$repo_dir/LICENSE"
/usr/bin/grep -q 'AMDMIC_PROFILE_GENERIC' "$repo_dir/AMDMicrophone/AMDMicrophoneProfile.hpp"
/usr/bin/grep -q 'AMDMIC_PROFILE_RYZEN_5500U_RIGHT_GAIN2' "$repo_dir/AMDMicrophone/AMDMicrophoneProfile.hpp"

if /usr/bin/grep -R -nE '/Users/|Serial Number|Hardware UUID|Provisioning UDID' \
    "$repo_dir/README.md" "$repo_dir/README.zh-CN.md" "$repo_dir/RELEASE_NOTES.md" \
    "$repo_dir/AMDMicrophone" "$repo_dir/Scripts/build.sh" "$repo_dir/Scripts/install.sh" \
    "$repo_dir/Scripts/rollback.sh" "$repo_dir/Scripts/check.sh"; then
    print -u2 -- "Local or identifying data found"
    exit 1
fi

"$repo_dir/Scripts/build.sh"

expected=2
actual=$(/usr/bin/find "$repo_dir/dist" -maxdepth 1 -name '*.zip' | /usr/bin/wc -l | /usr/bin/tr -d ' ')
[[ "$actual" == "$expected" ]] || { print -u2 -- "Expected $expected zip assets, found $actual"; exit 1; }

(
    cd "$repo_dir/dist"
    /usr/bin/shasum -a 256 -c SHA256SUMS.txt
)

print -- "All source, build, package, signature and checksum checks passed."
