#!/bin/bash
# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

set -euo pipefail

# Keep the underlying Kotlin exception in CI logs if the analyzer crashes again.
export LINT_PRINT_STACKTRACE=true
BUILD_LOG=$(mktemp)
trap 'rm -f "$BUILD_LOG"' EXIT

set +e
./gradlew "$@" 2>&1 | tee "$BUILD_LOG"
PIPE_STATUSES=("${PIPESTATUS[@]}")
BUILD_STATUS=${PIPE_STATUSES[0]}
set -e

if [[ "$BUILD_STATUS" -eq 0 ]]; then
  exit "${PIPE_STATUSES[1]}"
fi

# This Kotlin FIR crash has occurred on unchanged sources that passed in another
# build. Retry only this internal analyzer failure, keeping normal lint errors
# and compiler failures fatal. This script must only run build tasks: publication
# belongs in the caller, after the build succeeds.
if ! grep -Fq "Execution failed for task ':packages:react-native:ReactAndroid:lintVitalAnalyzeRelease'" "$BUILD_LOG" ||
  ! grep -Fq 'Unexpected failure during lint analysis' "$BUILD_LOG" ||
  ! grep -Fq 'LLFirPartialBodyResolveTarget' "$BUILD_LOG"; then
  exit "$BUILD_STATUS"
fi

echo '::warning::Kotlin FIR crashed during release lint analysis. Retrying the build once with a fresh Gradle process and one worker.'
./gradlew --no-daemon --no-parallel --max-workers=1 --no-build-cache "$@"
