/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const schema = require('../src/generators/components/__test_fixtures__/binary-props-schema');
const fs = require('node:fs');
const path = require('node:path');

// Writes the C++ props of the binary props fixture specs into the directory
// of the first argument and, with a second one, their Java delegates and
// interfaces into it.
const [cppOutput, javaOutput] = process.argv.slice(2);
const generate = (generator /*: string */) =>
  require(`../lib/generators/components/${generator}`).generate(
    'binaryprops',
    schema,
    '',
    false,
    'react/renderer/components/binaryprops/',
  );
const write = (file /*: string */, contents /*: string */) => {
  fs.mkdirSync(path.dirname(file), {recursive: true});
  fs.writeFileSync(file, contents);
};
for (const generator of [
  'GeneratePropsH',
  'GeneratePropsCpp',
  'GenerateTests',
]) {
  for (const [name, contents] of generate(generator)) {
    write(
      path.join(cppOutput, 'react/renderer/components/binaryprops', name),
      contents,
    );
  }
}
if (javaOutput != null) {
  for (const generator of [
    'GeneratePropsJavaDelegate',
    'GeneratePropsJavaInterface',
  ]) {
    for (const [name, contents] of generate(generator)) {
      write(path.join(javaOutput, name.replace(/^java\//, '')), contents);
    }
  }
}
