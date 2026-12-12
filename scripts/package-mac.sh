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
codesign --verify --deep --strict "$bundle"
ditto -c -k --keepParent --norsrc "$bundle" "$out"
mkdir "$stage/check"
ditto -x -k "$out" "$stage/check"
verified="$stage/check/CoachTicketDesk.app"
codesign --verify --deep --strict "$verified"
"$verified/Contents/MacOS/CoachTicketDesk" --smoke
printf 'Verified %s\n' "$out"
