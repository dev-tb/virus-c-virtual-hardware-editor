#!/bin/bash
# Install this editor in the current user's VST3 folder. Compatible with macOS Bash 3.2.
set -euo pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
umask 077

die() { printf 'Setup stopped. %s\n' "$*" >&2; exit 1; }
usage() {
    printf '%s\n' 'Usage: /bin/bash setup-macos.sh [--replace] [--local-build /path/to/editor.vst3]' \
                  '       /bin/bash setup-macos.sh --check'
}
product='Virus C - Virtual Hardware Editor'
name="$product.vst3"
id=com.virtualhardwareeditor.virusc
here=$(cd -P "$(dirname "$0")" && pwd)
source_bundle="$here/$name"
mode=package
replace=no
while [[ $# -gt 0 ]]; do
    case "$1" in
        --local-build)
            [[ $# -ge 2 && $mode == package ]] || { usage; exit 2; }
            mode=local
            source_bundle=$2
            shift ;;
        --replace) replace=yes ;;
        --check) [[ $mode == package ]] || { usage; exit 2; }; mode=check ;;
        --help|-h) usage; exit 0 ;;
        *) usage; exit 2 ;;
    esac
    shift
done
[[ $mode != check || $replace == no ]] || { usage; exit 2; }
[[ $(uname -s) == Darwin ]] || die 'Use macOS on Apple Silicon.'
[[ $(uname -m) == arm64 ]] || die 'Run Terminal natively on Apple Silicon. This build has no Intel slice.'
[[ $EUID -ne 0 && $HOME == /* && $HOME != / ]] || die 'Run as your normal user without sudo.'
folder="$HOME/Library/Audio/Plug-Ins/VST3"
target="$folder/$name"
system_copy="/Library/Audio/Plug-Ins/VST3/$name"

inspect_bundle() {
    local bundle=$1 binary="$1/Contents/MacOS/$product" plist="$1/Contents/Info.plist" links
    [[ -d $bundle && ! -L $bundle ]] || die "Expected a real bundle at $bundle"
    links=$(find "$bundle" -type l -print) || die 'Could not inspect the bundle.'
    [[ -z $links ]] || die 'Unexpected symbolic link in this editor bundle.'
    [[ -f $binary && -x $binary && -f $plist && -s "$bundle/Contents/Resources/moduleinfo.json" ]] ||
        die 'The VST3 is incomplete. Extract the entire archive with Archive Utility.'
    [[ $(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$plist") == "$id" ]] ||
        die 'Unexpected bundle identifier.'
    [[ $(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$plist") == "$product" ]] ||
        die 'Unexpected executable name.'
    [[ $(file -b "$binary") == *Mach-O*arm64* ]] || die 'Expected an arm64 Mach-O executable.'
}
verify_bundle() {
    codesign --verify --strict --verbose=2 "$1" ||
        die 'Signature verification failed. Get a fresh artifact or rebuild from reviewed source.'
}
report() {
    printf 'Verified the installed signature at %s\n' "$target"
    if xattr -p com.apple.quarantine "$target" >/dev/null 2>&1 ||
       xattr -p com.apple.quarantine "$target/Contents/MacOS/$product" >/dev/null 2>&1; then
        echo 'Download quarantine is present. See the Gatekeeper section of the README before rescanning.'
    fi
    if [[ -e $system_copy ]]; then
        printf 'Also found a system-wide copy at %s. Check which copy the host scans.\n' "$system_copy"
    fi
    echo 'Use a native Apple Silicon VST3 host and rescan. This check cannot establish host approval.'
}
if [[ $mode == check ]]; then
    inspect_bundle "$target"
    verify_bundle "$target"
    report
    exit 0
fi

[[ $source_bundle == /* ]] || source_bundle="$PWD/$source_bundle"
[[ ${source_bundle##*/} == "$name" ]] || die "Expected the complete $name bundle."
inspect_bundle "$source_bundle"
if [[ $mode == package ]]; then
    # Never make a damaged download pass by signing it again.
    verify_bundle "$source_bundle"
elif xattr -p com.apple.quarantine "$source_bundle" >/dev/null 2>&1 ||
     xattr -p com.apple.quarantine "$source_bundle/Contents/MacOS/$product" >/dev/null 2>&1; then
    die 'Use --local-build only with your own build output. Downloaded packages require the normal verification path.'
fi
mkdir -p "$folder"
[[ ! -L $target ]] || die 'The destination is a symbolic link. Resolve it manually.'
if [[ -e $target ]]; then
    [[ -d $target && $replace == yes ]] || die 'Existing installation left intact. Quit the DAW and use --replace to back it up first.'
fi

work=$(mktemp -d "$folder/.virus-c-setup.XXXXXXXX")
backup=''
installed=no
cleanup() {
    local status=$?
    trap - EXIT
    if [[ $status != 0 ]]; then
        if [[ $installed == yes ]]; then
            mv "$target" "$work/failed" || echo 'Could not move the failed installation.' >&2
        fi
        if [[ -n $backup && -d $backup && ! -e $target && ! -L $target ]]; then
            mv "$backup" "$target" || printf 'Restore the previous version from %s\n' "$backup" >&2
        fi
    fi
    rm -rf "$work"
    exit "$status"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
staged="$work/$name"
ditto "$source_bundle" "$staged"
inspect_bundle "$staged"
if [[ $mode == local ]]; then
    # JUCE may write moduleinfo.json after its signing step. Seal the completed local copy.
    codesign --force --sign - --timestamp=none "$staged"
fi
verify_bundle "$staged"
if [[ -d $target ]]; then
    [[ ! -L $target && $replace == yes ]] || die 'Destination changed during setup.'
    backups="$HOME/Library/Application Support/$product/VST3 Backups"
    mkdir -p "$backups"
    backup="$(mktemp -d "$backups/previous.XXXXXXXX")/$name"
    mv "$target" "$backup"
    printf 'Previous version saved at %s\n' "$backup"
fi
[[ ! -e $target && ! -L $target ]] || die 'Destination changed during setup.'
mv "$staged" "$target"
installed=yes
verify_bundle "$target"
report
