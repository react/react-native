/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

// Regression test for the fresh-consumer-app failure: `plist` used to resolve
// only inside this monorepo via hoisting, so a generated app running
// `spm add` got "Cannot find module 'plist'". react-native does not depend on
// `plist`; flavored-frameworks.js parses Info.plist through plutil and must
// keep working without the module.
jest.mock('plist', () => {
  throw new Error(
    "Cannot find module 'plist' — flavored-frameworks.js must not depend on it",
  );
});
jest.mock('node:child_process', () =>
  require('../../ios-prebuild/__tests__/plutil-stand-in'),
);

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const realPlist = jest.requireActual<$FlowFixMe>('plist');

function makeXcframework(root /*: string */) /*: string */ {
  const xcframework = path.join(root, 'React.xcframework');
  const sliceId = 'ios-arm64';
  fs.mkdirSync(path.join(xcframework, sliceId, 'React.framework'), {
    recursive: true,
  });
  fs.writeFileSync(
    path.join(xcframework, sliceId, 'React.framework', 'React'),
    'not-a-real-mach-o',
  );
  fs.writeFileSync(
    path.join(xcframework, 'Info.plist'),
    realPlist.build({
      AvailableLibraries: [
        {
          LibraryIdentifier: sliceId,
          LibraryPath: 'React.framework',
          SupportedPlatform: 'ios',
          SupportedArchitectures: ['arm64'],
        },
      ],
      CFBundlePackageType: 'XFWK',
      XCFrameworkFormatVersion: '1.0',
    }),
  );
  return xcframework;
}

describe('flavored-frameworks without the plist module', () => {
  let tmp;

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'ff-plist-dep-'));
  });

  afterEach(() => {
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('loads without requiring plist', () => {
    expect(() => require('../flavored-frameworks')).not.toThrow();
  });

  it('parses an xcframework Info.plist via plutil', () => {
    const {parseXcframework} = require('../flavored-frameworks');
    const parsed = parseXcframework(makeXcframework(tmp));
    expect(parsed.slices).toHaveLength(1);
    expect(parsed.slices[0].libraryIdentifier).toBe('ios-arm64');
    expect(parsed.slices[0].platform).toBe('ios');
  });
});
