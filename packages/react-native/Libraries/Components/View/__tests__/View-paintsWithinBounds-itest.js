/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @fantom_flags enableClipChildrenWhenPaintFitsAndroid:true enablePreparedTextLayout:false
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {
  TextStyleProp,
  ViewStyleProp,
} from 'react-native/Libraries/StyleSheet/StyleSheet';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Text, View} from 'react-native';

// Which views paint inside their frame, by nativeID. Views that do not are
// left out, as `paintsWithinBounds` is only listed when it is true.
function paintsWithinBounds(root: Fantom.Root): Array<string> {
  const ids: Array<string> = [];
  function visit(node: unknown) {
    if (node == null || typeof node !== 'object') {
      return;
    }
    if (Array.isArray(node)) {
      node.forEach(visit);
      return;
    }
    // $FlowFixMe[incompatible-type] Fantom's JSX nodes are untyped.
    const props: {[key: string]: unknown} = node.props ?? {};
    if (
      props['layoutMetrics-paintsWithinBounds'] === 'true' &&
      typeof props.nativeID === 'string'
    ) {
      ids.push(props.nativeID);
    }
    visit(props.children);
  }
  visit(
    root
      .getRenderedOutput({
        includeLayoutMetrics: true,
        props: ['nativeID', 'layoutMetrics-paintsWithinBounds'],
      })
      .toJSX(),
  );
  return ids.sort();
}

function render(element: React.MixedElement): Fantom.Root {
  const root = Fantom.createRoot({viewportWidth: 200, viewportHeight: 200});
  Fantom.runTask(() => {
    root.render(element);
  });
  return root;
}

const box = {width: 50, height: 50};

