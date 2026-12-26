#!/bin/zsh
set -eu
cd "$(dirname "$0")"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
swift Tests/Fixtures.swift "$tmp"
swiftc -O Sources/Engine.swift Tests/Checks.swift -o "$tmp/checks"
"$tmp/checks" "$tmp/results" "$tmp/"{PQ.heic,gain.jpg,rotated.jpg,p3.tif,alpha.png}
swiftc -O -D TESTING Sources/{Engine,Studio,ExportLocation}.swift Tests/Batch.swift -o "$tmp/batch"
"$tmp/batch"
if [[ -n "${1:-}" ]]; then
    cp "$tmp/results/AC.jpg" "$1"
fi
