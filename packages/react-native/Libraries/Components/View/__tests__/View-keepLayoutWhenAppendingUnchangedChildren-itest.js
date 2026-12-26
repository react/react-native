/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags keepLayoutWhenAppendingUnchangedChildren:*
 * @fantom_flags updateRuntimeShadowNodeReferencesOnCommit:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Text, View} from 'react-native';

// React rebuilds the children of an updated node by cloning it without
// children and appending them one by one. With
// `keepLayoutWhenAppendingUnchangedChildren`, the clone stays clean when the
// appended children lay out as before. These tests run with the flag off and
// on, render a sequence of updates, and check that the layout matches a fresh
// render of the last update.

// `null` for a ref whose element is not rendered in the last update.
function rectOf(ref: {
  current: HostInstance | null,
}): ?[number, number, number, number] {
  if (ref.current == null) {
    return null;
  }
  const rect = ref.current.getBoundingClientRect();
  return [rect.x, rect.y, rect.width, rect.height];
}

type Refs = ReadonlyArray<React.RefObject<HostInstance | null>>;

function createRefs(count: number): Refs {
  return Array.from({length: count}, () => React.createRef<HostInstance>());
}

function expectSameLayoutAsFreshRender(
  render: (step: number, refs: Refs) => React.MixedElement,
  stepCount: number,
  refCount: number,
): void {
  const refs = createRefs(refCount);
  const root = Fantom.createRoot();
  for (let step = 0; step < stepCount; step++) {
    Fantom.runTask(() => {
      root.render(render(step, refs));
    });
  }

  const freshRefs = createRefs(refCount);
  const freshRoot = Fantom.createRoot();
  Fantom.runTask(() => {
    freshRoot.render(render(stepCount - 1, freshRefs));
  });

  expect(refs.map(rectOf)).toEqual(freshRefs.map(rectOf));

  root.destroy();
  freshRoot.destroy();
}

// A row of `count` boxes inside two levels of containers, so that a change to
// one box rebuilds the children of every container above it.
function Boxes({
  count,
  colorIndex,
  wideIndex,
  hidden,
  refs,
}: {
  count: number,
  colorIndex: number,
  wideIndex: number,
  hidden?: boolean,
  refs: Refs,
}): React.MixedElement {
  return (
    <View ref={refs[0]} style={{padding: 2}}>
      <View
        ref={refs[1]}
        style={{
          flexDirection: 'row',
          display: hidden === true ? 'none' : 'flex',
        }}>
        {Array.from({length: count}, (_, i) => (
          <View
            key={i}
            ref={refs[2 + i]}
            style={{
              width: i === wideIndex ? 20 : 10,
              height: 10,
              backgroundColor: i === colorIndex ? 'red' : 'blue',
            }}
          />
        ))}
      </View>
      <View ref={refs[2 + count]} style={{height: 5}} />
    </View>
  );
}

describe('keepLayoutWhenAppendingUnchangedChildren', () => {
  it('lays out a size change that follows paint-only changes', () => {
    expectSameLayoutAsFreshRender(
      (step, refs) => (
        <Boxes
          count={4}
          colorIndex={step % 4}
          wideIndex={step >= 3 ? 2 : -1}
          refs={refs}
        />
      ),
      6,
      7,
    );
  });

  it('lays out removed, added and reordered children', () => {
    const counts = [5, 5, 3, 3, 6, 1];
    expectSameLayoutAsFreshRender(
      (step, refs) => (
        <View ref={refs[0]} style={{padding: 1}}>
          <View ref={refs[1]} style={{flexDirection: 'row'}}>
            {Array.from({length: counts[step]}, (_, i) => {
              const id = step === 4 ? counts[step] - 1 - i : i;
              return (
                <View
                  key={id}
                  ref={refs[2 + i]}
                  style={{width: 4 + id, height: 4 + (id % 2)}}
                />
              );
            })}
          </View>
        </View>
      ),
      counts.length,
      8,
    );
  });

  it('lays out children that changed while their parent was hidden', () => {
    expectSameLayoutAsFreshRender(
      (step, refs) => (
        <Boxes
          count={step >= 2 ? 3 : 5}
          colorIndex={step}
          wideIndex={step >= 2 ? 0 : -1}
          hidden={step === 1 || step === 2}
          refs={refs}
        />
      ),
      4,
      8,
    );
  });

  it('lays out an inline view whose children were removed', () => {
    expectSameLayoutAsFreshRender(
      (step, refs) => (
        <Text ref={refs[0]}>
          before
          <View ref={refs[1]} style={{flexDirection: 'row'}}>
            {Array.from({length: step === 0 ? 3 : 1}, (_, i) => (
              <View
                key={i}
                style={{
                  width: 8,
                  height: 8,
                  backgroundColor: step === 2 ? 'red' : 'blue',
                }}
              />
            ))}
          </View>
          after
        </Text>
      ),
      3,
      2,
    );
  });

  it('lays out a tree rendered again after the root was emptied', () => {
    const refs = createRefs(7);
    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(<Boxes count={4} colorIndex={0} wideIndex={1} refs={refs} />);
    });
    Fantom.runTask(() => {
      // An empty fragment commits the root without children.
      root.render(<></>);
    });
    Fantom.runTask(() => {
      root.render(<Boxes count={4} colorIndex={1} wideIndex={2} refs={refs} />);
    });

    const freshRefs = createRefs(7);
    const freshRoot = Fantom.createRoot();
    Fantom.runTask(() => {
      freshRoot.render(
        <Boxes count={4} colorIndex={1} wideIndex={2} refs={freshRefs} />,
      );
    });

    expect(refs.map(rectOf)).toEqual(freshRefs.map(rectOf));

    root.destroy();
    freshRoot.destroy();
  });
  it('sends onLayout to a view that gets the handler after it mounted', () => {
    const onLayout = jest.fn();
    const root = Fantom.createRoot();
    const render = (step: number) => (
      <View style={{padding: 1}}>
        <View style={{flexDirection: 'row'}}>
          <View
            style={{
              width: 4,
              height: 4,
              backgroundColor: step === 0 ? 'red' : 'blue',
            }}
          />
          <View
            style={{width: 6, height: 6}}
            onLayout={step === 1 ? onLayout : undefined}
          />
        </View>
      </View>
    );
    Fantom.runTask(() => {
      root.render(render(0));
    });
    Fantom.flushAllNativeEvents();
    Fantom.runTask(() => {
      root.render(render(1));
    });
    Fantom.flushAllNativeEvents();

    expect(onLayout).toHaveBeenCalledTimes(1);

    root.destroy();
  });

  it('lays out an absolute child after its static parent loses its transform', () => {
    expectSameLayoutAsFreshRender(
      (step, refs) => (
        <View ref={refs[0]} style={{padding: 10}}>
          <View
            ref={refs[1]}
            style={{
              position: 'static',
              margin: 5,
              width: 20,
              height: 20,
              transform: step === 0 ? [{translateX: 3}] : [],
            }}>
            <View
              ref={refs[2]}
              style={{
                position: 'absolute',
                left: 1,
                top: 1,
                width: 2,
                height: 2,
              }}
            />
          </View>
          <View
            ref={refs[3]}
            style={{
              width: 4,
              height: 4,
              backgroundColor: step === 0 ? 'red' : 'blue',
            }}
          />
        </View>
      ),
      2,
      4,
    );
  });
});
