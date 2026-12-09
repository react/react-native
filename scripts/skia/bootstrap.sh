#!/usr/bin/env bash
# Install the matching Skia headers and native archives used by this fork.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
dest="$root/packages/react-native/ReactCommon/skia-vendor"
mkdir -p "$dest"
tmp=$(mktemp -d "$dest/.install.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
install_package() {
  local name=$1 version=$2 digest=$3 output=$4 member=$5
  if [[ -f "$dest/$output/.revision-$digest" ]]; then return; fi
  local archive
  archive=$(cd "$tmp" && npm pack "$name@$version" --silent)
  (cd "$tmp" && echo "$digest  $archive" | shasum -a 256 -c -)
  tar -xzf "$tmp/$archive" -C "$tmp" "$member"
  touch "$tmp/$member/.revision-$digest"
  # rename publishes a complete directory. A concurrent installer may win the race.
  python3 - "$tmp/$member" "$dest/$output" "$digest" <<'PYTHON'
import os
import sys
from pathlib import Path

source, target, checksum = sys.argv[1:]
try:
    os.rename(source, target)
except OSError:
    if not (Path(target) / (".revision-" + checksum)).is_file():
        raise
PYTHON
}
install_package @shopify/react-native-skia 2.14.0 0110d6ed2c31b0f6bcf17553b6076da432988563ba19b0f0c8ce32238187df1f headers package/cpp/skia
install_package react-native-skia-android 154.0.0 8d03d63c60fb24fb82bac1b3b3637fc8ad4a06b048f379f7f0bba09c3115609f android package/libs
install_package react-native-skia-apple-ios 154.0.0 5947481a30c3bfee6783ce7bf0604a91e75554f4a733b5df4d76cfee852806d5 ios package/libs
