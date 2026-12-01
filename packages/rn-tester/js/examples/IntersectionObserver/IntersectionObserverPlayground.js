/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @flow strict-local
 */

import type {HostInstance} from 'react-native';

import RNTesterText from '../../components/RNTesterText';
import {RNTesterThemeContext} from '../../components/RNTesterTheme';
import * as React from 'react';
import {useContext, useLayoutEffect, useRef, useState} from 'react';
import {Pressable, ScrollView, StyleSheet, TextInput, View} from 'react-native';

export const name = 'IntersectionObserver Playground';
export const title = 'Playground';
export const description =
  'Explore root, rootMargin, scrollMargin, and thresholds on a list of items.';

export function render(): React.Node {
  return <IntersectionObserverPlayground />;
}

type RootMode = 'viewport' | 'explicit';

const ROOT_CHOICES: ReadonlyArray<{mode: RootMode, label: string}> = [
  {mode: 'viewport', label: 'Default'},
  {mode: 'explicit', label: 'Explicit'},
];

type Settings = Readonly<{
  root: RootMode,
  rootMargin: string,
  scrollMargin: string,
  threshold: string,
  rnRootThreshold: string,
}>;

const PRESETS = [
  {
    id: 'full',
    label: 'Full impression',
    threshold: '1',
    scrollMargin: '0px',
  },
  {
    id: 'partial',
    label: 'Partial impression',
    threshold: '0.5',
    scrollMargin: '0px',
  },
  {
    id: 'prefetch',
    label: 'Prefetch',
    threshold: '0',
    scrollMargin: '96px 0px',
  },
] as const;

type Preset = (typeof PRESETS)[number];

const DEFAULT_SETTINGS: Settings = {
  root: 'viewport',
  rootMargin: '0px',
  scrollMargin: PRESETS[0].scrollMargin,
  threshold: PRESETS[0].threshold,
  rnRootThreshold: '',
};

const ITEMS = [104, 32, 36, 80, 40, 112, 56, 128, 48, 96, 64, 144].map(
  (height, index) => ({number: index + 1, height}),
);

type OptionField =
  'rootMargin' | 'scrollMargin' | 'threshold' | 'rnRootThreshold';

const FIELDS: ReadonlyArray<{
  key: OptionField,
  placeholder: string,
}> = [
  {key: 'rootMargin', placeholder: 'e.g. 20px 0px or 10%'},
  {key: 'scrollMargin', placeholder: 'e.g. 20px 0px or 10%'},
  {key: 'threshold', placeholder: 'e.g. 0, 0.5, 1'},
  {key: 'rnRootThreshold', placeholder: 'Optional: e.g. 0.1, 0.2'},
];

function parseThresholds(input: string, option: string): Array<number> | void {
  if (input.trim() === '') {
    return undefined;
  }
  return input.split(',').map(value => {
    const ratio = Number(value);
    if (
      value.trim() === '' ||
      !Number.isFinite(ratio) ||
      ratio < 0 ||
      ratio > 1
    ) {
      throw new Error(`${option} needs comma-separated numbers from 0 to 1.`);
    }
    return ratio;
  });
}

function updateOption(
  settings: Settings,
  field: OptionField,
  value: string,
): Settings {
  return match (field) {
    'rootMargin' => {...settings, rootMargin: value},
    'scrollMargin' => {...settings, scrollMargin: value},
    'threshold' => {...settings, threshold: value},
    'rnRootThreshold' => {...settings, rnRootThreshold: value},
  };
}

function formatSize(rect: DOMRectReadOnly | null): string {
  return rect == null
    ? 'Unavailable'
    : `${Math.round(rect.width)} × ${Math.round(rect.height)}`;
}

