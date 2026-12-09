/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostComponent, ViewProps} from 'react-native';

import * as React from 'react';
import {
  AccessibilityInfo,
  Animated,
  Modal,
  Pressable,
  ScrollView,
  StyleSheet,
  Switch,
  Text,
  TextInput,
  View,
} from 'react-native';
import * as NativeComponentRegistry from 'react-native/Libraries/NativeComponent/NativeComponentRegistry';

type CanvasExampleProps = Readonly<{...ViewProps, path: string}>;
const CanvasExample: HostComponent<CanvasExampleProps> =
  NativeComponentRegistry.get<CanvasExampleProps>('RNTCanvasExample', () => ({
    uiViewClassName: 'RNTCanvasExample',
    validAttributes: {path: true},
  }));

const sampleText =
  'Resize the sample to compare rounded clipping and line wrapping.\n中文与组合 emoji 👩🏽‍💻 混排，宽度变化后仍应完整。';

const inlineAction = 'Resize';
const longParagraph = Array.from(
  {length: 60},
  (_, i) => `${i + 1}. 一段中文和 emoji 👩🏽‍💻 · paragraph text`,
).join('\n');

type Props = {fabricRenderer?: string};

export default function SkiaSurfaceExample({
  fabricRenderer,
}: Props): React.Node {
  const [count, setCount] = React.useState(0);
  const [stripOpacity] = React.useState(() => new Animated.Value(1));
  const faded = React.useRef(false);
  const animateStrip = () => {
    faded.current = !faded.current;
    Animated.timing(stripOpacity, {
      toValue: faded.current ? 0.25 : 1,
      duration: 250,
      useNativeDriver: true,
    }).start();
  };
  const [narrow, setNarrow] = React.useState(false);
  const [embedding, setEmbedding] = React.useState(false);
  const [enabled, setEnabled] = React.useState(false);
  const [overlayPresses, setOverlayPresses] = React.useState(0);
  const [backgroundPresses, setBackgroundPresses] = React.useState(0);
  const [lineSummary, setLineSummary] = React.useState('');
  const [scrollSample, setScrollSample] = React.useState(false);
  const [nestedScroll, setNestedScroll] = React.useState(false);
  const [paragraphKey, setParagraphKey] = React.useState(0);
  const paragraph = React.useRef<React.ElementRef<typeof Text> | null>(null);
  const paragraphScroll = React.useRef<React.ElementRef<
    typeof ScrollView,
  > | null>(null);
  const [nativeModal, setNativeModal] = React.useState(false);
  const modalScroll = React.useRef<React.ElementRef<typeof ScrollView> | null>(
    null,
  );
  if (nativeModal) {
    return (
      <Modal visible onRequestClose={() => setNativeModal(false)}>
        <ScrollView
          ref={modalScroll}
          contentContainerStyle={styles.modalContent}
          style={styles.nativeModal}>
          <Pressable
            style={styles.button}
            onPress={() => modalScroll.current?.scrollToEnd({animated: false})}>
            <Text style={styles.label}>Jump to last row</Text>
          </Pressable>
          <Pressable
            onPress={() => setNativeModal(false)}
            style={styles.toggle}>
            <Text style={styles.toggleLabel}>Close modal</Text>
          </Pressable>
          {Array.from({length: 40}, (_, index) => (
            <Text key={index} style={styles.body}>
              Modal row {index + 1}
            </Text>
          ))}
          <Pressable
            style={styles.button}
            onPress={() =>
              modalScroll.current?.scrollTo({y: 0, animated: false})
            }>
            <Text style={styles.label}>Return to first row</Text>
          </Pressable>
        </ScrollView>
      </Modal>
    );
  }
  if (nestedScroll) {
    return (
      <View style={styles.page}>
        <ScrollView style={styles.nestedOuter}>
          <Text style={styles.sampleTitle}>Outer list</Text>
          <ScrollView nestedScrollEnabled style={styles.scrollArea}>
            {Array.from({length: 12}, (_, index) => (
              <Text key={index} style={styles.body}>
                Inner row {index + 1}
              </Text>
            ))}
          </ScrollView>
          {Array.from({length: 20}, (_, index) => (
            <Text key={index} style={styles.body}>
              Outer row {index + 1}
            </Text>
          ))}
        </ScrollView>
        <Pressable onPress={() => setNestedScroll(false)} style={styles.button}>
          <Text style={styles.label}>Back</Text>
        </Pressable>
      </View>
    );
  }
  if (scrollSample) {
    return (
      <View style={styles.page}>
        <ScrollView ref={paragraphScroll} style={styles.scrollArea}>
          <Text ref={paragraph} key={paragraphKey} style={styles.body}>
            {longParagraph}
          </Text>
        </ScrollView>
        <Pressable
          onPress={() =>
            paragraphScroll.current?.scrollTo({y: 120, animated: true})
          }
          style={styles.toggle}>
          <Text style={styles.toggleLabel}>Scroll to 120</Text>
        </Pressable>
        <Pressable
          onPress={() =>
            paragraphScroll.current?.scrollTo({y: 0, animated: true})
          }
          style={styles.toggle}>
          <Text style={styles.toggleLabel}>Scroll to top</Text>
        </Pressable>
        <Pressable
          onPress={() => setParagraphKey(key => key + 1)}
          style={styles.toggle}>
          <Text style={styles.toggleLabel}>Redraw paragraph</Text>
        </Pressable>
        <Pressable
          onPress={() => {
            if (paragraph.current != null) {
              AccessibilityInfo.sendAccessibilityEvent(
                paragraph.current,
                'focus',
              );
            }
          }}
          style={styles.toggle}>
          <Text style={styles.toggleLabel}>Focus paragraph</Text>
        </Pressable>
        <Pressable onPress={() => setNestedScroll(true)} style={styles.toggle}>
          <Text style={styles.toggleLabel}>Nested scroll</Text>
        </Pressable>
        <Pressable onPress={() => setScrollSample(false)} style={styles.button}>
          <Text style={styles.label}>Back</Text>
        </Pressable>
      </View>
    );
  }
  if (embedding) {
    return (
      <View style={styles.page}>
        <Text style={styles.sampleTitle}>Embedded native controls</Text>
        <ScrollView
          style={styles.scrollArea}
          contentContainerStyle={styles.scrollContent}>
          <View>
            <Pressable
              accessibilityLabel="Background behind controls"
              onPress={() => setBackgroundPresses(value => value + 1)}
              style={[StyleSheet.absoluteFill, styles.behindControls]}
            />
            <View
              pointerEvents="box-none"
              style={[styles.controls, enabled && styles.transformed]}>
              <TextInput
                multiline
                scrollEnabled={false}
                accessibilityLabel="Enter text"
                placeholder="Enter text"
                style={styles.editor}
              />
              <Switch
                accessibilityLabel="Transform controls"
                value={enabled}
                onValueChange={setEnabled}
              />
            </View>
            <Pressable
              accessibilityRole="button"
              onPress={() => setOverlayPresses(value => value + 1)}
              style={styles.inputOverlay}>
              <Text style={styles.overlayLabel}>Overlay: {overlayPresses}</Text>
            </Pressable>
          </View>
          <Text style={styles.body}>End of scroll area</Text>
        </ScrollView>
        <Text style={styles.body}>Background presses: {backgroundPresses}</Text>
        <Pressable onPress={() => setScrollSample(true)} style={styles.toggle}>
          <Text style={styles.toggleLabel}>Show long paragraph</Text>
        </Pressable>
        <Pressable onPress={() => setNativeModal(true)} style={styles.toggle}>
          <Text style={styles.toggleLabel}>Show scrollable native modal</Text>
        </Pressable>
        <Pressable onPress={() => setEmbedding(false)} style={styles.button}>
          <Text style={styles.label}>Back</Text>
        </Pressable>
      </View>
    );
  }
  return (
    <View style={styles.page}>
      <View style={styles.panel}>
        <View style={styles.header}>
          <Text style={styles.title}>
            {fabricRenderer === 'skia' ? 'Skia' : 'Native'}
          </Text>
          <Pressable
            onPress={() => setNarrow(value => !value)}
            style={styles.toggle}>
            <Text style={styles.toggleLabel}>
              {narrow ? 'Reset width' : 'Narrow width'}
            </Text>
          </Pressable>
        </View>
        <View style={[styles.sample, narrow && styles.narrow]}>
          <View style={styles.strip}>
            <Animated.View style={[styles.orange, {opacity: stripOpacity}]} />
            <View style={styles.blue} />
          </View>
          <View style={styles.titleShadow}>
            <Text style={styles.sampleTitle}>Text layout</Text>
          </View>
          <Text
            style={styles.body}
            onTextLayout={({nativeEvent: {lines}}) => {
              const reported = lines.map(line => line.text).join('');
              setLineSummary(
                reported === sampleText + '\n' + inlineAction
                  ? `${lines.length} lines`
                  : `${lines.length} lines (text mismatch)`,
              );
            }}>
            {sampleText}
            {'\n'}
            <Text
              accessibilityRole="link"
              style={styles.inlineLink}
              onPress={() => setNarrow(value => !value)}>
              {inlineAction}
            </Text>
          </Text>
          <Text style={styles.body}>{lineSummary}</Text>
        </View>
        <Pressable onPress={() => setEmbedding(true)} style={styles.toggle}>
          <Text style={styles.toggleLabel}>Show native controls</Text>
        </Pressable>
        <View
          style={[styles.counterArea, count % 2 === 1 && styles.clipShadow]}>
          <Pressable
            accessibilityHint="Long press to fade or restore the orange strip"
            onLongPress={animateStrip}
            hitSlop={{left: 8, right: 8}}
            onPress={() => setCount(value => value + 1)}
            style={[
              styles.button,
              styles.shadow,
              count % 2 === 1 && styles.selected,
            ]}>
            <Text style={styles.label}>Press count: {count}</Text>
            {fabricRenderer === 'skia' && (
              <CanvasExample
                style={styles.canvas}
                pointerEvents="none"
                path={
                  count % 2
                    ? 'M0 15 Q24 -8 48 10 T96 5'
                    : 'M0 12 L22 12 L32 3 L45 17 L58 8 L96 8'
                }
              />
            )}
          </Pressable>
        </View>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  modalContent: {paddingVertical: 56},
  nativeModal: {flex: 1, backgroundColor: 'white'},
  page: {
    flex: 1,
    justifyContent: 'center',
    paddingHorizontal: 18,
    backgroundColor: '#e9edea',
  },
  nestedOuter: {height: 280, flexGrow: 0, backgroundColor: 'white'},
  scrollArea: {height: 144, flexGrow: 0},
  scrollContent: {minHeight: 280, justifyContent: 'space-between'},
  behindControls: {backgroundColor: '#ffa851'},
  controls: {
    overflow: 'hidden',
    backgroundColor: '#ffffff',
    borderRadius: 28,
  },
  transformed: {opacity: 0.6, transform: [{scale: 0.8}]},
  editor: {height: 44, borderColor: '#17605d', borderWidth: 1},
  inputOverlay: {
    position: 'absolute',
    right: 8,
    top: 6,
    height: 32,
    paddingHorizontal: 10,
    justifyContent: 'center',
    backgroundColor: '#174f70',
  },
  overlayLabel: {color: 'white'},
  panel: {padding: 16, backgroundColor: '#ffffff', borderRadius: 16},
  header: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'space-between',
    marginBottom: 10,
  },
  title: {fontSize: 29, color: '#1a3430'},
  toggle: {
    paddingHorizontal: 12,
    minHeight: 40,
    justifyContent: 'center',
    backgroundColor: '#e5eee8',
    borderRadius: 8,
  },
  toggleLabel: {fontSize: 14, color: '#294338'},
  sample: {
    width: '100%',
    backgroundColor: '#f3f3ea',
    paddingBottom: 10,
    borderRadius: 8,
    overflow: 'hidden',
  },
  narrow: {width: '70%'},
  strip: {
    height: 24,
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'space-between',
    backgroundColor: '#213e45',
    overflow: 'hidden',
  },
  orange: {
    marginLeft: -9,
    width: 65,
    height: 16,
    borderRadius: 8,
    backgroundColor: '#ffa851',
  },
  blue: {marginRight: -8, width: 68, height: 10, backgroundColor: '#80cad6'},
  titleShadow: {
    paddingBottom: 4,
    filter: [{dropShadow: '3px 2px 0px #d95219'}],
  },
  sampleTitle: {
    marginHorizontal: 12,
    marginTop: 8,
    fontSize: 19,
    color: '#243731',
  },
  inlineLink: {color: '#17605d', textDecorationLine: 'underline'},
  body: {marginHorizontal: 12, marginTop: 4, fontSize: 15, color: '#455850'},
  button: {
    marginTop: 12,
    minHeight: 44,
    paddingHorizontal: 16,
    justifyContent: 'center',
    backgroundColor: '#17605d',
    borderRadius: 8,
  },
  shadow: {
    elevation: 8,
    shadowColor: '#000000',
    shadowOffset: {width: 0, height: 4},
    shadowRadius: 6,
    shadowOpacity: 0.45,
  },
  canvas: {position: 'absolute', right: 12, width: 96, height: 20},
  counterArea: {marginHorizontal: -8, paddingHorizontal: 8},
  clipShadow: {overflow: 'hidden'},
  selected: {backgroundColor: '#613b79'},
  label: {fontSize: 17, color: '#ffffff'},
});
