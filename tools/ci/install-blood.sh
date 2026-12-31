#!/bin/sh
# Installs a pinned Blood release into $HOME/.local/blood after checking the
# archive against the release's SHA256SUMS.txt, then puts it on PATH for later
# GitHub Actions steps. The version comes from BLOOD_VERSION.
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 PLATFORM (macos-arm64 | linux-x86_64 | linux-arm64)" >&2
    exit 2
fi

platform="$1"
version="${BLOOD_VERSION:?set BLOOD_VERSION, for example 0.0.28}"
archive="blood-$version-$platform.tar.gz"
base="https://github.com/anomalyco/blood/releases/download/v$version"
dest="$HOME/.local/blood"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

curl -fsSL "$base/$archive" -o "$tmp/$archive"
curl -fsSL "$base/SHA256SUMS.txt" -o "$tmp/SHA256SUMS.txt"
(
    cd "$tmp"
    grep "  $archive\$" SHA256SUMS.txt > archive.sha256
    if command -v sha256sum >/dev/null; then sha256sum -c archive.sha256
    else shasum -a 256 -c archive.sha256; fi
)

mkdir -p "$dest"
tar -xzf "$tmp/$archive" -C "$dest"
if [ ! -x "$dest/blood" ] || [ ! -s "$dest/std-store/sysroot.k2" ]; then
    echo "expected blood and std-store at the archive root" >&2
    exit 1
fi

if [ -n "${GITHUB_PATH:-}" ]; then
    echo "$dest" >> "$GITHUB_PATH"
fi
"$dest/blood" --version
