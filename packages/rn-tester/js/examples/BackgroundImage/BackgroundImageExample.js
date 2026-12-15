/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

'use strict';

import type {RNTesterModuleExample} from '../../types/RNTesterTypes';

import RNTesterText from '../../components/RNTesterText';
import ConicGradientCornerCases from './ConicGradientCornerCases';
import * as React from 'react';
import {Button, StyleSheet, Text, View} from 'react-native';

type ViewStyleProp = NonNullable<React.PropOf<View, 'style'>>;

function BackgroundImageBox({
  style,
  children,
  testID,
}: {
  style?: ViewStyleProp,
  children?: React.Node,
  testID: string,
}) {
  return (
    <View style={[styles.box, style]} testID={testID}>
      {children}
    </View>
  );
}

const styles = StyleSheet.create({
  clip: {
    width: 108,
    height: 66,
    margin: 8,
    backgroundColor: '#4568dc',
    borderRadius: 24,
    borderWidth: 8,
    borderColor: 'rgba(130, 90, 120, 0.35)',
  },
  box: {
    width: 200,
    height: 100,
    justifyContent: 'center',
    alignItems: 'center',
    marginVertical: 10,
  },
  text: {
    color: 'white',
    fontWeight: 'bold',
    textShadowColor: 'black',
    textShadowRadius: 2,
  },
  row: {
    flexDirection: 'row',
    flexWrap: 'wrap',
    justifyContent: 'space-evenly',
  },
  col: {
    alignItems: 'center',
  },
});

function BackgroundClipExample() {
  const [enabled, setEnabled] = React.useState(true);
  const [padding, setPadding] = React.useState(10);
  return (
    <View>
      {['border-box', 'padding-box', 'content-box'].map(box => (
        <View key={box} style={styles.col}>
          <RNTesterText>{box}</RNTesterText>
          <View style={styles.row}>
            {[false, true].map(gradient => (
              <View
                key={String(gradient)}
                style={[
                  styles.clip,
                  {
                    padding,
                    backgroundClip: enabled ? box : undefined,
                    backgroundImage: gradient
                      ? 'linear-gradient(to right, #038080, #81e6c5)'
                      : undefined,
                  },
                ]}
              />
            ))}
          </View>
        </View>
      ))}
      <View style={styles.col}>
        <RNTesterText>Two images and a background color</RNTesterText>
        <View
          style={[
            styles.clip,
            {
              width: 232,
              padding,
              backgroundClip: enabled ? 'content-box, padding-box' : undefined,
              backgroundImage:
                'linear-gradient(to right, #038080, #81e6c5), linear-gradient(to right, #ffb340, transparent)',
            },
          ]}
        />
      </View>
      <Button
        title={enabled ? 'Clear clips' : 'Apply clips'}
        onPress={() => setEnabled(!enabled)}
      />
      <Button
        title="Change padding"
        onPress={() => setPadding(padding === 10 ? 18 : 10)}
      />
    </View>
  );
}

