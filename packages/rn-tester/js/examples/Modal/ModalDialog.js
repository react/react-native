/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RNTesterModuleExample} from '../../types/RNTesterTypes';

import RNTesterButton from '../../components/RNTesterButton';
import RNTesterText from '../../components/RNTesterText';
import RNTOption from '../../components/RNTOption';
import * as React from 'react';
import {useState} from 'react';
import {Modal, StyleSheet, Text, View} from 'react-native';

const animationTypes = ['none', 'fade', 'slide'] as const;

component ModalDialog() {
  const [visible, setVisible] = useState(false);
  const [contentSized, setContentSized] = useState(true);
  const [allowOutsidePressDismissal, setAllowOutsidePressDismissal] =
    useState(true);
  const [transparent, setTransparent] = useState(false);
  const [animationType, setAnimationType] = useState<'none' | 'fade' | 'slide'>(
    'fade',
  );
  const [requestCloseCount, setRequestCloseCount] = useState(0);
  const [backgroundPressCount, setBackgroundPressCount] = useState(0);
  const [orientation, setOrientation] = useState<string>('unknown');

  const dialogCard = (
    <View style={styles.dialog}>
      <Text style={styles.dialogTitle}>Dialog</Text>
      <Text style={styles.dialogBody}>
        contentSized {String(contentSized)}, allowOutsidePressDismissal{' '}
        {String(allowOutsidePressDismissal)}, transparent {String(transparent)}
      </Text>
      <RNTesterButton onPress={() => setContentSized(value => !value)}>
        Toggle contentSized
      </RNTesterButton>
      <RNTesterButton
        testID="modal_dialog_close"
        onPress={() => setVisible(false)}>
        Close
      </RNTesterButton>
    </View>
  );

  return (
    <View>
      <View style={styles.block}>
        <RNTesterText style={styles.title}>Props</RNTesterText>
        <View style={styles.row}>
          <RNTOption
            label="contentSized"
            multiSelect={true}
            onPress={() => setContentSized(value => !value)}
            selected={contentSized}
            style={styles.option}
          />
          <RNTOption
            label="allowOutsidePressDismissal"
            multiSelect={true}
            onPress={() => setAllowOutsidePressDismissal(value => !value)}
            selected={allowOutsidePressDismissal}
            style={styles.option}
          />
          <RNTOption
            label="transparent"
            multiSelect={true}
            onPress={() => setTransparent(value => !value)}
            selected={transparent}
            style={styles.option}
          />
        </View>
      </View>
      <View style={styles.block}>
        <RNTesterText style={styles.title}>animationType</RNTesterText>
        <View style={styles.row}>
          {animationTypes.map(type => (
            <RNTOption
              key={type}
              label={type}
              onPress={() => setAnimationType(type)}
              selected={type === animationType}
              style={styles.option}
            />
          ))}
        </View>
      </View>
      <RNTesterButton
        testID="modal_dialog_show"
        onPress={() => setVisible(true)}>
        Show Dialog
      </RNTesterButton>
      <RNTesterButton
        testID="modal_dialog_background_target"
        onPress={() => setBackgroundPressCount(count => count + 1)}>
        Background button (presses: {backgroundPressCount})
      </RNTesterButton>
      <RNTesterText style={styles.status} testID="modal_dialog_status">
        onRequestClose calls: {requestCloseCount}, orientation: {orientation}
      </RNTesterText>
      <Modal
        animationType={animationType}
        allowOutsidePressDismissal={allowOutsidePressDismissal}
        contentSized={contentSized}
        onOrientationChange={event =>
          setOrientation(event.nativeEvent.orientation)
        }
        onRequestClose={() => {
          setRequestCloseCount(count => count + 1);
          setVisible(false);
        }}
        transparent={transparent}
        visible={visible}>
        {contentSized ? (
          dialogCard
        ) : (
          <View style={styles.fullScreenDialog}>{dialogCard}</View>
        )}
      </Modal>
    </View>
  );
}

const styles = StyleSheet.create({
  block: {
    borderBottomWidth: 1,
    borderColor: 'rgba(0,0,0, 0.1)',
    padding: 6,
  },
  dialog: {
    backgroundColor: 'white',
    borderRadius: 16,
    padding: 16,
    width: 280,
  },
  dialogBody: {
    color: 'black',
    marginVertical: 8,
  },
  dialogTitle: {
    color: 'black',
    fontSize: 18,
    fontWeight: 'bold',
  },
  fullScreenDialog: {
    alignItems: 'center',
    borderColor: 'red',
    borderStyle: 'dashed',
    borderWidth: 3,
    flex: 1,
    justifyContent: 'center',
  },
  option: {
    marginRight: 8,
    marginTop: 6,
  },
  row: {
    flexDirection: 'row',
    flexWrap: 'wrap',
  },
  status: {
    margin: 6,
  },
  title: {
    fontWeight: 'bold',
    margin: 3,
  },
});

export default {
  description:
    'Content sizing, dimming, and outside-press dismissal for dialog-style modals',
  name: 'dialog',
  render: (): React.Node => <ModalDialog />,
  title: 'Modal Dialog',
} as RNTesterModuleExample;