describe('LayoutMetrics::paintsWithinBounds', () => {
  it('is true for views whose children are inside them', () => {
    const root = render(
      <View nativeID="parent" style={{width: 100, height: 100}}>
        <View nativeID="child" style={[box, {backgroundColor: 'red'}]} />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['child', 'parent']);
  });

  it('is false for a view with a child laid out outside it', () => {
    const root = render(
      <View nativeID="parent" style={{width: 100, height: 100}}>
        <View
          nativeID="child"
          style={[box, {left: 80, backgroundColor: 'red'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['child']);
  });

  it('is false for a view with an outset box shadow, absorbed by a larger parent', () => {
    const root = render(
      <View nativeID="parent" style={{width: 100, height: 100, padding: 20}}>
        <View
          nativeID="child"
          style={[box, {boxShadow: '0 0 4px black', backgroundColor: 'red'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['parent']);
  });

  it('is true for a view with an inset box shadow', () => {
    const root = render(
      <View
        nativeID="child"
        style={[box, {boxShadow: 'inset 0 0 4px black'}]}
      />,
    );
    expect(paintsWithinBounds(root)).toEqual(['child']);
  });

  it('is false for a view with an outline, and for its parent when it reaches past it', () => {
    const root = render(
      <View nativeID="parent" style={box}>
        <View
          nativeID="child"
          style={[box, {outlineWidth: 2, outlineColor: 'blue'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual([]);
  });

  it('is false for a view with a blur filter', () => {
    const root = render(
      <View nativeID="child" style={[box, {filter: 'blur(2px)'}]} />,
    );
    expect(paintsWithinBounds(root)).toEqual([]);
  });

  it('is true for a view with a color filter', () => {
    const root = render(
      <View nativeID="child" style={[box, {filter: 'grayscale(1)'}]} />,
    );
    expect(paintsWithinBounds(root)).toEqual(['child']);
  });

  it('is false for the parent of a transformed child, but not for the child', () => {
    const root = render(
      <View nativeID="parent" style={{width: 100, height: 100}}>
        <View
          nativeID="child"
          style={[box, {transform: [{scale: 0.5}], backgroundColor: 'red'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['child']);
  });

  it('stops at a view that clips its content', () => {
    const root = render(
      <View
        nativeID="parent"
        style={{width: 100, height: 100, overflow: 'hidden'}}>
        <View
          nativeID="child"
          style={[box, {left: 80, boxShadow: '0 0 4px black'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['parent']);
  });

  it('goes through flattened views', () => {
    const root = render(
      <View nativeID="grandparent" style={{width: 100, height: 100}}>
        <View style={{width: 50, height: 50}}>
          <View
            nativeID="child"
            style={[box, {left: 30, backgroundColor: 'red'}]}
          />
        </View>
      </View>,
    );
    // The child reaches past the flattened view, but not past the grandparent.
    expect(paintsWithinBounds(root)).toEqual(['child', 'grandparent']);
  });

  it('ignores children with display: none', () => {
    const root = render(
      <View nativeID="parent" style={{width: 100, height: 100}}>
        <View
          nativeID="child"
          style={[box, {left: 80, display: 'none', backgroundColor: 'red'}]}
        />
      </View>,
    );
    expect(paintsWithinBounds(root)).toEqual(['parent']);
  });

  it('is updated for ancestors when a child gains a transform or a shadow', () => {
    const root = Fantom.createRoot({viewportWidth: 200, viewportHeight: 200});
    const renderWith = (childStyle: ViewStyleProp) =>
      Fantom.runTask(() => {
        root.render(
          <View nativeID="parent" style={{width: 100, height: 100}}>
            <View
              nativeID="child"
              style={[box, {backgroundColor: 'red'}, childStyle]}
            />
          </View>,
        );
      });

    renderWith({});
    expect(paintsWithinBounds(root)).toEqual(['child', 'parent']);

    renderWith({transform: [{rotate: '10deg'}]});
    expect(paintsWithinBounds(root)).toEqual(['child']);

    renderWith({});
    expect(paintsWithinBounds(root)).toEqual(['child', 'parent']);

    renderWith({left: 60, boxShadow: '0 0 4px black'});
    expect(paintsWithinBounds(root)).toEqual([]);

    renderWith({left: 60});
    expect(paintsWithinBounds(root)).toEqual(['child']);
  });

  describe('Text', () => {
    it('is true for plain text', () => {
      const root = render(
        <View nativeID="parent" style={{width: 200, height: 100}}>
          <Text nativeID="text">Hello</Text>
        </View>,
      );
      expect(paintsWithinBounds(root)).toEqual(['parent', 'text']);
    });

    it('is true for text that clips its content, which it does by default', () => {
      for (const style of [
        {lineHeight: 10},
        {fontStyle: 'italic'},
        {textShadowColor: 'black', textShadowRadius: 2},
      ] as Array<TextStyleProp>) {
        const root = render(
          <View nativeID="parent" style={{width: 200, height: 100}}>
            <Text nativeID="text" style={style}>
              Hello
            </Text>
          </View>,
        );
        expect(paintsWithinBounds(root)).toEqual(['parent', 'text']);
      }
    });

    it('is false for visible text that may paint outside its lines', () => {
      for (const style of [
        {lineHeight: 10},
        {fontStyle: 'italic'},
        {textShadowColor: 'black', textShadowRadius: 2},
      ] as Array<TextStyleProp>) {
        const root = render(
          <View nativeID="parent" style={{width: 200, height: 100}}>
            <Text nativeID="text" style={[{overflow: 'visible'}, style]}>
              Hello
            </Text>
          </View>,
        );
        expect(paintsWithinBounds(root)).toEqual([]);
      }
    });

    it('is false for visible text with a nested fragment that may paint outside its lines', () => {
      const root = render(
        <View nativeID="parent" style={{width: 200, height: 100}}>
          <Text nativeID="text" style={{overflow: 'visible'}}>
            Hello <Text style={{fontStyle: 'italic'}}>world</Text>
          </Text>
        </View>,
      );
      expect(paintsWithinBounds(root)).toEqual([]);
    });

    it('is false for visible text without a prepared text layout', () => {
      // The view then draws the text without clipping it, and cannot tell
      // when the text is larger than the view.
      const root = render(
        <View nativeID="parent" style={{width: 200, height: 100}}>
          <Text nativeID="text" style={{overflow: 'visible'}}>
            Hello
          </Text>
        </View>,
      );
      expect(paintsWithinBounds(root)).toEqual([]);
    });
  });
});
