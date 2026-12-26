#!/bin/zsh
set -eu
cd "$(dirname "$0")"
output="${1:-$PWD/build}"
mkdir -p "$output"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
app="$tmp/cqdslight.app"
ic="$tmp/AppIcon.iconset"
mkdir -p "$app/Contents/"{MacOS,Resources} "$ic"
swift Assets/Icon.swift "$tmp/icon.png"
for size in 16 32 128 256 512; do
    sips -z $size $size "$tmp/icon.png" --out "$ic/icon_${size}x${size}.png" >/dev/null
    sips -z $((size*2)) $((size*2)) "$tmp/icon.png" --out "$ic/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$ic" -o "$app/Contents/Resources/AppIcon.icns"
cp Assets/Sample.jpg "$app/Contents/Resources/"
cp Info.plist "$app/Contents/"
plutil -lint "$app/Contents/Info.plist"
swiftc -swift-version 5 -target arm64-apple-macos15.0 -O -whole-module-optimization Sources/*.swift -o "$app/Contents/MacOS/cqdslight"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
ditto "$app" "$output/cqdslight.app"
codesign --verify --strict "$output/cqdslight.app"
