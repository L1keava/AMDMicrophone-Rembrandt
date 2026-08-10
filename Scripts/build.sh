#!/bin/zsh
set -euo pipefail

repo_dir="${0:A:h:h}"
version="1.0.0"
build_root="$repo_dir/build"
dist_dir="$repo_dir/dist"

if ! /usr/bin/xcrun --find xcodebuild >/dev/null 2>&1; then
    xcode_app=$(/usr/bin/find /Applications -maxdepth 1 -type d -name 'Xcode*.app' \
        -print | /usr/bin/sort | /usr/bin/tail -n 1)
    [[ -n "$xcode_app" ]] || { print -u2 -- "A full Xcode installation is required"; exit 1; }
    export DEVELOPER_DIR="$xcode_app/Contents/Developer"
fi
xcodebuild_bin=$(/usr/bin/xcrun --find xcodebuild)
[[ -d "$repo_dir/MacKernelSDK/Headers" ]] || {
    print -u2 -- "MacKernelSDK is missing; run: git submodule update --init --recursive"
    exit 1
}

/bin/mkdir -p "$dist_dir"

build_profile() {
    local profile_id="$1"
    local asset_suffix="$2"
    local profile_name="$3"
    local profile_build="$build_root/$asset_suffix"
    local stage_dir="$dist_dir/stage-$asset_suffix"
    local package_dir="$stage_dir/AMDMicrophone-Continuity-v$version-$asset_suffix"
    local staged_kext="$package_dir/AMDMicrophoneContinuity.kext"
    local asset="$dist_dir/AMDMicrophone-Continuity-v$version-$asset_suffix.zip"
    local build_log="$build_root/build-$asset_suffix.log"

    /bin/mkdir -p "$build_root"
    if ! "$xcodebuild_bin" \
        -project "$repo_dir/AMDMicrophone.xcodeproj" \
        -scheme AMDMicrophone \
        -configuration Release \
        "SYMROOT=$profile_build" \
        "GCC_PREPROCESSOR_DEFINITIONS=AMDMIC_PROFILE=$profile_id" \
        clean build >"$build_log" 2>&1; then
        /usr/bin/tail -n 120 "$build_log" >&2
        exit 1
    fi
    print -- "Built $asset_suffix profile"

    local built_kext="$profile_build/Release/AMDMicrophone.kext"
    [[ -d "$built_kext" ]] || { print -u2 -- "Missing build output: $built_kext"; exit 1; }

    /bin/rm -rf "$stage_dir"
    /bin/mkdir -p "$package_dir/Scripts"
    /usr/bin/ditto "$built_kext" "$staged_kext"
    /usr/bin/ditto "$repo_dir/README.md" "$package_dir/README.md"
    /usr/bin/ditto "$repo_dir/README.zh-CN.md" "$package_dir/README.zh-CN.md"
    /usr/bin/ditto "$repo_dir/LICENSE" "$package_dir/LICENSE"
    /usr/bin/ditto "$repo_dir/Scripts/install.sh" "$package_dir/Scripts/install.sh"
    /usr/bin/ditto "$repo_dir/Scripts/rollback.sh" "$package_dir/Scripts/rollback.sh"
    /usr/bin/ditto "$repo_dir/Scripts/check.sh" "$package_dir/Scripts/check.sh"
    /usr/bin/codesign --force --deep --sign - "$staged_kext"

    local plist="$staged_kext/Contents/Info.plist"
    local executable="$staged_kext/Contents/MacOS/AMDMicrophone"
    [[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist")" == \
        "com.stationk9.AMDMicrophoneContinuity" ]]
    [[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")" == "$version" ]]
    /usr/bin/codesign --verify --deep --strict "$staged_kext"
    /usr/bin/strings "$executable" | /usr/bin/grep -q "$profile_name"

    /bin/rm -f "$asset"
    /usr/bin/ditto -c -k --sequesterRsrc --keepParent "$package_dir" "$asset"
}

build_profile 0 Generic generic-continuity
build_profile 1 Ryzen5500U ryzen-5500u-right-gain2

(
    cd "$dist_dir"
    /usr/bin/shasum -a 256 AMDMicrophone-Continuity-v"$version"-*.zip > SHA256SUMS.txt
)

print -- "Release packages:"
/bin/ls -lh "$dist_dir"/*.zip "$dist_dir/SHA256SUMS.txt"
