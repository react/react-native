/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {TextLayoutLine} from '../../Types/CoreEventTypes';
import type {HostInstance} from 'react-native';
import type {
  AccessibilityProps,
  TextInstance,
  TextLayoutEvent,
} from 'react-native';

import accessibilityPropsSuite, {
  rolePropSuite,
} from '../../../src/private/__tests__/utilities/accessibilityPropsSuite';
import {testIDPropSuite} from '../../../src/private/__tests__/utilities/commonPropsSuite';
import ensureInstance from '../../../src/private/__tests__/utilities/ensureInstance';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, useEffect, useLayoutEffect, useRef, useState} from 'react';
import {Text, View} from 'react-native';

const TEST_TEXT = 'the text';

describe('<Text>', () => {
  describe('props', () => {
    describe('empty props', () => {
      it('renders an empty element when there are no props', () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput().toJSX()).toEqual(
          <rn-paragraph
            allowFontScaling="true"
            ellipsizeMode="tail"
            fontSize="NaN"
            fontSizeMultiplier="NaN"
            foregroundColor="rgba(0, 0, 0, 0)"
            overflow="hidden">
            {TEST_TEXT}
          </rn-paragraph>,
        );
      });
    });

    describe('overflow', () => {
      it('preserves an explicit visible overflow style', () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text style={{overflow: 'visible'}}>{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['overflow']}).toJSX()).toEqual(
          <rn-paragraph>{TEST_TEXT}</rn-paragraph>,
        );
      });
    });

    describe('fontVariationSettings', () => {
      it('serializes object settings', () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <Text style={{fontVariationSettings: {wght: 552.5, opsz: 17.25}}}>
              {TEST_TEXT}
            </Text>,
          );
        });

        expect(
          root.getRenderedOutput({props: ['fontVariationSettings']}).toJSX(),
        ).toEqual(
          <rn-paragraph fontVariationSettings="'opsz' 17.25, 'wght' 552.5">
            {TEST_TEXT}
          </rn-paragraph>,
        );
      });

      it('serializes an empty object as an explicit clear', () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <Text style={{fontVariationSettings: {}}}>{TEST_TEXT}</Text>,
          );
        });

        expect(
          root.getRenderedOutput({props: ['fontVariationSettings']}).toJSX(),
        ).toEqual(
          <rn-paragraph fontVariationSettings="">{TEST_TEXT}</rn-paragraph>,
        );
      });
    });

    describe('adjustsFontSizeToFit', () => {
      it(`can be set to "true"`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text adjustsFontSizeToFit={true}>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['adjustsFontSizeToFit']}).toJSX(),
        ).toEqual(
          <rn-paragraph adjustsFontSizeToFit="true">{TEST_TEXT}</rn-paragraph>,
        );
      });

      it(`has 'false' as default`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['adjustsFontSizeToFit']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });
    });

    describe('allowFontScaling', () => {
      ([true, false] as const).forEach(propVal => {
        it(`can be set to "${propVal.toString()}"`, () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(<Text allowFontScaling={propVal}>{TEST_TEXT}</Text>);
          });

          expect(
            root.getRenderedOutput({props: ['allowFontScaling']}).toJSX(),
          ).toEqual(
            <rn-paragraph allowFontScaling={propVal.toString()}>
              {TEST_TEXT}
            </rn-paragraph>,
          );
        });
      });

      it(`has 'true' as default`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['allowFontScaling']}).toJSX(),
        ).toEqual(
          <rn-paragraph allowFontScaling={'true'}>{TEST_TEXT}</rn-paragraph>,
        );
      });
    });

    describe('dataDetectorType', () => {
      (['all', 'email', 'link', 'phoneNumber'] as const).forEach(propVal => {
        it(`can be set to "${propVal}"`, () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(<Text dataDetectorType={propVal}>{TEST_TEXT}</Text>);
          });

          expect(
            root.getRenderedOutput({props: ['dataDetectorType']}).toJSX(),
          ).toEqual(
            <rn-paragraph dataDetectorType={propVal}>{TEST_TEXT}</rn-paragraph>,
          );
        });
      });

      it(`can be set to "none"`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text dataDetectorType="none">{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['dataDetectorType']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });

      it(`has "none" as default`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['dataDetectorType']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });
    });

    describe('ellipsizeMode', () => {
      it(`has 'tail' as default on JS side`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['ellipsizeMode']}).toJSX(),
        ).toEqual(
          <rn-paragraph ellipsizeMode="tail">{TEST_TEXT}</rn-paragraph>,
        );
      });

      it(`has 'clip' as default on C++ side`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text ellipsizeMode="clip">{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['ellipsizeMode']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });

      (['head', 'middle', 'tail'] as const).forEach(propVal => {
        it(`can be set to "${propVal}"`, () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(<Text ellipsizeMode={propVal}>{TEST_TEXT}</Text>);
          });

          expect(
            root.getRenderedOutput({props: ['ellipsizeMode']}).toJSX(),
          ).toEqual(
            <rn-paragraph ellipsizeMode={propVal}>{TEST_TEXT}</rn-paragraph>,
          );
        });
      });
    });

    describe('id and nativeID', () => {
      it(`has 'id' propagated correctly`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text id="alpha">{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['nativeID']}).toJSX()).toEqual(
          <rn-paragraph nativeID={'alpha'}>{TEST_TEXT}</rn-paragraph>,
        );
      });

      it(`has 'nativeID' propagated correctly`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text nativeID="alpha">{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['nativeID']}).toJSX()).toEqual(
          <rn-paragraph nativeID={'alpha'}>{TEST_TEXT}</rn-paragraph>,
        );
      });
      it(`has a precedence of 'id' over 'nativeID'`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <Text id="alpha" nativeID="gamma">
              {TEST_TEXT}
            </Text>,
          );
        });

        expect(
          root.getRenderedOutput({props: ['id', 'nativeID']}).toJSX(),
        ).toEqual(<rn-paragraph nativeID={'alpha'}>{TEST_TEXT}</rn-paragraph>);
      });
    });

    describe('maxFontSizeMultiplier', () => {
      it(`propagates valid numbers correctly`, () => {
        const root = Fantom.createRoot();

        [-1, 0, 1, 3, 1000].forEach(val => {
          Fantom.runTask(() => {
            root.render(<Text maxFontSizeMultiplier={val}>{TEST_TEXT}</Text>);
          });

          expect(
            root.getRenderedOutput({props: ['maxFontSizeMultiplier']}).toJSX(),
          ).toEqual(
            <rn-paragraph maxFontSizeMultiplier={val.toString()}>
              {TEST_TEXT}
            </rn-paragraph>,
          );
        });
      });
    });

    describe('numberOfLines', () => {
      afterEach(() => jest.restoreAllMocks());

      it(`doesn't allow negative numbers`, () => {
        jest.spyOn(console, 'error').mockImplementation(() => {});

        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text numberOfLines={-1}>{TEST_TEXT}</Text>);
        });

        expect(
          // NB. "numberOfLines" is mapped to "maximumNumberOfLines" in C++
          root.getRenderedOutput({props: ['maximumNumberOfLines']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });

      it(`has 0 as defult`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text numberOfLines={0}>{TEST_TEXT}</Text>);
        });

        expect(
          root.getRenderedOutput({props: ['maximumNumberOfLines']}).toJSX(),
        ).toEqual(<rn-paragraph>{TEST_TEXT}</rn-paragraph>);
      });

      it(`propagates valid numbers correctly`, () => {
        const root = Fantom.createRoot();

        [3, 1000].forEach(val => {
          Fantom.runTask(() => {
            root.render(<Text numberOfLines={val}>{TEST_TEXT}</Text>);
          });

          expect(
            root.getRenderedOutput({props: ['maximumNumberOfLines']}).toJSX(),
          ).toEqual(
            <rn-paragraph maximumNumberOfLines={val.toString()}>
              {TEST_TEXT}
            </rn-paragraph>,
          );
        });
      });
    });

    describe('selectable', () => {
      it(`can be set to "true"`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text selectable={true}>{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['selectable']}).toJSX()).toEqual(
          <rn-selectableParagraph selectable={'true'}>
            {TEST_TEXT}
          </rn-selectableParagraph>,
        );
      });

      it(`has 'false' as default`, () => {
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<Text>{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['selectable']}).toJSX()).toEqual(
          <rn-paragraph>{TEST_TEXT}</rn-paragraph>,
        );

        Fantom.runTask(() => {
          root.render(<Text selectable={false}>{TEST_TEXT}</Text>);
        });

        expect(root.getRenderedOutput({props: ['selectable']}).toJSX()).toEqual(
          <rn-paragraph>{TEST_TEXT}</rn-paragraph>,
        );
      });
    });

    describe('style', () => {
      describe('textDecorationStyle', () => {
        it('propagates each style to mounting layer', () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'solid',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="solid">
              {TEST_TEXT}
            </rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'double',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="double">
              {TEST_TEXT}
            </rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'dotted',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="dotted">
              {TEST_TEXT}
            </rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'dashed',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="dashed">
              {TEST_TEXT}
            </rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'wavy',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="wavy">
              {TEST_TEXT}
            </rn-paragraph>,
          );
        });

        it('works with multi-line wrapped text', () => {
          const root = Fantom.createRoot({viewportWidth: 100});

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'underline',
                  textDecorationStyle: 'wavy',
                }}>
                This is a long text that should wrap across multiple lines to
                verify decoration continuity
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="underline"
              textDecorationStyle="wavy">
              This is a long text that should wrap across multiple lines to
              verify decoration continuity
            </rn-paragraph>,
          );
        });

        it('works with line-through', () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(
              <Text
                style={{
                  textDecorationLine: 'line-through',
                  textDecorationStyle: 'wavy',
                }}>
                {TEST_TEXT}
              </Text>,
            );
          });

          expect(
            root
              .getRenderedOutput({
                props: ['textDecorationLineType', 'textDecorationStyle'],
              })
              .toJSX(),
          ).toEqual(
            <rn-paragraph
              textDecorationLineType="strikethrough"
              textDecorationStyle="wavy">
              {TEST_TEXT}
            </rn-paragraph>,
          );
        });
      });

      describe('writingDirection', () => {
        it('propagates to mounting layer', () => {
          const root = Fantom.createRoot();

          Fantom.runTask(() => {
            root.render(
              <Text style={{writingDirection: 'rtl'}}>{TEST_TEXT}</Text>,
            );
          });

          expect(
            root.getRenderedOutput({props: ['writingDirection']}).toJSX(),
          ).toEqual(
            <rn-paragraph writingDirection="rtl">{TEST_TEXT}</rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text style={{writingDirection: 'ltr'}}>{TEST_TEXT}</Text>,
            );
          });

          expect(
            root.getRenderedOutput({props: ['writingDirection']}).toJSX(),
          ).toEqual(
            <rn-paragraph writingDirection="ltr">{TEST_TEXT}</rn-paragraph>,
          );

          Fantom.runTask(() => {
            root.render(
              <Text style={{writingDirection: 'auto'}}>{TEST_TEXT}</Text>,
            );
          });

          expect(
            root.getRenderedOutput({props: ['writingDirection']}).toJSX(),
          ).toEqual(
            <rn-paragraph writingDirection="auto">{TEST_TEXT}</rn-paragraph>,
          );
        });
      });
    });

    describe('accessibilityState', () => {
      it('does not mutate the prop when disabled overrides it', () => {
        const accessibilityState: AccessibilityProps['accessibilityState'] = {
          disabled: false,
        };
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <Text disabled accessibilityState={accessibilityState}>
              {TEST_TEXT}
            </Text>,
          );
        });

        expect(accessibilityState).toEqual({disabled: false});
        expect(
          root.getRenderedOutput({props: ['accessibilityState']}).toJSX(),
        ).toEqual(
          <rn-paragraph accessibilityState="{disabled:true,selected:null,checked:None,busy:false,expanded:null}">
            {TEST_TEXT}
          </rn-paragraph>,
        );
      });
    });

    describe('aria-hidden', () => {
      it('is is passed as importantForAccessibility', () => {
        const root = Fantom.createRoot();
        Fantom.runTask(() => {
          root.render(<Text aria-hidden={true} />);
        });
        expect(
          root
            .getRenderedOutput({props: ['importantForAccessibility']})
            .toJSX(),
        ).toEqual(
          <rn-paragraph importantForAccessibility="no-hide-descendants" />,
        );
      });
    });

    describe('aria-live', () => {
      it('is mapped to accessibilityLiveRegion', () => {
        const root = Fantom.createRoot();
        Fantom.runTask(() => {
          root.render(<Text aria-live="polite">{TEST_TEXT}</Text>);
        });
        expect(
          root.getRenderedOutput({props: ['accessibilityLiveRegion']}).toJSX(),
        ).toEqual(
          <rn-paragraph accessibilityLiveRegion="polite">
            {TEST_TEXT}
          </rn-paragraph>,
        );
      });
    });
  });

  describe('onTextLayout', () => {
    it('reports each line where it is drawn', () => {
      const lines: Array<{
        text: string,
        x: number,
        width: number,
        capHeight: number,
        xHeight: number,
        height: number,
        ascender: number,
        descender: number,
      }> = [];
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <Text
            onTextLayout={event => {
              for (const line of event.nativeEvent.lines) {
                lines.push({
                  text: line.text,
                  x: line.x,
                  width: line.width,
                  capHeight: line.capHeight,
                  xHeight: line.xHeight,
                  height: line.height,
                  ascender: line.ascender,
                  descender: line.descender,
                });
              }
            }}
            style={{width: 200, textAlign: 'center'}}>
            {TEST_TEXT}
          </Text>,
        );
      });
      Fantom.flushAllNativeEvents();

      expect(lines).toHaveLength(1);
      expect(lines[0].text).toBe(TEST_TEXT);
      expect(lines[0].width).toBeGreaterThan(0);
      expect(lines[0].width).toBeLessThan(200);
      expect(lines[0].x).toBeCloseTo((200 - lines[0].width) / 2);
      expect(lines[0].xHeight).toBeGreaterThan(0);
      expect(lines[0].capHeight).toBeGreaterThan(lines[0].xHeight);
      expect(lines[0].ascender).toBeGreaterThan(lines[0].capHeight);
      expect(lines[0].ascender + lines[0].descender).toBeCloseTo(
        lines[0].height,
      );
    });

    it('draws the lines it reports when only `numberOfLines` changes', () => {
      const LONG_TEXT = 'the text that is long enough to wrap onto more lines';
      const renderText = (
        root: ReturnType<typeof Fantom.createRoot>,
        numberOfLines: number,
      ): ReadonlyArray<string> => {
        let reportedLines: ReadonlyArray<string> = [];
        Fantom.runTask(() => {
          root.render(
            <Text
              numberOfLines={numberOfLines}
              onTextLayout={event => {
                reportedLines = event.nativeEvent.lines.map(line => line.text);
              }}
              style={{width: 100, height: 60}}>
              {LONG_TEXT}
            </Text>,
          );
        });
        Fantom.flushAllNativeEvents();
        return reportedLines;
      };

      const changedRoot = Fantom.createRoot();
      expect(renderText(changedRoot, 2)).toHaveLength(2);
      const twoLines = changedRoot.takeScreenshot();
      expect(renderText(changedRoot, 1)).toHaveLength(1);
      const oneLineRoot = Fantom.createRoot();
      renderText(oneLineRoot, 1);

      expect(twoLines.isEqual(oneLineRoot.takeScreenshot())).toBe(false);
      expect(
        changedRoot.takeScreenshot().isEqual(oneLineRoot.takeScreenshot()),
      ).toBe(true);
    });

    it('draws the lines it reports for a selectable text', () => {
      const renderText = (
        root: ReturnType<typeof Fantom.createRoot>,
        selectable: boolean,
      ): ReadonlyArray<string> => {
        let reportedLines: ReadonlyArray<string> = [];
        Fantom.runTask(() => {
          root.render(
            <Text
              onTextLayout={event => {
                reportedLines = event.nativeEvent.lines.map(line => line.text);
              }}
              selectable={selectable}
              style={{width: 100}}>
              {TEST_TEXT}
            </Text>,
          );
        });
        Fantom.flushAllNativeEvents();
        return reportedLines;
      };

      const selectableRoot = Fantom.createRoot();
      expect(renderText(selectableRoot, true)).toEqual([TEST_TEXT]);
      const plainRoot = Fantom.createRoot();
      renderText(plainRoot, false);
      const emptyRoot = Fantom.createRoot();
      Fantom.runTask(() => {
        emptyRoot.render(<Text style={{width: 100}} />);
      });

      expect(
        selectableRoot.takeScreenshot().isEqual(plainRoot.takeScreenshot()),
      ).toBe(true);
      expect(
        selectableRoot.takeScreenshot().isEqual(emptyRoot.takeScreenshot()),
      ).toBe(false);
    });

    it('ends a cut last line with an ellipsis (plain text only)', () => {
      const LONG_TEXT =
        'The quick brown fox jumps over the lazy dog again and again';
      const linesByText: {[name: string]: ReadonlyArray<string>} = {};
      let blankLineLines: TextLayoutEvent['nativeEvent']['lines'] = [];
      const reportLines =
        (name: string) =>
        (event: TextLayoutEvent): void => {
          linesByText[name] = event.nativeEvent.lines.map(line => line.text);
          if (name === 'blankLine') {
            blankLineLines = event.nativeEvent.lines;
          }
        };

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: 100}}>
            <Text numberOfLines={2} onTextLayout={reportLines('cut')}>
              {LONG_TEXT}
            </Text>
            <Text numberOfLines={2} onTextLayout={reportLines('fitting')}>
              The quick fox
            </Text>
            <Text numberOfLines={2} onTextLayout={reportLines('inlineView')}>
              {'The quick brown '}
              <View style={{width: 10, height: 10}} />
              {' fox jumps over the lazy dog again and again'}
            </Text>
            <Text numberOfLines={1} onTextLayout={reportLines('emoji')}>
              {'\u{1F600}\u{1F600}\u{1F600} and more text after them'}
            </Text>
            <Text numberOfLines={2} onTextLayout={reportLines('blankLine')}>
              {'Title\n\nMore details'}
            </Text>
            <Text numberOfLines={2} onTextLayout={reportLines('fittingLines')}>
              {'Title\nMore'}
            </Text>
            <Text
              numberOfLines={2}
              onTextLayout={reportLines('trailingSpaces')}>
              {`Title\nMore${' '.repeat(100)}\n`}
            </Text>
            <Text numberOfLines={1} onTextLayout={reportLines('clippedView')}>
              {'Title\n'}
              <View style={{width: 10, height: 10}} />
            </Text>
          </View>,
        );
      });
      Fantom.flushAllNativeEvents();

      expect(linesByText.cut).toHaveLength(2);
      expect(linesByText.cut[1].endsWith('\u2026')).toBe(true);
      expect(linesByText.fitting).toEqual(['The quick fox']);
      // With an inline view or shaped emoji on the last line, the cut stays without an ellipsis.
      expect(linesByText.inlineView).toHaveLength(2);
      expect(linesByText.inlineView[1].endsWith('\u2026')).toBe(false);
      expect(linesByText.emoji).toHaveLength(1);
      expect(linesByText.emoji[0].endsWith('\u2026')).toBe(false);
      // A blank line cut by a hard break still marks the cut.
      expect(linesByText.blankLine).toEqual(['Title', '\u2026']);
      // The ellipsis on a blank line has the metrics of its font, like the line above.
      expect(blankLineLines[1].capHeight).toBeCloseTo(
        blankLineLines[0].capHeight,
      );
      expect(blankLineLines[1].xHeight).toBeCloseTo(blankLineLines[0].xHeight);
      expect(blankLineLines[1].xHeight).toBeGreaterThan(0);
      expect(linesByText.fittingLines).toEqual(['Title', 'More']);
      // Spaces wrapped before a final line break cut no text.
      expect(linesByText.trailingSpaces).toEqual(['Title', 'More']);
      // An inline view on a line that was cut away does not stop the ellipsis.
      expect(linesByText.clippedView).toEqual(['Title\u2026']);
    });

    it('draws the ellipsis after a cut emoji in a font that has it', () => {
      const renderText = (
        root: ReturnType<typeof Fantom.createRoot>,
        text: string,
        numberOfLines: number,
      ): ReadonlyArray<string> => {
        let reportedLines: ReadonlyArray<string> = [];
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 200, alignItems: 'flex-start'}}>
              <Text
                numberOfLines={numberOfLines}
                onTextLayout={event => {
                  reportedLines = event.nativeEvent.lines.map(
                    line => line.text,
                  );
                }}>
                {text}
              </Text>
            </View>,
          );
        });
        Fantom.flushAllNativeEvents();
        return reportedLines;
      };

      const cutRoot = Fantom.createRoot();
      const [cutLine] = renderText(
        cutRoot,
        'Nice \u{1F600}\nmore words after the line break',
        1,
      );
      const typedRoot = Fantom.createRoot();
      renderText(typedRoot, 'Nice \u{1F600}\u2026', 1);

      expect(cutLine).toBe('Nice \u{1F600}\u2026');
      expect(cutRoot.takeScreenshot().isEqual(typedRoot.takeScreenshot())).toBe(
        true,
      );
    });

    it('reports the same lines for a cut text that shrinks to fit', () => {
      const LONG_TEXT =
        'The quick brown fox jumps over the lazy dog again and again';
      const cases = Array.from({length: 61}, (_, i) => ({
        numberOfLines: 1 + (i % 2),
        width: 80 + i,
        stretchedLines: [] as Array<string>,
        shrunkLines: [] as Array<string>,
      }));
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <>
            {cases.map(testCase => (
              <React.Fragment key={testCase.width}>
                <View style={{width: testCase.width}}>
                  <Text
                    numberOfLines={testCase.numberOfLines}
                    onTextLayout={event => {
                      testCase.stretchedLines = event.nativeEvent.lines.map(
                        line => line.text,
                      );
                    }}>
                    {LONG_TEXT}
                  </Text>
                </View>
                <View style={{width: testCase.width, alignItems: 'flex-start'}}>
                  <Text
                    numberOfLines={testCase.numberOfLines}
                    onTextLayout={event => {
                      testCase.shrunkLines = event.nativeEvent.lines.map(
                        line => line.text,
                      );
                    }}>
                    {LONG_TEXT}
                  </Text>
                </View>
              </React.Fragment>
            ))}
          </>,
        );
      });
      Fantom.flushAllNativeEvents();

      for (const {numberOfLines, stretchedLines, shrunkLines} of cases) {
        expect(stretchedLines).toHaveLength(numberOfLines);
        expect(stretchedLines[numberOfLines - 1].endsWith('\u2026')).toBe(true);
        expect(shrunkLines).toEqual(stretchedLines);
      }
    });
  });

  describe('ref', () => {
    it('is a element node', () => {
      const elementRef = createRef<HostInstance>();

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<Text ref={elementRef}>{TEST_TEXT}</Text>);
      });

      const element = nullthrows(elementRef.current);
      expect(element.tagName).toBe('RN:Paragraph');
    });

    it('has a single text child node when not nested', () => {
      const elementRef = createRef<HostInstance>();

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<Text ref={elementRef}>{TEST_TEXT}</Text>);
      });

      const element = nullthrows(elementRef.current);
      expect(element.childNodes.length).toBe(1);

      const textChild = ensureInstance(element.childNodes[0], globalThis.Text);
      expect(textChild.textContent).toBe(TEST_TEXT);
    });

    it('has text and element child nodes when nested', () => {
      const elementRef = createRef<HostInstance>();

      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <Text ref={elementRef}>
            Some text <Text style={{fontWeight: 'bold'}}>also in bold</Text>
          </Text>,
        );
      });

      const element = nullthrows(elementRef.current);
      expect(element.childNodes.length).toBe(2);

      const firstChild = ensureInstance(element.childNodes[0], globalThis.Text);
      expect(firstChild.textContent).toBe('Some text ');

      const secondChild = ensureInstance(element.childNodes[1], Element);
      expect(secondChild.tagName).toBe('RN:Text');
      expect(secondChild.childNodes.length).toBe(1);

      const secondChildText = ensureInstance(
        secondChild.childNodes[0],
        globalThis.Text,
      );
      expect(secondChildText.textContent).toBe('also in bold');
    });
  });

  describe('getTextLayout', () => {
    const LONG_TEXT =
      'The quick brown fox jumps over the lazy dog again and again';
    const ignoreTextLayout = () => {};

    function readLines(instance: ?TextInstance): ReadonlyArray<TextLayoutLine> {
      return nullthrows(nullthrows(instance).getTextLayout?.()).lines;
    }

    it('returns the lines `onTextLayout` reports, already in the layout effect of the commit', () => {
      let linesFromEvent: ?ReadonlyArray<TextLayoutLine> = null;
      let layoutInLayoutEffect: ?{...} = null;
      let linesInLayoutEffect: ?ReadonlyArray<TextLayoutLine> = null;
      let linesInEffect: ?ReadonlyArray<TextLayoutLine> = null;
      let eventBeforeLayoutEffect = false;
      component TextWithLines() {
        const textRef = useRef<?TextInstance>(null);
        useLayoutEffect(() => {
          eventBeforeLayoutEffect = linesFromEvent != null;
          layoutInLayoutEffect = nullthrows(textRef.current).getTextLayout?.();
          linesInLayoutEffect = readLines(textRef.current);
        });
        useEffect(() => {
          linesInEffect = readLines(textRef.current);
        });
        return (
          <View style={{width: 100}}>
            <Text
              onTextLayout={event => {
                linesFromEvent = event.nativeEvent.lines;
              }}
              ref={textRef}>
              {LONG_TEXT}
            </Text>
          </View>
        );
      }

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<TextWithLines />);
      });
      Fantom.flushAllNativeEvents();

      expect(eventBeforeLayoutEffect).toBe(false);
      expect(nullthrows(linesInLayoutEffect).length).toBeGreaterThan(1);
      expect(linesInLayoutEffect).toEqual(linesFromEvent);
      expect(linesInEffect).toEqual(linesFromEvent);
      expect(Object.keys(nullthrows(layoutInLayoutEffect))).toEqual(['lines']);
      const [firstLine] = nullthrows(linesInLayoutEffect);
      expect(Object.keys(firstLine).sort()).toEqual([
        'ascender',
        'capHeight',
        'descender',
        'height',
        'text',
        'width',
        'x',
        'xHeight',
        'y',
      ]);
    });

    it('returns the lines in the first callback ref of a new text', () => {
      let linesInRef: ?ReadonlyArray<TextLayoutLine> = null;
      let linesFromEvent: ?ReadonlyArray<TextLayoutLine> = null;
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: 100}}>
            <Text
              onTextLayout={event => {
                linesFromEvent = event.nativeEvent.lines;
              }}
              ref={instance => {
                if (instance != null && linesInRef == null) {
                  linesInRef = readLines(instance);
                }
              }}>
              {LONG_TEXT}
            </Text>
          </View>,
        );
      });
      expect(linesFromEvent).toBe(null);
      Fantom.flushAllNativeEvents();

      expect(nullthrows(linesInRef).length).toBeGreaterThan(1);
      expect(linesInRef).toEqual(linesFromEvent);
    });

    it('mounts a correction made from the lines in the same task as the text', () => {
      component LineReader(readInLayoutEffect: boolean) {
        const textRef = useRef<?TextInstance>(null);
        const [hasRead, setHasRead] = useState(false);
        useLayoutEffect(() => {
          if (readInLayoutEffect) {
            setHasRead(readLines(textRef.current).length > 1);
          }
        }, [readInLayoutEffect]);
        return (
          <View style={{width: 100}}>
            <Text
              onTextLayout={event => {
                setHasRead(event.nativeEvent.lines.length > 1);
              }}
              ref={textRef}>
              {LONG_TEXT}
            </Text>
            <View nativeID={hasRead ? 'lines-read' : 'lines-unread'} />
          </View>
        );
      }
      const mountedNativeIDs = (readInLayoutEffect: boolean) => {
        const root = Fantom.createRoot();
        Fantom.runTask(() => {
          root.render(<LineReader readInLayoutEffect={readInLayoutEffect} />);
        });
        const logs = root.takeMountingManagerLogs().join('\n');
        Fantom.flushAllNativeEvents();
        const logsAfterEvents = root.takeMountingManagerLogs().join('\n');
        return [logs, logsAfterEvents].map(taskLogs =>
          ['lines-read', 'lines-unread'].filter(id => taskLogs.includes(id)),
        );
      };

      expect(mountedNativeIDs(true)).toEqual([['lines-read'], []]);
      expect(mountedNativeIDs(false)).toEqual([
        ['lines-unread'],
        ['lines-read'],
      ]);
    });

    it('returns the lines of the latest layout', () => {
      const textRef = createRef<TextInstance>();
      let linesFromEvent: ?ReadonlyArray<TextLayoutLine> = null;
      const root = Fantom.createRoot();
      const renderAtWidth = (width: number) => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width}}>
              <Text
                onTextLayout={event => {
                  linesFromEvent = event.nativeEvent.lines;
                }}
                ref={textRef}>
                {LONG_TEXT}
              </Text>
            </View>,
          );
        });
        Fantom.flushAllNativeEvents();
      };

      renderAtWidth(100);
      const narrowLines = readLines(textRef.current);
      renderAtWidth(1000);
      const wideLines = readLines(textRef.current);

      expect(wideLines).toEqual(linesFromEvent);
      expect(wideLines.length).toBeLessThan(narrowLines.length);
    });

    it('returns no lines once `onTextLayout` is removed', () => {
      const textRef = createRef<TextInstance>();
      const root = Fantom.createRoot();
      const renderText = (onTextLayout: ?() => void) => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 100}}>
              <Text onTextLayout={onTextLayout} ref={textRef}>
                {LONG_TEXT}
              </Text>
            </View>,
          );
        });
      };

      renderText(() => {});
      expect(readLines(textRef.current).length).toBeGreaterThan(1);

      renderText(null);
      expect(readLines(textRef.current)).toEqual([]);
    });

    it('returns the lines kept from the last layout when only a sibling changes', () => {
      const textRef = createRef<TextInstance>();
      const root = Fantom.createRoot();
      const renderWithSibling = (siblingWidth: number) => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 100}}>
              <Text onTextLayout={ignoreTextLayout} ref={textRef}>
                {LONG_TEXT}
              </Text>
              <View style={{width: siblingWidth, height: 10}} />
            </View>,
          );
        });
      };

      renderWithSibling(10);
      const linesBefore = readLines(textRef.current);
      renderWithSibling(20);

      expect(linesBefore.length).toBeGreaterThan(1);
      expect(readLines(textRef.current)).toEqual(linesBefore);
    });

    it('returns the new lines in the layout effect of a visible text update', () => {
      const textRef = createRef<TextInstance>();
      const root = Fantom.createRoot();
      const linesRead: Array<ReadonlyArray<string>> = [];
      component TextWithReader(text: string) {
        useLayoutEffect(() => {
          linesRead.push(readLines(textRef.current).map(line => line.text));
        }, [text]);
        return (
          <View style={{width: 100}}>
            <Text onTextLayout={ignoreTextLayout} ref={textRef}>
              {text}
            </Text>
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<TextWithReader text="Short" />);
      });
      Fantom.runTask(() => {
        root.render(<TextWithReader text={LONG_TEXT} />);
      });

      expect(linesRead[0]).toEqual(['Short']);
      expect(linesRead[1].length).toBeGreaterThan(1);
      expect(linesRead[1].join('')).toContain('lazy dog');
    });

    it('returns one empty line when a mounted text becomes empty', () => {
      const textRef = createRef<TextInstance>();
      let linesFromEvent: ?ReadonlyArray<TextLayoutLine> = null;
      const onTextLayout = (event: TextLayoutEvent) => {
        linesFromEvent = event.nativeEvent.lines;
      };
      const root = Fantom.createRoot();
      const renderText = (text: string) => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 100, height: 50}}>
              <Text onTextLayout={onTextLayout} ref={textRef}>
                {text}
              </Text>
            </View>,
          );
        });
        Fantom.flushAllNativeEvents();
      };

      renderText('Short');
      expect(readLines(textRef.current)).toEqual(linesFromEvent);

      renderText('');
      expect(readLines(textRef.current).map(line => line.text)).toEqual(['']);
      expect(readLines(textRef.current)).toEqual(linesFromEvent);
    });

    it('returns no lines for text changed while hidden, and its lines once shown', () => {
      const textRef = createRef<TextInstance>();
      let linesFromEvent: ?ReadonlyArray<TextLayoutLine> = null;
      const onTextLayout = (event: TextLayoutEvent) => {
        linesFromEvent = event.nativeEvent.lines;
      };
      const root = Fantom.createRoot();
      const renderText = (text: string, hidden: boolean) => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 100, display: hidden ? 'none' : 'flex'}}>
              <Text onTextLayout={onTextLayout} ref={textRef}>
                {text}
              </Text>
            </View>,
          );
        });
        Fantom.flushAllNativeEvents();
      };

      renderText(LONG_TEXT, false);
      expect(readLines(textRef.current).length).toBeGreaterThan(1);

      renderText(`${LONG_TEXT} and once more`, true);
      expect(readLines(textRef.current)).toEqual([]);

      renderText(`${LONG_TEXT} and once more`, false);
      const shownLines = readLines(textRef.current);
      expect(shownLines.map(line => line.text).join('')).toContain('once more');
      expect(shownLines).toEqual(linesFromEvent);
    });

    it('returns no lines for a text without `onTextLayout`', () => {
      const textRef = createRef<TextInstance>();
      const measuredTextRef = createRef<TextInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: 100}}>
            <Text ref={textRef}>{LONG_TEXT}</Text>
            <Text onTextLayout={ignoreTextLayout} ref={measuredTextRef}>
              {LONG_TEXT}
            </Text>
          </View>,
        );
      });

      expect(readLines(textRef.current)).toEqual([]);
      expect(readLines(measuredTextRef.current).length).toBeGreaterThan(1);
    });

    it('is on the instance of a pressable or selectable text', () => {
      const pressableRef = createRef<TextInstance>();
      const selectableRef = createRef<TextInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: 100}}>
            <Text
              onPress={() => {}}
              onTextLayout={ignoreTextLayout}
              ref={pressableRef}>
              {LONG_TEXT}
            </Text>
            <Text
              onTextLayout={ignoreTextLayout}
              ref={selectableRef}
              selectable={true}>
              {LONG_TEXT}
            </Text>
          </View>,
        );
      });

      expect(readLines(pressableRef.current).length).toBeGreaterThan(1);
      expect(readLines(selectableRef.current).length).toBeGreaterThan(1);
    });

    it('is not on the instance of a nested text or of another component', () => {
      const outerRef = createRef<TextInstance>();
      const nestedRef = createRef<TextInstance>();
      const pressableNestedRef = createRef<TextInstance>();
      const viewRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View ref={viewRef}>
            <Text onTextLayout={ignoreTextLayout} ref={outerRef}>
              <Text ref={nestedRef}>nested</Text>
              <Text onPress={() => {}} ref={pressableNestedRef}>
                pressable
              </Text>
            </Text>
          </View>,
        );
      });

      expect(readLines(outerRef.current).length).toBeGreaterThan(0);
      expect(nullthrows(nestedRef.current).getTextLayout).toBeUndefined();
      expect(
        nullthrows(pressableNestedRef.current).getTextLayout,
      ).toBeUndefined();
      expect('getTextLayout' in nullthrows(viewRef.current)).toBe(false);
    });

    it('clears or cleans up each kind of forwarded ref on unmount', () => {
      const objectRef = createRef<TextInstance>();
      const callbackRefValues: Array<?TextInstance> = [];
      const cleanupRefValues: Array<?TextInstance> = [];
      let cleanups = 0;
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: 100}}>
            <Text onTextLayout={ignoreTextLayout} ref={objectRef}>
              {LONG_TEXT}
            </Text>
            <Text
              onTextLayout={ignoreTextLayout}
              ref={instance => {
                callbackRefValues.push(instance);
              }}>
              {LONG_TEXT}
            </Text>
            <Text
              onTextLayout={ignoreTextLayout}
              ref={instance => {
                cleanupRefValues.push(instance);
                return () => {
                  cleanups++;
                };
              }}>
              {LONG_TEXT}
            </Text>
          </View>,
        );
      });

      expect(readLines(objectRef.current).length).toBeGreaterThan(1);
      expect(readLines(callbackRefValues[0]).length).toBeGreaterThan(1);
      expect(readLines(cleanupRefValues[0]).length).toBeGreaterThan(1);

      Fantom.runTask(() => {
        root.render(<View />);
      });

      expect(objectRef.current).toBe(null);
      expect(callbackRefValues).toHaveLength(2);
      expect(callbackRefValues[1]).toBe(null);
      expect(cleanupRefValues).toHaveLength(1);
      expect(cleanups).toBe(1);
    });

    it('stays on the instance when its ref changes', () => {
      const instances: Array<TextInstance> = [];
      const root = Fantom.createRoot();
      const renderText = () => {
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 100}}>
              <Text
                onTextLayout={ignoreTextLayout}
                ref={instance => {
                  if (instance != null) {
                    instances.push(instance);
                  }
                }}>
                {LONG_TEXT}
              </Text>
            </View>,
          );
        });
      };

      renderText();
      renderText();

      expect(instances).toHaveLength(2);
      expect(instances[1]).toBe(instances[0]);
      expect(readLines(instances[1]).length).toBeGreaterThan(1);
    });
  });

  describe('displayName', () => {
    it('is "Text"', () => {
      expect(Text.displayName).toBe('Text');
    });
  });

  describe('press handlers set accessibilityRole', () => {
    const PRESS_PROPS = [
      'accessibilityRole',
      'role',
      'isHighlighted',
      'isPressable',
      'disabled',
      'accessibilityState',
    ];

    it('automatically sets accessibilityRole="link" when onPress is provided', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text onPress={() => {}}>{TEST_TEXT}</Text>);
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          accessibilityRole="link"
          isHighlighted="false"
          isPressable="true"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('automatically sets accessibilityRole="link" when onLongPress is provided', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text onLongPress={() => {}}>{TEST_TEXT}</Text>);
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          accessibilityRole="link"
          isHighlighted="false"
          isPressable="true"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('automatically sets accessibilityRole="link" when onStartShouldSetResponder is provided', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text onStartShouldSetResponder={() => true}>{TEST_TEXT}</Text>,
        );
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          accessibilityRole="link"
          isHighlighted="false"
          isPressable="true"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('respects explicit accessibilityRole', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text accessibilityRole="button" onPress={() => {}}>
            {TEST_TEXT}
          </Text>,
        );
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          accessibilityRole="button"
          isHighlighted="false"
          isPressable="true"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('respects explicit role prop', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text onPress={() => {}} role="button">
            {TEST_TEXT}
          </Text>,
        );
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          isHighlighted="false"
          isPressable="true"
          role="button"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('does not automatically set accessibilityRole when disabled', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text disabled onPress={() => {}}>
            {TEST_TEXT}
          </Text>,
        );
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph
          accessibilityState="{disabled:true,selected:null,checked:None,busy:false,expanded:null}"
        >
          the text
        </rn-paragraph>
      `);
    });

    it('automatically sets accessibilityRole="link" for nested Text with onPress', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text>
            Parent Text<Text onPress={() => {}}>Nested Clickable Link</Text>
          </Text>,
        );
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph>
          Parent Text
          <rn-text
            accessibilityRole="link"
            isHighlighted="false"
            isPressable="true"
          >
            Nested Clickable Link
          </rn-text>
        </rn-paragraph>
      `);
    });

    it('does not set accessibilityRole when no press handlers are provided', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text>{TEST_TEXT}</Text>);
      });
      expect(root.getRenderedOutput({props: PRESS_PROPS}).toJSX())
        .toMatchInlineSnapshot(`
        <rn-paragraph>
          the text
        </rn-paragraph>
      `);
    });
  });

  describe('compat with web', () => {
    it('maps verticalAlign style to textAlignVertical', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text style={{verticalAlign: 'middle'}}>{TEST_TEXT}</Text>);
      });
      expect(
        root.getRenderedOutput({props: ['textAlignVertical']}).toJSX(),
      ).toEqual(
        <rn-paragraph textAlignVertical="center">{TEST_TEXT}</rn-paragraph>,
      );
    });
  });

  describe('text style props', () => {
    it('propagates letterSpacing to the mounting layer', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text style={{letterSpacing: 2}}>{TEST_TEXT}</Text>);
      });
      expect(
        root.getRenderedOutput({props: ['letterSpacing']}).toJSX(),
      ).toEqual(<rn-paragraph letterSpacing="2">{TEST_TEXT}</rn-paragraph>);
    });

    it('propagates lineHeight to the mounting layer', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<Text style={{lineHeight: 30}}>{TEST_TEXT}</Text>);
      });
      expect(root.getRenderedOutput({props: ['lineHeight']}).toJSX()).toEqual(
        <rn-paragraph lineHeight="30">{TEST_TEXT}</rn-paragraph>,
      );
    });

    it('propagates fontVariant to the mounting layer', () => {
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <Text style={{fontVariant: ['small-caps']}}>{TEST_TEXT}</Text>,
        );
      });
      const fontVariant = root
        .getRenderedOutput({props: ['fontVariant']})
        .toJSONObject().props.fontVariant;
      expect(fontVariant).toContain('small-caps');
    });

    it('applies numeric fontWeight and verticalAlign from nested style arrays and honors undefined overrides', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <Text
            style={[
              false,
              null,
              [{fontWeight: 700, verticalAlign: 'middle'}],
              {fontWeight: undefined},
            ]}>
            {TEST_TEXT}
          </Text>,
        );
      });

      expect(
        root
          .getRenderedOutput({props: ['fontWeight', 'textAlignVertical']})
          .toJSX(),
      ).toEqual(
        <rn-paragraph textAlignVertical="center">{TEST_TEXT}</rn-paragraph>,
      );

      Fantom.runTask(() => {
        root.render(
          <Text style={[false, [{fontWeight: 600}], {verticalAlign: 'bottom'}]}>
            {TEST_TEXT}
          </Text>,
        );
      });

      expect(
        root
          .getRenderedOutput({props: ['fontWeight', 'textAlignVertical']})
          .toJSX(),
      ).toEqual(
        <rn-paragraph fontWeight="600" textAlignVertical="bottom">
          {TEST_TEXT}
        </rn-paragraph>,
      );
    });
  });

  component TestComponent(testID?: ?string, ...props: AccessibilityProps) {
    return (
      <Text testID={testID} {...props}>
        {TEST_TEXT}
      </Text>
    );
  }
  accessibilityPropsSuite(TestComponent, false);
  rolePropSuite(TestComponent);

  testIDPropSuite(TestComponent);
});
