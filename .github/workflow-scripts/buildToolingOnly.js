/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

function isGradleFile(path) {
  return (
    /\.gradle(?:\.kts)?$/.test(path) ||
    /(^|\/)(?:gradle|gradle-wrapper)\.properties$/.test(path) ||
    /(^|\/)gradle\/libs\.versions\.toml$/.test(path) ||
    /(^|\/)gradlew(?:\.bat)?$/.test(path)
  );
}

function isCocoaPodsFile(path) {
  return (
    /(^|\/)(?:Podfile(?:\.lock)?|[^/]+\.podspec(?:\.json)?)$/.test(path) ||
    /(^|\/)scripts\/cocoapods\/.*\.(?:rb|sh)$/.test(path) ||
    /^packages\/react-native\/scripts\/react_native_pods(?:\.rb|_utils\/.*\.(?:rb|sh))$/.test(
      path,
    )
  );
}

// Both sides of a rename must qualify. An empty or API-capped file list is not
// evidence that the whole PR only changes build tooling.
function buildToolingOnly(files, labels = []) {
  if (
    labels.some(label => label.name === 'high-risk') ||
    files.length === 0 ||
    files.length >= 3_000
  ) {
    return null;
  }
  const paths = files.flatMap(file =>
    [file.filename, file.previous_filename].filter(Boolean),
  );
  if (paths.length < files.length) {
    return null;
  }
  if (paths.every(isGradleFile)) {
    return 'gradle';
  }
  if (paths.every(isCocoaPodsFile)) {
    return 'cocoapods';
  }
  return null;
}

module.exports = buildToolingOnly;
