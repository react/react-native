/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @fantom_flags enableConditionalStyleValues:true enableCppPropsIteratorSetter:true
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import ReactNativeStyleAttributes from '../../Components/View/ReactNativeStyleAttributes';
import {
  create,
  diff,
} from '../../ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload';
import processColor from '../processColor';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';
import {Text, View} from 'react-native';

const DARK = '@media (prefers-color-scheme: dark)';
const LIGHT = '@media (prefers-color-scheme: light)';

const WHITE = 'rgba(255, 255, 255, 1)';
const BLACK = 'rgba(0, 0, 0, 1)';
const NAVY = 'rgba(0, 0, 128, 1)';
const RED = 'rgba(255, 0, 0, 1)';

// The style types cannot check a media query that is a `string` variable.
function conditional(
  defaultValue: unknown,
  query: string,
  value: unknown,
): $FlowFixMe {
  const result: {[key: string]: unknown} = {default: defaultValue};
  result[query] = value;
  return result;
}

const whiteOrBlack = conditional('white', DARK, 'black');

// Two spellings of the same media query, which both match in dark mode.
const DARK_NO_SPACE = '@media (prefers-color-scheme:dark)';

function darkTwice(first: number, second: number): $FlowFixMe {
  return {default: 0, [DARK]: first, [DARK_NO_SPACE]: second};
}

function darkTwiceSwapped(first: number, second: number): $FlowFixMe {
  return {default: 0, [DARK_NO_SPACE]: second, [DARK]: first};
}

function render(root: Fantom.Root, element: React.MixedElement) {
  Fantom.runTask(() => {
    root.render(element);
  });
}

function output(root: Fantom.Root): React.Node {
  return root
    .getRenderedOutput({props: ['backgroundColor', 'opacity']})
    .toJSX();
}

describe('the props payload', () => {
  const attributes = {style: ReactNativeStyleAttributes};

  it('moves a conditional style value to `$conditional`', () => {
    expect(
      create({style: {opacity: 1, backgroundColor: whiteOrBlack}}, attributes),
    ).toEqual({
      opacity: 1,
      $conditional: {
        backgroundColor: {
          default: processColor('white'),
          [DARK]: processColor('black'),
        },
      },
    });
  });

  it('sends `null` for an invalid value', () => {
    expect(
      create(
        {style: {backgroundColor: conditional('not-a-color', DARK, 'black')}},
        attributes,
      ),
    ).toEqual({
      $conditional: {
        backgroundColor: {default: null, [DARK]: processColor('black')},
      },
    });
  });

  describe('without `default`', () => {
    const originalConsoleError = console.error;
    let mockConsoleError: JestMockFn<Array<unknown>, unknown>;

    beforeEach(() => {
      mockConsoleError = jest.fn();
      // $FlowFixMe[cannot-write]
      console.error = mockConsoleError;
    });

    afterEach(() => {
      // $FlowFixMe[cannot-write]
      console.error = originalConsoleError;
    });

    it('sends `null` and logs an error', () => {
      expect(
        create({style: {backgroundColor: {[DARK]: 'black'}}}, attributes),
      ).toEqual({backgroundColor: null});
      expect(mockConsoleError).toHaveBeenCalledTimes(1);
      expect(mockConsoleError.mock.calls[0][0]).toContain(
        'The conditional style value of "backgroundColor" has no "default" key.',
      );
    });

    it('sends `null` in place of a conditional value', () => {
      expect(
        diff(
          {style: {backgroundColor: whiteOrBlack}},
          {style: {backgroundColor: {[DARK]: 'black'}}},
          attributes,
        ),
      ).toEqual({backgroundColor: null});
      expect(mockConsoleError).toHaveBeenCalledTimes(1);
    });
  });

  it('keeps an object value without a media query', () => {
    const shadowOffset = {width: 1, height: 2};
    expect(create({style: {shadowOffset}}, attributes)).toEqual({
      shadowOffset,
    });
  });

  it('uses the last value in a style array', () => {
    expect(
      create(
        {style: [{backgroundColor: whiteOrBlack}, {backgroundColor: 'red'}]},
        attributes,
      ),
    ).toEqual({backgroundColor: processColor('red')});

    expect(
      create(
        {style: [{backgroundColor: 'red'}, {backgroundColor: whiteOrBlack}]},
        attributes,
      ),
    ).toEqual({
      $conditional: {
        backgroundColor: {
          default: processColor('white'),
          [DARK]: processColor('black'),
        },
      },
    });
  });

  it('sends only the conditional values that changed', () => {
    const opacity = conditional(1, DARK, 0.5);
    expect(
      diff(
        {style: {backgroundColor: whiteOrBlack, opacity}},
        {style: {backgroundColor: whiteOrBlack, opacity}},
        attributes,
      ),
    ).toBe(null);

    // An equal value that is a new object.
    expect(
      diff(
        {style: {opacity}},
        {style: {opacity: conditional(1, DARK, 0.5)}},
        attributes,
      ),
    ).toBe(null);

    expect(
      diff(
        {style: {backgroundColor: whiteOrBlack, opacity}},
        {
          style: {
            backgroundColor: whiteOrBlack,
            opacity: conditional(1, DARK, 0.25),
          },
        },
        attributes,
      ),
    ).toEqual({$conditional: {opacity: {default: 1, [DARK]: 0.25}}});
  });

  it('sends the value when only the key order changes', () => {
    // Native uses the last media query that matches.
    expect(
      diff(
        {style: {opacity: darkTwice(0.2, 0.8)}},
        {style: {opacity: darkTwiceSwapped(0.2, 0.8)}},
        attributes,
      ),
    ).toEqual({
      $conditional: {opacity: {default: 0, [DARK_NO_SPACE]: 0.8, [DARK]: 0.2}},
    });
  });

  it('sends a plain value or `null` when a value is no longer conditional', () => {
    expect(
      diff(
        {style: {backgroundColor: whiteOrBlack}},
        {style: {backgroundColor: 'red'}},
        attributes,
      ),
    ).toEqual({backgroundColor: processColor('red')});

    expect(
      diff({style: {backgroundColor: whiteOrBlack}}, {style: {}}, attributes),
    ).toEqual({backgroundColor: null});
  });
});

