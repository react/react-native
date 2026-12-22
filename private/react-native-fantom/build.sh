#!/bin/bash
# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

set -e

cd ../..
build_dir=private/react-native-fantom/build
tester_dir=$build_dir/tester
stamp="$tester_dir/.hermes-source-tag"

# An explicit local Hermes checkout remains supported, but its binary cannot be
# reused as a build of a published version.
if [[ -n "${REACT_NATIVE_OVERRIDE_HERMES_DIR+x}" ]]; then
  rm -f "$stamp"
  exec ./gradlew :private:react-native-fantom:buildFantomTester
fi

tag=$(node <<'NODE'
const {validateHermesVersion} = require('./packages/react-native/scripts/ios-prebuild/hermes-version');
const {dependencies} = require('./packages/react-native/package.json');
const version = process.env.REACT_NATIVE_CI_HERMES_VERSION || dependencies['hermes-compiler'];
if (!version || version === '0.0.0') {
  console.error('Fantom needs an exact Hermes version. Run yarn install from the repository root first.');
  process.exit(1);
}
process.stdout.write(`hermes-v${validateHermesVersion(version)}`);
NODE
)

if [[ "${1:-}" == --if-needed && -x "$tester_dir/fantom_tester" &&
  -x "$build_dir/tester-opt/fantom_tester" && -x "$build_dir/hermesc/hermesc" &&
  -f "$stamp" && "$(< "$stamp")" == "$tag" ]]; then
  exit 0
fi

if GIT_TERMINAL_PROMPT=0 GIT_HTTP_LOW_SPEED_LIMIT=1 GIT_HTTP_LOW_SPEED_TIME=30 \
  git -C "${RUNNER_TEMP:-${TMPDIR:-/tmp}}" ls-remote --exit-code --refs https://github.com/meta/hermes.git "refs/tags/$tag" > /dev/null; then
  echo "Building Fantom with Hermes source tag $tag"
else
  status=$?
  if [[ "$status" == 2 ]]; then
    echo "Hermes ${tag#hermes-v} has no matching GitHub tag ($tag); Fantom cannot build it from source." >&2
  else
    echo "Could not verify Hermes source tag $tag on GitHub (exit $status)." >&2
  fi
  exit "$status"
fi

rm -f "$stamp"
./gradlew "-Preact.internal.fantomHermesTag=$tag" :private:react-native-fantom:buildFantomTester
printf '%s\n' "$tag" > "$stamp"
