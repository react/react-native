/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

// Writes Package.swift for packages/react-native-test-library, as if the
// library shipped its own manifest.
//
// Usage: node spm-scaffold-test-library.js <app-ios-dir>
//
// `npx react-native spm scaffold` would also regenerate the app's autolinked
// Package.swift, so the next build would already know the library. This calls
// the scaffolder with a throwaway autolinking.json instead, and leaves the app
// untouched.

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const LIBRARY_ROOT = path.resolve(
  __dirname,
  '../../packages/react-native-test-library/apple',
);

function main(appIosDir) {
  const appRoot = path.resolve(appIosDir);
  // The react-native the app installed, which in CI is the packaged one.
  const reactNativeRoot = path.dirname(
    require.resolve('react-native/package.json', {paths: [appRoot]}),
  );
  const {scaffoldAll} = require(
    path.join(reactNativeRoot, 'scripts/spm/scaffold-package-swift'),
  );

  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-test-library-'));
  let results;
  try {
    const autolinkingJsonPath = path.join(tmpDir, 'autolinking.json');
    fs.writeFileSync(
      autolinkingJsonPath,
      JSON.stringify({
        dependencies: {
          'react-native-test-library-apple': {
            root: LIBRARY_ROOT,
            platforms: {
              ios: {
                podspecPath: path.join(
                  LIBRARY_ROOT,
                  'TestLibraryApple.podspec',
                ),
              },
            },
          },
        },
      }),
    );
    results = scaffoldAll({
      appRoot,
      projectRoot: path.dirname(appRoot),
      reactNativeRoot,
      autolinkingJsonPath,
      force: true,
    });
  } finally {
    fs.rmSync(tmpDir, {recursive: true, force: true});
  }

  for (const result of results) {
    const reason = result.reason != null ? ` (${result.reason})` : '';
    console.log(`${result.depName}: ${result.status}${reason}`);
  }
  return results.length > 0 && results.every(r => r.status === 'written');
}

if (process.argv.length !== 3) {
  console.error('Usage: node spm-scaffold-test-library.js <app-ios-dir>');
  process.exit(2);
}
if (!main(process.argv[2])) {
  console.error('Not every test library manifest was written.');
  process.exit(1);
}
