/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RNTesterModule} from '../../types/RNTesterTypes';
import type {HostInstance} from 'react-native';

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useLayoutEffect, useRef, useState} from 'react';
import {NativeElement as Element, StyleSheet} from 'react-native';

function TaggedElement({nodeName}: {nodeName: string}): React.Node {
  const ref = useRef<?HostInstance>(null);
  const [tagName, setTagName] = useState<?string>(null);
  useLayoutEffect(() => {
    setTagName(ref.current?.tagName);
  }, []);
  return (
    <Element ref={ref} nodeName={nodeName} style={styles.element}>
      <RNTesterText testID={`element-${nodeName}`}>
        {`<${nodeName}> reports tagName ${tagName ?? '…'}`}
      </RNTesterText>
    </Element>
  );
}

function ElementTagNames(): React.Node {
  return (
    <>
      <TaggedElement nodeName="article" />
      <TaggedElement nodeName="section" />
      <TaggedElement nodeName="nav" />
      <TaggedElement nodeName="div" />
    </>
  );
}

const styles = StyleSheet.create({
  element: {
    borderColor: '#527FE4',
    borderWidth: 1,
    marginBottom: 8,
    padding: 8,
  },
});

export default {
  title: 'Element',
  category: 'Basic',
  description:
    'A View that reports the tag name it was authored with to DOM APIs.',
  displayName: 'ElementExample',
  examples: [
    {
      title: 'Tag names',
      name: 'tag-names',
      render: ElementTagNames,
    },
  ],
} as RNTesterModule;
