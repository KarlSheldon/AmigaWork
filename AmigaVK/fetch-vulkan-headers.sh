#!/bin/sh
# Only needed for a source checkout that omits third_party/Vulkan-Headers.
set -eu
cd "$(dirname "$0")"
VERSION=1.3.275
ARCHIVE_SHA256=7161da645dbd33fd4ea61eec08e0d77389a640010acbf4afc00234f84df9b314
TMP=${TMPDIR:-/tmp}/amigavk-headers-$$
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
mkdir -p "$TMP"
curl -fL "https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v$VERSION.tar.gz" -o "$TMP/headers.tar.gz"
echo "$ARCHIVE_SHA256  $TMP/headers.tar.gz" | sha256sum -c -
tar -xzf "$TMP/headers.tar.gz" -C "$TMP"
mkdir -p third_party/Vulkan-Headers/include
cp -a "$TMP/Vulkan-Headers-$VERSION/include/." third_party/Vulkan-Headers/include/
cp -a "$TMP/Vulkan-Headers-$VERSION/LICENSE.md" third_party/Vulkan-Headers/
cp -a "$TMP/Vulkan-Headers-$VERSION/LICENSES" third_party/Vulkan-Headers/
