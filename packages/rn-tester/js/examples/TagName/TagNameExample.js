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
import type {HostInstance, ViewProps} from 'react-native';

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useLayoutEffect, useRef, useState} from 'react';
import {StyleSheet} from 'react-native';
import * as NativeComponentRegistry from 'react-native/Libraries/NativeComponent/NativeComponentRegistry';

// Two host components backed by the native View: one without a tag name and
// one registered with the tag name `article`
const UnnamedBox = NativeComponentRegistry.get<ViewProps>(
  'RNTesterUnnamedBox',
  () => ({uiViewClassName: 'RCTView'}),
);
const Article = NativeComponentRegistry.get<ViewProps>(
  'RNTesterArticle',
  () => ({uiViewClassName: 'RCTView'}),
  {tagName: 'article'},
);

function TagNameRow({
  Component,
  label,
}: {
  Component: typeof UnnamedBox,
  label: string,
}): React.Node {
  const ref = useRef<?HostInstance>(null);
  const [tagName, setTagName] = useState<?string>(null);
  useLayoutEffect(() => {
    setTagName(ref.current?.tagName);
  }, []);
  return (
    <Component ref={ref} style={styles.box}>
      <RNTesterText>{`${label} reports tagName ${tagName ?? '…'}`}</RNTesterText>
    </Component>
  );
}

function TagNames(): React.Node {
  return (
    <>
      <TagNameRow Component={UnnamedBox} label="Without a tag name," />
      <TagNameRow Component={Article} label='With tagName "article",' />
    </>
  );
}

const styles = StyleSheet.create({
  box: {
    borderColor: '#527FE4',
    borderWidth: 1,
    marginBottom: 8,
    padding: 8,
  },
});

export default {
  title: 'Tag names',
  category: 'Basic',
  description:
    'Host components report the tag name they are registered with to DOM APIs.',
  displayName: 'TagNameExample',
  examples: [
    {
      title: 'Registered tag names',
      name: 'registered-tag-names',
      render: TagNames,
    },
  ],
} as RNTesterModule;
