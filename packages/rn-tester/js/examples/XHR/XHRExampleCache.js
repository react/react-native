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

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useState} from 'react';
import {Button, View} from 'react-native';

const CACHEABLE_URL =
  'https://microsoftedge.github.io/Demos/json-dummy-data/64KB-min.json';

function XHRExampleCache(): React.Node {
  const [results, setResults] = useState<Array<string>>([]);

  const request = () => {
    const start = performance.now();
    void fetch(CACHEABLE_URL)
      .then(response => response.text())
      .then(
        body =>
          `${body.length} characters in ${Math.round(performance.now() - start)} ms`,
        error => String(error),
      )
      .then(result => setResults(previous => [...previous, result]));
  };

  return (
    <View>
      <RNTesterText>
        The HTTP cache serves a repeat request for this resource, with no
        network load.
      </RNTesterText>
      <Button title="Fetch cacheable resource" onPress={request} />
      {results.map((result, index) => (
        <RNTesterText key={index}>{result}</RNTesterText>
      ))}
    </View>
  );
}

module.exports = XHRExampleCache;