describe('conditional style values', () => {
  afterEach(() => {
    Fantom.setColorScheme('light');
  });

  it('renders the default in light mode', () => {
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    expect(output(root)).toEqual(<rn-view backgroundColor={WHITE} />);
  });

  it('renders the matching value in dark mode', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    expect(output(root)).toEqual(<rn-view backgroundColor={BLACK} />);
  });

  it('renders the default when no condition matches', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(
      root,
      <View style={{backgroundColor: conditional('red', LIGHT, 'white')}} />,
    );
    expect(output(root)).toEqual(<rn-view backgroundColor={RED} />);
  });

  it('uses a later plain value in the style array', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(
      root,
      <View
        style={[{backgroundColor: whiteOrBlack}, {backgroundColor: 'red'}]}
      />,
    );
    expect(output(root)).toEqual(<rn-view backgroundColor={RED} />);
  });

  it('keeps the matching value when another prop changes', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack, opacity: 1}} />);
    render(
      root,
      <View style={{backgroundColor: whiteOrBlack, opacity: 0.5}} />,
    );
    expect(output(root)).toEqual(
      <rn-view backgroundColor={BLACK} opacity="0.5" />,
    );
  });

  it('updates the value when its conditions change', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    render(
      root,
      <View style={{backgroundColor: conditional('white', DARK, 'navy')}} />,
    );
    expect(output(root)).toEqual(<rn-view backgroundColor={NAVY} />);
  });

  it('updates the value when only the key order changes', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{opacity: darkTwice(0.2, 0.8)}} />);
    expect(output(root)).toEqual(<rn-view opacity="0.8" />);

    render(root, <View style={{opacity: darkTwiceSwapped(0.2, 0.8)}} />);
    expect(output(root)).toEqual(<rn-view opacity="0.2" />);
  });

  it('keeps a conditional value when another prop becomes conditional', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    render(
      root,
      <View
        style={{
          backgroundColor: whiteOrBlack,
          opacity: conditional(1, DARK, 0.5),
        }}
      />,
    );
    expect(output(root)).toEqual(
      <rn-view backgroundColor={BLACK} opacity="0.5" />,
    );

    Fantom.setColorScheme('light');
    expect(output(root)).toEqual(<rn-view backgroundColor={WHITE} />);
  });

  it('removes the conditional value when the value becomes plain', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    render(root, <View style={{backgroundColor: 'red'}} />);
    expect(output(root)).toEqual(<rn-view backgroundColor={RED} />);

    Fantom.setColorScheme('light');
    expect(output(root)).toEqual(<rn-view backgroundColor={RED} />);
  });

  it('resets the value when the style is removed', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    render(root, <View collapsable={false} style={{opacity: 0.5}} />);
    expect(output(root)).toEqual(<rn-view opacity="0.5" />);
  });

  it('updates rendered views when the color scheme changes', () => {
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    expect(output(root)).toEqual(<rn-view backgroundColor={WHITE} />);

    Fantom.setColorScheme('dark');
    expect(output(root)).toEqual(<rn-view backgroundColor={BLACK} />);

    Fantom.setColorScheme('light');
    expect(output(root)).toEqual(<rn-view backgroundColor={WHITE} />);
  });

  it('updates the layout when the color scheme changes', () => {
    const root = Fantom.createRoot();
    const ref = createRef<HostInstance>();
    render(
      root,
      <View
        ref={ref}
        style={{width: conditional(100, DARK, 200), height: 10}}
      />,
    );
    const width = () => nullthrows(ref.current).getBoundingClientRect().width;
    expect(width()).toBe(100);

    Fantom.setColorScheme('dark');
    expect(width()).toBe(200);
  });

  it('keeps the new value when React updates another view', () => {
    const root = Fantom.createRoot();
    const renderWithOpacity = (opacity: number) =>
      render(
        root,
        <View collapsable={false}>
          <View style={{backgroundColor: whiteOrBlack}} />
          <View style={{opacity}} />
        </View>,
      );
    renderWithOpacity(1);

    // React still holds the views that were resolved for light mode.
    Fantom.setColorScheme('dark');
    renderWithOpacity(0.5);
    renderWithOpacity(0.25);
    expect(output(root)).toEqual(
      <rn-view>
        <rn-view key="0" backgroundColor={BLACK} />
        <rn-view key="1" opacity="0.25" />
      </rn-view>,
    );
  });

  it('updates only the views with conditional values, on each surface', () => {
    const first = Fantom.createRoot();
    render(
      first,
      <View nativeID="P" collapsable={false}>
        <View nativeID="A" style={{backgroundColor: whiteOrBlack}} />
        <View nativeID="B" style={{backgroundColor: 'red'}} />
      </View>,
    );
    const second = Fantom.createRoot();
    render(
      second,
      <View nativeID="C" style={{backgroundColor: whiteOrBlack}} />,
    );
    first.takeMountingManagerLogs();
    second.takeMountingManagerLogs();

    Fantom.setColorScheme('dark');
    expect(first.takeMountingManagerLogs()).toEqual([
      'Update {type: "View", nativeID: "A"}',
    ]);
    expect(second.takeMountingManagerLogs()).toEqual([
      'Update {type: "View", nativeID: "C"}',
    ]);
  });

  it('makes no native updates without a change', () => {
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: 'red'}} />);
    root.takeMountingManagerLogs();

    Fantom.setColorScheme('dark');
    expect(root.takeMountingManagerLogs()).toEqual([]);

    render(root, <View style={{backgroundColor: whiteOrBlack}} />);
    root.takeMountingManagerLogs();
    // The same color scheme again.
    Fantom.setColorScheme('dark');
    expect(root.takeMountingManagerLogs()).toEqual([]);
  });

  it('updates the color of a text when the color scheme changes', () => {
    const root = Fantom.createRoot();
    render(
      root,
      <Text style={{color: conditional('white', DARK, 'navy')}}>hello</Text>,
    );
    const textOutput = () =>
      root.getRenderedOutput({props: ['foregroundColor']}).toJSX();
    expect(textOutput()).toEqual(
      <rn-paragraph foregroundColor={WHITE}>hello</rn-paragraph>,
    );

    Fantom.setColorScheme('dark');
    expect(textOutput()).toEqual(
      <rn-paragraph foregroundColor={NAVY}>hello</rn-paragraph>,
    );
  });

  it('uses the current color scheme for a new conditional value', () => {
    const root = Fantom.createRoot();
    render(root, <View style={{backgroundColor: whiteOrBlack}} />);

    Fantom.setColorScheme('dark');
    render(
      root,
      <View style={{backgroundColor: conditional('white', DARK, 'navy')}} />,
    );
    expect(output(root)).toEqual(<rn-view backgroundColor={NAVY} />);
  });

  it('resolves a conditional value set with setNativeProps', () => {
    Fantom.setColorScheme('dark');
    const root = Fantom.createRoot();
    const ref = createRef<HostInstance>();
    const childRef = createRef<HostInstance>();
    const renderWithChild = (opacity: number) =>
      render(
        root,
        <View ref={ref} collapsable={false} style={{opacity}}>
          <View ref={childRef} collapsable={false} />
        </View>,
      );
    renderWithChild(1);

    Fantom.runTask(() => {
      nullthrows(ref.current).setNativeProps({
        style: {backgroundColor: whiteOrBlack},
      });
    });
    expect(output(root)).toEqual(
      <rn-view backgroundColor={BLACK}>
        <rn-view />
      </rn-view>,
    );

    // A change of the child clones the view, which applies the
    // `setNativeProps` props again with an empty `ContextContainer`.
    Fantom.runTask(() => {
      nullthrows(childRef.current).setNativeProps({style: {opacity: 0.25}});
    });
    expect(output(root)).toEqual(
      <rn-view backgroundColor={BLACK}>
        <rn-view opacity="0.25" />
      </rn-view>,
    );
  });
});
