#!/bin/bash
# Test the actual extracted, signed package without using the runner's real VST3 folder.
set -euo pipefail
package=${1:?Pass the extracted package directory}
temp=$(mktemp -d "${TMPDIR:-/tmp}/vce-test.XXXXXXXX")
trap 'rm -rf "$temp"' EXIT
export HOME="$temp/Test User"
mkdir -p "$HOME"
name='Virus C - Virtual Hardware Editor.vst3'
installed="$HOME/Library/Audio/Plug-Ins/VST3/$name"
setup() { /bin/bash "$package/setup-macos.sh" "$@"; }
reject() {
    if setup "$@"; then
        echo 'Expected setup to reject this case' >&2
        exit 1
    fi
}
reject --check
setup
setup --check
reject
setup --replace
test -d "$HOME/Library/Application Support/Virus C - Virtual Hardware Editor/VST3 Backups"/previous.*/"$name"
setup --check

# Change only an expendable copy. A bad sealed resource must never replace the working one.
ditto "$package" "$temp/broken"
printf ' ' >> "$temp/broken/$name/Contents/Resources/moduleinfo.json"
if /bin/bash "$temp/broken/setup-macos.sh" --replace; then
    echo 'A changed package installed unexpectedly' >&2
    exit 1
fi
setup --check
cmp "$package/$name/Contents/Resources/moduleinfo.json" "$installed/Contents/Resources/moduleinfo.json"

# Exercise signing from the local build tree, independently of the signed package.
local_output=${2:?Pass a local build directory}
cmp "$local_output/Contents/Resources/moduleinfo.json" "$installed/Contents/Resources/moduleinfo.json"
setup --local-build "$local_output" --replace
setup --check
