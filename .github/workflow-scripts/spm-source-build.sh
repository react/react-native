#!/bin/bash
# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

# Builds an app that `spm add --core source` set up, three times:
#   1. in Debug, with a patched React Native compiled into the app and no
#      React.framework;
#   2. in Debug, after an edit to a React Native header only, which has to reach
#      the source file that includes it without `spm update` or a clean build;
#   3. in Release, with React Native as it was.
#
# Usage:
#   spm-source-build.sh <app-ios-dir> <name.xcodeproj> <scheme> <derived-data-path>

set -euo pipefail

if [ $# -ne 4 ]; then
  echo "Usage: $0 <app-ios-dir> <name.xcodeproj> <scheme> <derived-data-path>"
  exit 2
fi

cd "$1"
XCODE_PROJECT=$2
XCODE_SCHEME=$3
DERIVED_DATA=$4
LOG_DIR=$(mktemp -d)
PROBE=spm-source-build-probe
# A header and a source file in another folder and target that includes it as
# <React/RCTColorSpaceUtils.h>.
REACT_NATIVE=$(node --print "path.dirname(require.resolve('react-native/package.json'))")
SOURCE="$REACT_NATIVE/Libraries/AppDelegate/RCTReactNativeFactory.mm"
HEADER="$REACT_NATIVE/React/Fabric/Utils/RCTColorSpaceUtils.h"
cp "$SOURCE" "$HEADER" "$LOG_DIR"

restore() {
  cp "$LOG_DIR/$(basename "$SOURCE")" "$SOURCE"
  cp "$LOG_DIR/$(basename "$HEADER")" "$HEADER"
}

# Sets the value the source file takes from the header.
edit_header() {
  cp "$LOG_DIR/$(basename "$HEADER")" "$HEADER"
  printf '\n#define RN_SPM_PROBE "%s-%s"\n' "$PROBE" "$1" >>"$HEADER"
}

cleanup() {
  restore
  rm -rf "$LOG_DIR"
}
trap cleanup EXIT

fail() {
  echo "::error::$1"
  exit 1
}

# Builds the app and checks that it contains React Native and the expected value
# from the header: build <configuration> <expected value, or none>
build() {
  local configuration=$1 expected=$2 log="$LOG_DIR/build.log" app binary found
  echo "Building $XCODE_SCHEME ($configuration)"
  if ! xcodebuild \
    -project "$XCODE_PROJECT" \
    -scheme "$XCODE_SCHEME" \
    -configuration "$configuration" \
    -sdk iphonesimulator \
    -destination 'generic/platform=iOS Simulator' \
    -derivedDataPath "$DERIVED_DATA" \
    ARCHS=arm64 \
    build >"$log" 2>&1; then
    tail -n 30 "$log"
    grep 'error:' "$log" | head -n 20 || true
    fail "The $configuration build failed."
  fi

  app=$(find "$DERIVED_DATA/Build/Products/$configuration-iphonesimulator" \
    -maxdepth 1 -name '*.app' | head -n 1)
  if [ -e "$app/Frameworks/React.framework" ]; then
    fail "$app embeds the prebuilt React.framework."
  fi
  # In Debug, Xcode puts the app's code in <App>.debug.dylib.
  binary="$app/$(basename "$app" .app)"
  if [ -f "$binary.debug.dylib" ]; then
    binary="$binary.debug.dylib"
  fi
  if ! nm "$binary" 2>/dev/null | grep "S _OBJC_CLASS_\$_RCTBridge$" >/dev/null; then
    fail "$binary does not contain React Native."
  fi
  found=$(strings -a "$binary" | grep -o "$PROBE-[a-z]*" | sort -u | xargs || true)
  if [ "${found:-none}" != "$expected" ]; then
    fail "Expected '$expected' from the React Native header in $binary, found '${found:-none}'."
  fi
}

printf '\nextern "C" __attribute__((used)) const char *RNSpmProbe(void) { return RN_SPM_PROBE; }\n' >>"$SOURCE"
edit_header before
build Debug "$PROBE-before"

echo "Editing $HEADER"
edit_header after
build Debug "$PROBE-after"

restore
build Release none

echo "React Native was built from source, and an edit to a header reached the next build."
