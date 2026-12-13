#!/bin/sh
# Run from the repository root. Use an unsynchronised staging directory so
# Finder attributes attached by cloud file providers cannot break signing.
set -eu
: "${QT_ROOT:?Set QT_ROOT to your Qt macOS kit}"
stage=$(mktemp -d "${TMPDIR:-/tmp}/coach-package.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
bundle="$stage/CoachTicketDesk.app"
out="${1:-out/CoachTicketDesk-macOS.zip}"
mkdir -p "$(dirname "$out")"
cp -RX build/CoachTicketDesk.app "$bundle"
"$QT_ROOT/bin/macdeployqt" "$bundle" -always-overwrite -codesign=-
find "$bundle/Contents/PlugIns" -type f -name 'libq*.dylib' -exec chflags nohidden {} +
codesign --verify --deep --strict "$bundle"
ditto -c -k --keepParent --norsrc "$bundle" "$stage/package.zip"
mkdir "$stage/check" "$stage/tmp"
ditto -x -k "$stage/package.zip" "$stage/check"
verified="$stage/check/CoachTicketDesk.app"
cocoa="$verified/Contents/PlugIns/platforms/libqcocoa.dylib"
test -f "$cocoa"
codesign --verify --deep --strict "$verified"
smoke() {
    env -i HOME="$HOME" PATH=/usr/bin:/bin:/usr/sbin:/sbin TMPDIR="$stage/tmp" \
        QT_QPA_PLATFORM=cocoa "$verified/Contents/MacOS/CoachTicketDesk" --smoke
}
smoke

# Reproduce the Finder launch failure on a disposable extraction. A hidden
# plugin must work without altering the signed bundle or leaving a copy.
chflags hidden "$cocoa"
smoke
test -n "$(find "$cocoa" -flags +hidden -print)"
test -z "$(find "$stage/tmp" -name 'CoachTicketDesk-plugins-*' -print)"
codesign --verify --deep --strict "$verified"

# A damaged installation should report the problem before Qt can abort.
mv "$cocoa" "$stage/missing.dylib"
result=0
smoke 2>"$stage/missing.log" || result=$?
if [ "$result" -ne 1 ] || ! grep -q 'Cannot prepare the bundled Qt plugins' "$stage/missing.log"; then
    cat "$stage/missing.log" >&2
    echo "Unexpected exit status with missing Cocoa plugin: $result" >&2
    exit 1
fi
cp "$stage/package.zip" "$out"
printf 'Verified %s\n' "$out"
