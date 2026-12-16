#!/bin/bash
# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

set -euo pipefail

# Use for network setup and downloads, before compilation begins.
for attempt in 1 2 3; do
  if "$@"; then
    exit 0
  else
    result=$?
  fi
  if [[ "$attempt" == 3 ]]; then
    exit "$result"
  fi
  delay=$((attempt * 10))
  echo "::warning::Network command failed; retrying in $delay seconds (attempt $((attempt + 1))/3)"
  sleep "$delay"
done