component IntersectionObserverPlayground() {
  const theme = useContext(RNTesterThemeContext);
  const rootRef = useRef<HostInstance | null>(null);
  const itemRefs = useRef(new Map<number, HostInstance>());
  const [draft, setDraft] = useState(DEFAULT_SETTINGS);
  const [applied, setApplied] = useState(DEFAULT_SETTINGS);
  const [presetId, setPresetId] = useState<Preset['id'] | null>('full');
  const [error, setError] = useState<string | null>(null);
  const [entriesByItem, setEntriesByItem] = useState<
    ReadonlyMap<number, IntersectionObserverEntry>,
  >(new Map());
  const [entryCount, setEntryCount] = useState(0);

  useLayoutEffect(() => {
    const root = rootRef.current;
    if (!(root instanceof HTMLElement)) {
      return;
    }

    const itemNumbersByNode = new Map<Element, number>();
    for (const [number, node] of itemRefs.current) {
      if (node instanceof HTMLElement) {
        itemNumbersByNode.set(node, number);
      }
    }

    try {
      const thresholds: {
        threshold?: Array<number>,
        rnRootThreshold?: Array<number>,
      } = {};
      const threshold = parseThresholds(applied.threshold, 'threshold');
      if (threshold != null) {
        thresholds.threshold = threshold;
      }
      const rnRootThreshold = parseThresholds(
        applied.rnRootThreshold,
        'rnRootThreshold',
      );
      if (rnRootThreshold != null) {
        thresholds.rnRootThreshold = rnRootThreshold;
      }
      const observer = new IntersectionObserver(
        entries => {
          setEntriesByItem(previous => {
            const next = new Map(previous);
            for (const entry of entries) {
              const number = itemNumbersByNode.get(entry.target);
              if (number != null) {
                next.set(number, entry);
              }
            }
            return next;
          });
          setEntryCount(count => count + entries.length);
        },
        {
          root: applied.root === 'explicit' ? root : null,
          rootMargin: applied.rootMargin,
          scrollMargin: applied.scrollMargin,
          ...thresholds,
        },
      );
      for (const node of itemNumbersByNode.keys()) {
        observer.observe(node);
      }
      return () => observer.disconnect();
    } catch (cause: unknown) {
      setError(cause instanceof Error ? cause.message : String(cause));
    }
  }, [applied]);

  function applyOptions(settings: Settings): void {
    setError(null);
    setEntriesByItem(new Map());
    setEntryCount(0);
    setApplied({...settings});
  }

  function applyPreset(preset: Preset): void {
    const settings = {
      ...DEFAULT_SETTINGS,
      root: draft.root,
      threshold: preset.threshold,
      scrollMargin: preset.scrollMargin,
    };
    setPresetId(preset.id);
    setDraft(settings);
    applyOptions(settings);
  }

  const matchingItems = ITEMS.filter(
    ({number}) => entriesByItem.get(number)?.isIntersecting,
  );
  const firstEntry = entriesByItem.get(1);

  return (
    <View style={styles.container}>
      <RNTesterText style={styles.heading}>Presets</RNTesterText>
      <View style={styles.choices}>
        {PRESETS.map(preset => (
          <Pressable
            key={preset.id}
            nativeID={`preset-${preset.id}`}
            accessibilityRole="button"
            accessibilityState={{selected: presetId === preset.id}}
            onPress={() => applyPreset(preset)}
            style={[
              styles.choice,
              {borderColor: theme.BorderColor},
              presetId === preset.id && styles.selected,
            ]}>
            <RNTesterText style={styles.presetLabel}>
              {preset.label}
            </RNTesterText>
          </Pressable>
        ))}
      </View>
      <View style={styles.field}>
        <RNTesterText style={styles.fieldLabel}>root</RNTesterText>
        <View
          accessibilityRole="radiogroup"
          style={[styles.choices, styles.rootChoices]}>
          {ROOT_CHOICES.map(({mode, label}) => {
            const selected = applied.root === mode;
            return (
              <Pressable
                key={mode}
                nativeID={`root-${mode}`}
                accessibilityRole="radio"
                accessibilityState={{checked: selected}}
                onPress={() => {
                  if (!selected) {
                    setDraft(current => ({...current, root: mode}));
                    applyOptions({...applied, root: mode});
                  }
                }}
                style={[
                  styles.choice,
                  {borderColor: theme.BorderColor},
                  selected && styles.selectedRoot,
                ]}>
                <RNTesterText style={selected && styles.applyLabel}>
                  {label}
                </RNTesterText>
              </Pressable>
            );
          })}
        </View>
      </View>
      {FIELDS.map(({key, placeholder}) => (
        <View key={key} style={styles.field}>
          <RNTesterText style={styles.fieldLabel}>{key}</RNTesterText>
          <TextInput
            nativeID={key}
            accessibilityLabel={key}
            value={draft[key]}
            onChangeText={value => {
              setPresetId(null);
              setDraft(current => updateOption(current, key, value));
            }}
            placeholder={placeholder}
            placeholderTextColor={theme.SecondaryLabelColor}
            autoCapitalize="none"
            autoCorrect={false}
            style={[
              styles.input,
              {color: theme.LabelColor, borderColor: theme.BorderColor},
            ]}
          />
        </View>
      ))}
      <Pressable
        nativeID="apply-options"
        accessibilityRole="button"
        onPress={() => applyOptions(draft)}
        style={styles.apply}>
        <RNTesterText style={styles.applyLabel}>Apply options</RNTesterText>
      </Pressable>

      <RNTesterText>
        Scroll the numbered list. Highlighted items meet the current observer
        settings. The blue outline marks the explicit root.
      </RNTesterText>
      <View ref={rootRef} style={styles.explicitRoot}>
        <ScrollView
          nativeID="target-scroll"
          accessibilityLabel="Scroll the observed items"
          nestedScrollEnabled={true}
          contentContainerStyle={styles.items}
          style={[
            styles.scroll,
            {backgroundColor: theme.SecondarySystemFillColor},
          ]}>
          {ITEMS.map(({number, height}) => {
            const entry = entriesByItem.get(number);
            const matches = entry?.isIntersecting === true;
            return (
              <View
                key={number}
                nativeID={`item-${number}`}
                ref={(node: HostInstance | null) => {
                  if (node == null) {
                    itemRefs.current.delete(number);
                  } else {
                    itemRefs.current.set(number, node);
                  }
                }}
                style={[
                  styles.item,
                  {
                    height,
                    backgroundColor: theme.SecondaryGroupedBackgroundColor,
                  },
                  matches && styles.match,
                ]}>
                <RNTesterText
                  style={styles.itemLabel}>{`Item #${number}`}</RNTesterText>
                <RNTesterText>
                  {matches ? 'In range' : 'Out of range'}
                </RNTesterText>
              </View>
            );
          })}
        </ScrollView>
        <View
          pointerEvents="none"
          style={[
            styles.outline,
            {opacity: applied.root === 'explicit' ? 1 : 0.35},
          ]}
        />
      </View>

      <View
        accessibilityLiveRegion="polite"
        style={[
          styles.results,
          {backgroundColor: theme.SecondaryGroupedBackgroundColor},
        ]}>
        <RNTesterText style={styles.heading}>Observer results</RNTesterText>
        {error != null ? (
          <RNTesterText>{error}</RNTesterText>
        ) : firstEntry == null ? (
          <RNTesterText>Waiting for observations…</RNTesterText>
        ) : (
          <>
            <RNTesterText>{`Root: ${applied.root === 'viewport' ? 'Default viewport' : 'Explicit root'} · Bounds: ${formatSize(firstEntry.rootBounds)}`}</RNTesterText>
            <RNTesterText>{`In range: ${matchingItems.length === 0 ? 'none' : matchingItems.map(({number}) => `#${number}`).join(', ')} · Entries: ${entryCount}`}</RNTesterText>
          </>
        )}
        <RNTesterText style={styles.caption}>
          Thresholds report crossings, not every scroll frame. threshold uses
          target area; rnRootThreshold uses root area.
        </RNTesterText>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {padding: 12, gap: 8},
  heading: {fontSize: 16, fontWeight: 'bold'},
  choices: {flexDirection: 'row', flexWrap: 'wrap', gap: 6},
  choice: {borderWidth: 1, borderRadius: 6, padding: 7},
  presetLabel: {fontSize: 13},
  selected: {backgroundColor: 'rgba(33, 150, 243, 0.2)'},
  rootChoices: {flex: 1},
  selectedRoot: {backgroundColor: '#1565c0', borderColor: '#1565c0'},
  field: {flexDirection: 'row', alignItems: 'center', gap: 8},
  fieldLabel: {width: 132},
  input: {flex: 1, borderWidth: 1, borderRadius: 6, padding: 6, fontSize: 14},
  apply: {
    alignSelf: 'flex-start',
    backgroundColor: '#1565c0',
    borderRadius: 6,
    padding: 8,
  },
  applyLabel: {color: 'white', fontWeight: 'bold'},
  explicitRoot: {height: 180, marginBottom: 20},
  scroll: {position: 'absolute', top: 0, left: 0, right: 0, height: 200},
  outline: {
    ...StyleSheet.absoluteFill,
    borderWidth: 2,
    borderColor: '#2196f3',
    borderStyle: 'dashed',
  },
  items: {gap: 8, paddingHorizontal: 8},
  item: {
    borderRadius: 6,
    flexDirection: 'row',
    paddingHorizontal: 12,
    alignItems: 'center',
    justifyContent: 'space-between',
  },
  itemLabel: {fontWeight: 'bold'},
  match: {backgroundColor: 'rgba(33, 150, 243, 0.25)'},
  results: {padding: 8, borderRadius: 6, gap: 3},
  caption: {fontSize: 12, marginTop: 4},
});
