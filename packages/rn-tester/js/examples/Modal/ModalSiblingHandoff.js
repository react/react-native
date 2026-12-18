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

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useEffect, useRef, useState} from 'react';
import {Modal, Pressable, StyleSheet, Text, View} from 'react-native';

function ModalSiblingHandoff(): React.Node {
  const [modalAOpen, setModalAOpen] = useState(false);
  const [modalBOpen, setModalBOpen] = useState(false);
  const [animationType, setAnimationType] = useState<'none' | 'slide'>('none');
  const [underlyingTaps, setUnderlyingTaps] = useState(0);
  const [modalATaps, setModalATaps] = useState(0);
  const [modalBTaps, setModalBTaps] = useState(0);
  const [modalBShows, setModalBShows] = useState(0);
  const [modalADismisses, setModalADismisses] = useState(0);
  const overlapTimerRef = useRef<?ReturnType<typeof setTimeout>>(null);

  useEffect(() => {
    return () => {
      if (overlapTimerRef.current != null) {
        clearTimeout(overlapTimerRef.current);
      }
    };
  }, []);

  const triggerSameTickAtoB = () => {
    setModalAOpen(false);
    setModalBOpen(true);
  };

  const triggerSameTickBtoA = () => {
    setModalBOpen(false);
    setModalAOpen(true);
  };

  const triggerOverlappingAtoB = () => {
    if (overlapTimerRef.current != null) {
      clearTimeout(overlapTimerRef.current);
    }
    setModalBOpen(true);
    overlapTimerRef.current = setTimeout(() => {
      overlapTimerRef.current = null;
      setModalAOpen(false);
    }, 200);
  };

  return (
    <View style={styles.container}>
      <RNTesterText testID="underlying-taps">
        Underlying taps: {underlyingTaps}
      </RNTesterText>
      <RNTesterText testID="modal-b-shows">
        Modal B onShow: {modalBShows} | Modal A onDismiss: {modalADismisses}
      </RNTesterText>
      <Pressable
        accessibilityLabel="Tap Underlying"
        style={styles.button}
        testID="tap-underlying"
        onPress={() => setUnderlyingTaps(n => n + 1)}>
        <Text style={styles.buttonText}>Tap Underlying</Text>
      </Pressable>
      <Pressable
        accessibilityLabel="Toggle AnimationType"
        style={styles.secondaryButton}
        testID="toggle-animation-type"
        onPress={() =>
          setAnimationType(prev => (prev === 'none' ? 'slide' : 'none'))
        }>
        <Text style={styles.buttonText}>AnimationType: {animationType}</Text>
      </Pressable>
      <Pressable
        accessibilityLabel="Open Modal A"
        style={styles.button}
        testID="open-modal-a"
        onPress={() => setModalAOpen(true)}>
        <Text style={styles.buttonText}>Open Modal A</Text>
      </Pressable>

      <Modal
        animationType={animationType}
        transparent={true}
        visible={modalAOpen}
        onDismiss={() => setModalADismisses(n => n + 1)}
        onRequestClose={() => setModalAOpen(false)}>
        <View style={styles.backdrop}>
          <View style={styles.card}>
            <Text style={styles.heading}>Modal A</Text>
            <Text testID="modal-a-taps">Modal A taps: {modalATaps}</Text>
            <Pressable
              accessibilityLabel="Tap Inside A"
              style={styles.button}
              testID="tap-inside-a"
              onPress={() => setModalATaps(n => n + 1)}>
              <Text style={styles.buttonText}>Tap Inside A</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Same-Tick Switch A to B"
              style={styles.button}
              testID="same-tick-a-to-b"
              onPress={triggerSameTickAtoB}>
              <Text style={styles.buttonText}>Same-Tick Switch A to B</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Overlap Switch A to B"
              style={styles.button}
              testID="overlap-a-to-b"
              onPress={triggerOverlappingAtoB}>
              <Text style={styles.buttonText}>Overlap Switch A to B</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Close Modal A"
              style={styles.closeButton}
              testID="close-modal-a"
              onPress={() => setModalAOpen(false)}>
              <Text style={styles.buttonText}>Close Modal A</Text>
            </Pressable>
          </View>
        </View>
      </Modal>

      <Modal
        animationType={animationType}
        transparent={true}
        visible={modalBOpen}
        onShow={() => setModalBShows(n => n + 1)}
        onRequestClose={() => setModalBOpen(false)}>
        <View style={styles.backdrop}>
          <View style={styles.card}>
            <Text style={styles.heading}>Modal B</Text>
            <Text testID="modal-b-taps">Modal B taps: {modalBTaps}</Text>
            <Pressable
              accessibilityLabel="Tap Inside B"
              style={styles.button}
              testID="tap-inside-b"
              onPress={() => setModalBTaps(n => n + 1)}>
              <Text style={styles.buttonText}>Tap Inside B</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Same-Tick Switch B to A"
              style={styles.button}
              testID="same-tick-b-to-a"
              onPress={triggerSameTickBtoA}>
              <Text style={styles.buttonText}>Same-Tick Switch B to A</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Close Modal B"
              style={styles.closeButton}
              testID="close-modal-b"
              onPress={() => setModalBOpen(false)}>
              <Text style={styles.buttonText}>Close Modal B</Text>
            </Pressable>
          </View>
        </View>
      </Modal>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    alignItems: 'center',
    gap: 12,
    paddingVertical: 16,
  },
  backdrop: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    backgroundColor: 'rgba(0, 0, 0, 0.45)',
  },
  card: {
    width: '84%',
    backgroundColor: '#FFFFFF',
    borderRadius: 16,
    padding: 20,
    alignItems: 'center',
    gap: 10,
  },
  heading: {
    fontSize: 18,
    fontWeight: '700',
    color: '#111111',
  },
  button: {
    backgroundColor: '#1877F2',
    borderRadius: 10,
    paddingHorizontal: 16,
    paddingVertical: 10,
  },
  secondaryButton: {
    backgroundColor: '#4B5563',
    borderRadius: 10,
    paddingHorizontal: 16,
    paddingVertical: 10,
  },
  closeButton: {
    backgroundColor: '#DC2626',
    borderRadius: 10,
    paddingHorizontal: 16,
    paddingVertical: 10,
  },
  buttonText: {
    color: '#FFFFFF',
    fontWeight: '600',
  },
});

export default {
  title: 'Sibling Modal Handoff',
  name: 'sibling-modal-handoff',
  description:
    'Reproduces same-tick and overlapping sibling <Modal> handoff on iOS.',
  render: (): React.Node => <ModalSiblingHandoff />,
} as RNTesterModuleExample;
