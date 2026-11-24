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

const schema = require('../__test_fixtures__/binary-props-schema.js');
const delegateGenerator = require('../GeneratePropsJavaDelegate.js');
const interfaceGenerator = require('../GeneratePropsJavaInterface.js');
const fs = require('node:fs');
const path = require('node:path');

// BinaryPropsSettersTest.kt runs the generated Java of the binary props
// fixture specs, committed with the tests. `node
// scripts/generate-binary-props-test.js <dir> <ReactAndroid/src/test/java>`
// writes it again.
describe('binary props fixture Java', () => {
  it('matches the generated delegates and interfaces', () => {
    const testSources = path.join(
      __dirname,
      '../../../../../react-native/ReactAndroid/src/test/java',
    );
    for (const generator of [delegateGenerator, interfaceGenerator]) {
      for (const [name, contents] of generator.generate(
        'binaryprops',
        schema,
      )) {
        expect(
          fs.readFileSync(
            path.join(testSources, name.replace(/^java\//, '')),
            'utf8',
          ),
        ).toBe(contents);
      }
    }
  });
});
