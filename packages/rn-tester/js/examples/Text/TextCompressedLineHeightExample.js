/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import * as React from 'react';
import {StyleSheet, Text, View} from 'react-native';

/*
 * Line heights shorter than the font's, so glyphs reach past their lines. With
 * overflow visible, those glyphs are drawn outside the text's frame.
 */
export default function TextCompressedLineHeightExample(): React.Node {
  return (
    <View testID="text-compressed-line-height" style={styles.container}>
      <Text style={styles.label}>Several lines</Text>
      <Text style={styles.compressed}>
        Ángström gave quiet jazz Équipe glyphs room to spill past each line, so
        Ñ and ÿ reach into their neighbours.
      </Text>

      <Text style={styles.label}>numberOfLines</Text>
      <Text numberOfLines={2} style={styles.compressed}>
        Two lines at most, then an ellipsis that lands{' '}
        <Text style={styles.highlight}>
          inside a coloured span Ágÿ that keeps going well past the end of the
          second line
        </Text>
      </Text>

      <Text style={styles.label}>adjustsFontSizeToFit</Text>
      <Text
        adjustsFontSizeToFit={true}
        numberOfLines={2}
        style={[styles.compressed, styles.fixedHeight]}>
        Ángström shrinks this text until it fits two short lines, Équipe gjpqy
      </Text>

      <Text style={styles.label}>Inline view</Text>
      <Text style={styles.compressed}>
        Before <View style={styles.inlineView} /> after, Ágÿ and some more text
        to wrap.
      </Text>

      <Text style={styles.label}>Shorter than its text</Text>
      <Text style={[styles.compressed, styles.fixedHeight]}>
        Ángström here is cut off by a height of one and a half lines, Équipe
        gjpqy.
      </Text>
    </View>
  );
}

const styles = StyleSheet.create({
  compressed: {
    backgroundColor: '#dde8ff',
    fontSize: 24,
    lineHeight: 18,
    marginBottom: 16,
    overflow: 'visible',
  },
  container: {
    padding: 8,
  },
  fixedHeight: {
    height: 27,
  },
  highlight: {
    color: '#c0392b',
  },
  inlineView: {
    backgroundColor: '#e67e22',
    height: 28,
    width: 28,
  },
  label: {
    color: '#666',
    fontSize: 12,
    marginBottom: 2,
  },
});
