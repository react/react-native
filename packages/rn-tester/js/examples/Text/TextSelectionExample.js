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
import {Pressable, StyleSheet, Text, TextInput, View} from 'react-native';

// Selectable text in the cases that touch handling and selection geometry must
// get right. The end-to-end test `text-selection.yml` uses the test IDs.
export default component TextSelectionExample() {
  const [linkPresses, setLinkPresses] = useState(0);
  const [pressablePresses, setPressablePresses] = useState(0);
  const [inlinePresses, setInlinePresses] = useState(0);
  const [changed, setChanged] = useState(false);

  return (
    <View style={styles.container} testID="text-selection-example">
      <RNTesterText selectable testID="text-selection-basic">
        Press and hold a word to select it. Drag the handles to change the
        selection.
      </RNTesterText>
      <TextInput
        placeholder="Paste here"
        style={styles.input}
        testID="text-selection-paste-target"
      />

      <RNTesterText selectable testID="text-selection-nested">
        Nested text is one paragraph:{' '}
        <RNTesterText style={styles.bold}>bold</RNTesterText>,{' '}
        <RNTesterText style={styles.italic}>italic</RNTesterText> and{' '}
        <RNTesterText style={styles.large}>large</RNTesterText>.
      </RNTesterText>

      <RNTesterText selectable testID="text-selection-link">
        A long press on{' '}
        <RNTesterText
          onPress={() => setLinkPresses(count => count + 1)}
          style={styles.link}>
          this link
        </RNTesterText>{' '}
        selects text and does not press the link.
      </RNTesterText>
      <RNTesterText testID="text-selection-link-presses">
        Link presses: {linkPresses}
      </RNTesterText>

      <Pressable
        onPress={() => setPressablePresses(count => count + 1)}
        testID="text-selection-pressable">
        <RNTesterText selectable>Selectable text in a Pressable.</RNTesterText>
      </Pressable>
      <RNTesterText testID="text-selection-pressable-presses">
        Pressable presses: {pressablePresses}
      </RNTesterText>

      <RNTesterText selectable testID="text-selection-inline-view">
        <Pressable
          onPress={() => setInlinePresses(count => count + 1)}
          style={styles.inlineButton}
          testID="text-selection-inline-button">
          <Text style={styles.inlineButtonText}>button</Text>
        </Pressable>{' '}
        is an inline view in selectable text.
      </RNTesterText>
      <RNTesterText testID="text-selection-inline-presses">
        Inline button presses: {inlinePresses}
      </RNTesterText>

      <View pointerEvents="none">
        <RNTesterText selectable testID="text-selection-pointer-events-none">
          This text has pointerEvents none and cannot be selected.
        </RNTesterText>
      </View>

      <View pointerEvents="box-none">
        <RNTesterText
          selectable
          testID="text-selection-pointer-events-box-none">
          This text is in a box-none view and can be selected.
        </RNTesterText>
      </View>

      <RNTesterText
        selectable
        numberOfLines={1}
        testID="text-selection-truncated">
        This long text is cut after one line. The selection ends at the visible
        text.
      </RNTesterText>

      <RNTesterText selectable testID="text-selection-rtl">
        שלום עולם hello مرحبا
      </RNTesterText>

      <RNTesterText
        selectable
        style={styles.centered}
        testID="text-selection-centered">
        Centered text with padding.
      </RNTesterText>

      <RNTesterText selectable testID="text-selection-changing">
        {changed ? 'The text changed.' : 'This text changes.'}
      </RNTesterText>
      <Pressable
        onPress={() => setChanged(value => !value)}
        style={styles.button}
        testID="text-selection-change-button">
        <Text>Change text</Text>
      </Pressable>
    </View>
  );
}

const styles = StyleSheet.create({
  bold: {
    fontWeight: 'bold',
  },
  button: {
    alignSelf: 'flex-start',
    borderColor: 'gray',
    borderRadius: 4,
    borderWidth: 1,
    padding: 6,
  },
  centered: {
    padding: 10,
    textAlign: 'center',
  },
  container: {
    gap: 12,
  },
  inlineButton: {
    backgroundColor: 'lightblue',
    borderRadius: 4,
    paddingHorizontal: 4,
  },
  inlineButtonText: {
    fontSize: 12,
  },
  input: {
    borderColor: 'gray',
    borderWidth: 1,
    padding: 6,
  },
  italic: {
    color: 'purple',
    fontStyle: 'italic',
  },
  large: {
    fontSize: 22,
  },
  link: {
    color: 'blue',
    textDecorationLine: 'underline',
  },
});