exports.title = 'BackgroundImage';
exports.category = 'UI';
exports.description = 'Examples of background gradients applied to views.';
exports.examples = [
  {
    title: 'Background clip',
    name: 'background-clip',
    description:
      'Compare the painting area of a color and a gradient under a translucent border.',
    render: () => <BackgroundClipExample />,
  },
  {
    title: 'Conic Gradient Corner Cases',
    name: 'conic-corner-cases',
    description:
      'Compare geometry, positions, stops, tiling, and updates in string and object syntax.',
    render: () => <ConicGradientCornerCases />,
  },
  {
    title: 'Basic Linear Gradient',
    description: 'A simple linear gradient from top to bottom.',
    name: 'basic',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            backgroundImage: 'linear-gradient(#e66465, #9198e5)',
          }}
          testID="background-image-basic">
          <Text style={styles.text}>Basic</Text>
        </BackgroundImageBox>
      );
    },
  },
  {
    title: 'Linear Gradient with Angle',
    name: 'angle',
    render(): React.Node {
      return (
        <View style={styles.row}>
          <View style={styles.col}>
            <RNTesterText>45deg</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'linear-gradient(45deg, #ff6b6b, #4ecdc4)',
              }}
              testID="background-image-angle-1"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>90deg</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'linear-gradient(90deg, #a8edea, #fed6e3)',
              }}
              testID="background-image-angle-2"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>180deg</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'linear-gradient(180deg, #ffecd2, #fcb69f)',
              }}
              testID="background-image-angle-3"
            />
          </View>
        </View>
      );
    },
  },
  {
    title: 'Linear Gradient with Multiple Colors',
    name: 'multiple-colors',
    render(): React.Node {
      return (
        <View style={styles.row}>
          <View style={styles.col}>
            <RNTesterText>3 colors</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage:
                  'linear-gradient(to right, #ff6b6b, #4ecdc4, #45b7d1)',
              }}
              testID="background-image-multiple-colors-1"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>4 colors</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage:
                  'linear-gradient(to bottom, #667eea, #764ba2, #f093fb, #f5576c)',
              }}
              testID="background-image-multiple-colors-2"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>Rainbow</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage:
                  'linear-gradient(to right, red, orange, yellow, green, blue, indigo, violet)',
              }}
              testID="background-image-multiple-colors-3"
            />
          </View>
        </View>
      );
    },
  },
  {
    title: 'Radial Gradient',
    name: 'radial',
    render(): React.Node {
      return (
        <View style={styles.row}>
          <View style={styles.col}>
            <RNTesterText>Circle</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #ff6b6b, #4ecdc4)',
              }}
              testID="background-image-radial-1"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>Ellipse</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(ellipse, #a8edea, #fed6e3)',
              }}
              testID="background-image-radial-2"
            />
          </View>
        </View>
      );
    },
  },
  {
    title: 'Conic Gradient',
    description:
      'Conic gradients rotate color stops clockwise around a configurable center.',
    name: 'conic',
    render(): React.Node {
      return (
        <View>
          <View style={styles.row}>
            <View style={styles.col}>
              <Text>Quadrants</Text>
              <BackgroundImageBox
                style={{
                  backgroundImage:
                    'conic-gradient(from 0deg, #ff6b6b 0deg 90deg, #4ecdc4 90deg 180deg, #45b7d1 180deg 270deg, #f9ca24 270deg 360deg)',
                }}
                testID="background-image-conic-quadrants"
              />
            </View>
            <View style={styles.col}>
              <Text>Rotated and off-center</Text>
              <BackgroundImageBox
                style={{
                  backgroundImage:
                    'conic-gradient(from 45deg at 30% 70%, #ff6b6b, #4ecdc4, #ff6b6b)',
                }}
                testID="background-image-conic-position"
              />
            </View>
          </View>
        </View>
      );
    },
  },
  {
    title: 'Gradient with Background Repeat',
    name: 'repeat',
    render(): React.Node {
      return (
        <View>
          <View style={styles.row}>
            <View style={styles.col}>
              <RNTesterText>repeat</RNTesterText>
              <BackgroundImageBox
                style={{
                  width: 200,
                  height: 200,
                  backgroundImage:
                    'linear-gradient(45deg, #ff6b6b 25%, transparent 25%), linear-gradient(-45deg, #4ecdc4 25%, transparent 25%)',
                  backgroundRepeat: 'repeat',
                  backgroundSize: '20px 20px',
                }}
                testID="background-image-repeat-1"
              />
            </View>
            <View style={styles.col}>
              <RNTesterText>space</RNTesterText>
              <BackgroundImageBox
                style={{
                  width: 200,
                  height: 200,
                  backgroundImage: 'linear-gradient(45deg, #ff6b6b, #4ecdc4)',
                  backgroundRepeat: 'space',
                  backgroundSize: '50px 50px',
                }}
                testID="background-image-repeat-2"
              />
            </View>
          </View>
          <View style={styles.row}>
            <View style={styles.col}>
              <RNTesterText>round</RNTesterText>
              <BackgroundImageBox
                style={{
                  width: 200,
                  height: 200,
                  backgroundImage: 'linear-gradient(90deg, #a8edea, #fed6e3)',
                  backgroundRepeat: 'round',
                  backgroundSize: '60px 60px',
                }}
                testID="background-image-repeat-3"
              />
            </View>
            <View style={styles.col}>
              <RNTesterText>no-repeat</RNTesterText>
              <BackgroundImageBox
                style={{
                  width: 200,
                  height: 200,
                  backgroundImage: 'radial-gradient(circle, #ffecd2, #fcb69f)',
                  backgroundRepeat: 'no-repeat',
                  backgroundSize: '100px 100px',
                  backgroundColor: 'purple',
                }}
                testID="background-image-repeat-4"
              />
            </View>
          </View>
        </View>
      );
    },
  },
  {
    title: 'Gradient with Background Position',
    name: 'position',
    render(): React.Node {
      return (
        <View style={styles.row}>
          <View style={styles.col}>
            <RNTesterText>center</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #ff6b6b, #4ecdc4)',
                backgroundRepeat: 'no-repeat',
                backgroundPosition: 'center',
                backgroundSize: '50px 50px',
                borderWidth: 1,
              }}
              testID="background-image-position-1"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>25% 75%</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #a8edea, #fed6e3)',
                backgroundRepeat: 'no-repeat',
                backgroundPosition: '25% 75%',
                borderWidth: 1,
                backgroundSize: '50px 50px',
              }}
              testID="background-image-position-2"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>right bottom</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #ffecd2, #fcb69f)',
                backgroundRepeat: 'no-repeat',
                backgroundPosition: 'right bottom',
                borderWidth: 1,
                backgroundSize: '50px 50px',
              }}
              testID="background-image-position-3"
            />
          </View>
        </View>
      );
    },
  },
  {
    title: 'Multiple Gradients',
    name: 'multiple',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            width: 300,
            height: 300,
            backgroundColor: '#101010',

            backgroundImage: `
              radial-gradient(circle at 30% 30%, rgba(255, 100, 150, 0.4), transparent 60%),
              radial-gradient(circle at 70% 60%, rgba(100, 200, 255, 0.3), transparent 50%),
              linear-gradient(to right, rgba(255,255,255,0.05) 1px, transparent 1px),
              linear-gradient(to bottom, rgba(255,255,255,0.05) 1px, transparent 1px),
              linear-gradient(135deg, rgba(255,255,255,0.02) 25%, transparent 25%),
              linear-gradient(225deg, rgba(255,255,255,0.02) 25%, transparent 25%);
            `,
            backgroundRepeat:
              'no-repeat, no-repeat, repeat, repeat, repeat, repeat',
            backgroundSize: `
              500px 500px,
              400px 400px,
              50px 50px,
              50px 50px,
              100px 100px,
              100px 100px`,
            backgroundPosition: `
              top left,
              bottom right,
              0 0,
              0 0,
              0 0,
              50px 50px`,
          }}
          testID="background-image-multiple"
        />
      );
    },
  },
  {
    title: 'Gradient with Borders',
    name: 'borders',
    render(): React.Node {
      return (
        <View style={styles.row}>
          <View style={styles.col}>
            <RNTesterText>borderRadius</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'linear-gradient(45deg, #667eea, #764ba2)',
                borderRadius: 20,
              }}
              testID="background-image-borders-1"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>borderWidth + borderColor</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #f093fb, #f5576c)',
                borderWidth: 10,
                borderColor: 'red',
              }}
              testID="background-image-borders-2"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>non uniform borderRadius</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #f093fb, #f5576c)',
                borderTopLeftRadius: 10,
                borderTopRightRadius: 20,
                borderBottomLeftRadius: 30,
                borderBottomRightRadius: 40,
              }}
              testID="background-image-borders-3"
            />
          </View>
          <View style={styles.col}>
            <RNTesterText>non uniform borderWidth</RNTesterText>
            <BackgroundImageBox
              style={{
                backgroundImage: 'radial-gradient(circle, #f093fb, #f5576c)',
                borderTopWidth: 10,
                borderTopColor: 'red',
                borderBottomWidth: 20,
                borderBottomColor: 'blue',
              }}
              testID="background-image-borders-4"
            />
          </View>
        </View>
      );
    },
  },
  {
    title: 'Object syntax',
    name: 'object-syntax',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            backgroundImage: [
              {
                type: 'linear-gradient',
                direction: 'to bottom',
                colorStops: [
                  {color: 'purple', positions: ['0%']},
                  {color: 'orange', positions: ['100%']},
                ],
              },
            ],
            backgroundRepeat: [
              {
                x: 'no-repeat',
                y: 'no-repeat',
              },
            ],
            backgroundPosition: [
              {
                top: '50%',
                left: '50%',
              },
            ],
            backgroundSize: [
              {
                x: '100%',
                y: '100%',
              },
              {
                x: 50,
                y: 50,
              },
            ],
          }}
          testID="background-image-object"
        />
      );
    },
  },
  {
    title: 'URL Image',
    name: 'url-image',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            width: 200,
            height: 200,
            backgroundImage: 'url(https://reactnative.dev/img/tiny_logo.png)',
            backgroundRepeat: 'no-repeat',
          }}
          testID="background-image-url"
        />
      );
    },
  },
  {
    title: 'URL Image from local file',
    name: 'local-image',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            width: 200,
            height: 200,
            backgroundImage: [
              {
                type: 'url',
                uri: require('../../assets/bunny.png'),
              },
            ],
            backgroundSize: [{x: 200, y: 200}],
            backgroundRepeat: 'no-repeat',
          }}
          testID="background-image-local"
        />
      );
    },
  },
  {
    title: 'URL Image from local file at its natural size',
    name: 'local-image-natural-size',
    description:
      'A @3x asset draws at its size in points (33x33), not at its pixel size (99x99).',
    render(): React.Node {
      return (
        <BackgroundImageBox
          style={{
            width: 99,
            height: 99,
            backgroundImage: [
              {
                type: 'url',
                uri: require('../../assets/flux.png'),
              },
            ],
            backgroundRepeat: 'no-repeat',
          }}
          testID="background-image-local-natural-size"
        />
      );
    },
  },
] as Array<RNTesterModuleExample>;
