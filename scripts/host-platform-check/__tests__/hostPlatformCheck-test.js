/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 * @oncall react_native
 */

'use strict';

import type {Exception} from '../hostPlatformCheck';
import type {Rule} from '../rules';

const {Verdict, checkPatch} = require('../hostPlatformCheck');
const {DEFAULT_RULES} = require('../rules');

const RENDERER = 'packages/react-native/ReactCommon/react/renderer/';
const AS_OF = '2026-12-16';

function patch(
  path: string,
  removed: ReadonlyArray<string>,
  added: ReadonlyArray<string>,
  options?: {oldStart?: number, context?: ReadonlyArray<string>},
): string {
  const context = options?.context ?? ['// context'];
  const oldStart = options?.oldStart ?? 10;
  const body = [
    ...context.map(line => ` ${line}`),
    ...removed.map(line => `-${line}`),
    ...added.map(line => `+${line}`),
  ];
  const oldCount = context.length + removed.length;
  const newCount = context.length + added.length;
  return [
    `diff --git a/${path} b/${path}`,
    `--- a/${path}`,
    `+++ b/${path}`,
    `@@ -${oldStart},${oldCount} +${oldStart},${newCount} @@`,
    ...body,
    '',
  ].join('\n');
}

function check(
  text: string,
  exceptions?: ReadonlyArray<Exception>,
): ReturnType<typeof checkPatch> {
  return checkPatch(text, {asOf: AS_OF, exceptions: exceptions ?? []});
}

const VALID_EXCEPTION: Exception = {
  id: 'export-attribute',
  rule: 'host-macro',
  path: `${RENDERER}core/Export.h`,
  match: '_WIN32',
  rationale: 'Symbol export attribute; compiler portability, no behavior',
  owner: 'react-native-core',
  reviewBy: '2027-06-30',
};

describe('checkPatch', () => {
  describe('new host dependencies', () => {
    test('reports a new host preprocessor check', () => {
      const result = check(
        patch(
          `${RENDERER}components/view/ViewShadowNode.cpp`,
          [],
          [
            '#if defined(__ANDROID__) || TARGET_OS_TV',
            '  applyHostBehavior();',
            '#endif',
          ],
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings).toEqual([
        expect.objectContaining({
          rule: 'host-macro',
          path: `${RENDERER}components/view/ViewShadowNode.cpp`,
          text: '#if defined(__ANDROID__) || TARGET_OS_TV',
        }),
      ]);
    });

    test('joins continuation lines, including a token split across them', () => {
      const multiLine = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          ['#if defined(RN_DEBUG) && \\', '    defined(ANDROID)', '#endif'],
        ),
      );
      expect(multiLine.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);

      const splitToken = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          ['#if defined(AND\\', 'ROID)', '#endif'],
        ),
      );
      expect(splitToken.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('reports a host check hidden behind a #define', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          [
            '#define RN_IS_DROID defined(__ANDROID__)',
            '#if RN_IS_DROID',
            '#endif',
          ],
        ),
      );
      expect(result.findings.map(f => f.text)).toEqual([
        '#define RN_IS_DROID defined(__ANDROID__)',
      ]);
    });

    test('reports host SDK and platform-leaf includes', () => {
      const result = check(
        patch(
          `${RENDERER}graphics/Color.cpp`,
          [],
          [
            '#import <UIKit/UIKit.h>',
            '#include <react/renderer/components/view/platform/android/react/renderer/components/view/HostPlatformViewProps.h>',
            '#include <fbjni/fbjni.h>',
          ],
        ),
      );
      expect(result.findings.map(f => f.rule)).toEqual([
        'host-include',
        'host-include',
        'host-include',
      ]);
    });

    test('reports a new Objective-C, Java, Kotlin or Swift file once', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}components/switch/Switch.mm b/${RENDERER}components/switch/Switch.mm`,
          'new file mode 100644',
          '--- /dev/null',
          `+++ b/${RENDERER}components/switch/Switch.mm`,
          '@@ -0,0 +1,2 @@',
          '+// AppKit code',
          '+// more',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings).toHaveLength(1);
      expect(result.findings[0].rule).toBe('native-file');
    });

    test('reports per-host build selection in renderer build files', () => {
      const result = check(
        patch(
          `${RENDERER}mounting/CMakeLists.txt`,
          [],
          [
            'react_native_android_selector(platform_DIR ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/ ${CMAKE_CURRENT_SOURCE_DIR}/platform/cxx/)',
          ],
        ),
      );
      expect(result.findings.map(f => f.rule)).toEqual(['build-selector']);
    });

    test('reports host conditions in renderer CMake files and podspecs', () => {
      const result = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          [
            'if(ANDROID)',
            'IF (CMAKE_SYSTEM_NAME STREQUAL "Windows")',
            'if(RN_DEBUG)',
          ],
        ) +
          patch(
            `${RENDERER}graphics/React-graphics.podspec`,
            [],
            [
              '  s.ios.source_files = "ios/**/*.mm"',
              '  s.source_files = "*.cpp"',
            ],
          ),
      );
      expect(result.findings.map(f => f.text)).toEqual([
        'if(ANDROID)',
        'IF (CMAKE_SYSTEM_NAME STREQUAL "Windows")',
        's.ios.source_files = "ios/**/*.mm"',
      ]);
    });

    test('reports a selector call that is not at the start of the line', () => {
      const result = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          ['set(SOURCES react_native_android_selector(x x x))'],
        ),
      );
      expect(result.findings.map(f => f.rule)).toEqual(['build-selector']);
    });

    test('accepts paths with a monorepo prefix before packages/react-native', () => {
      const result = check(
        patch(
          `some/monorepo/prefix/${RENDERER}core/Props.cpp`,
          [],
          ['#ifdef __APPLE__', '#endif'],
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].path).toBe(`${RENDERER}core/Props.cpp`);
    });
  });

  describe('diff formats', () => {
    test('reads git-quoted paths', () => {
      const result = check(
        [
          `diff --git "a/${RENDERER}core/Caf\\303\\251.h" "b/${RENDERER}core/Caf\\303\\251.h"`,
          `--- "a/${RENDERER}core/Caf\\303\\251.h"`,
          `+++ "b/${RENDERER}core/Caf\\303\\251.h"`,
          '@@ -1,1 +1,2 @@',
          ' int a;',
          '+#ifdef __ANDROID__',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].path).toBe(`${RENDERER}core/Caf\u00e9.h`);
    });

    test('reads paths relative to the package (git diff --relative)', () => {
      const result = check(
        patch(
          'ReactCommon/react/renderer/core/Props.cpp',
          [],
          ['#ifdef __ANDROID__'],
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].path).toBe(`${RENDERER}core/Props.cpp`);
    });

    test('reads git diffs with mnemonic or no path prefixes', () => {
      const file = `${RENDERER}core/Props.cpp`;
      const body = ['@@ -1,1 +1,2 @@', ' int a;', '+#ifdef ANDROID', ''];
      const mnemonic = [
        `diff --git c/${file} w/${file}`,
        `--- c/${file}`,
        `+++ w/${file}`,
        ...body,
      ].join('\n');
      const noPrefix = [
        `diff --git ${file} ${file}`,
        `--- ${file}`,
        `+++ ${file}`,
        ...body,
      ].join('\n');
      expect(check(mnemonic).verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(check(noPrefix).verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('a file header it cannot read is unknown', () => {
      const result = check(
        'diff --git "a/unterminated b/x\n@@ -1,1 +1,2 @@\n a\n+#ifdef ANDROID\n',
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('a file copied into shared code is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/PropsCopy.cpp`,
          'similarity index 100%',
          `copy from ${RENDERER}core/Props.cpp`,
          `copy to ${RENDERER}core/PropsCopy.cpp`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });
  });

  describe('churn is never counted as progress', () => {
    test('a removal elsewhere does not offset a new check (same-count substitution)', () => {
      const result = check(
        patch(`${RENDERER}mounting/ShadowTree.cpp`, ['#ifdef ANDROID'], []) +
          patch(
            `${RENDERER}components/image/ImageProps.cpp`,
            [],
            ['#ifdef __APPLE__'],
          ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.netChange).toBe(0);
      expect(result.totalDidNotGrow).toBe(true);
      expect(result.removed).toHaveLength(1);
    });

    test('the same check moved to another file is still new there', () => {
      const result = check(
        patch(`${RENDERER}mounting/ShadowTree.cpp`, ['#ifdef ANDROID'], []) +
          patch(
            `${RENDERER}components/image/ImageProps.cpp`,
            [],
            ['#ifdef ANDROID'],
          ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].note).toBeUndefined();
    });

    test('a file moved between folders with edits keeps its check as new', () => {
      const result = check(
        patch(
          `${RENDERER}mounting/old/ShadowTree.cpp`,
          ['#ifdef ANDROID'],
          [],
        ) + patch(`${RENDERER}mounting/ShadowTree.cpp`, [], ['#ifdef ANDROID']),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('the same check moved to another hunk of the same file is still new there', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, ['#ifdef ANDROID'], []) +
          ['@@ -200,1 +199,2 @@', ' // context', '+#ifdef ANDROID', ''].join(
            '\n',
          ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].note).toMatch(/elsewhere in this file/);
    });

    test('a check removed above unchanged code and added below it is new', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '@@ -1,6 +1,6 @@',
          '-#ifdef ANDROID',
          '-old();',
          '-#endif',
          ' keep1();',
          ' keep2();',
          ' keep3();',
          '+#ifdef ANDROID',
          '+feature();',
          '+#endif',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].note).toMatch(/elsewhere in this file/);
    });

    test('generic lines cannot pull a check across unchanged code', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '@@ -1,6 +1,6 @@',
          '-#ifdef ANDROID',
          '-foo();',
          '-#endif',
          '-}',
          '-',
          ' C();',
          '+#ifdef ANDROID',
          '+bar();',
          '+#endif',
          '+}',
          '+',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('an added copy of an unchanged check is new', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, [], ['#ifdef ANDROID', '#endif'], {
          context: ['#ifdef ANDROID', '#endif'],
        }),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('editing a check below deleted lines is neutral', () => {
      const deleted = Array.from({length: 6}, (_, i) => `int gone${i}();`);
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [...deleted, '#ifdef ANDROID'],
          ['#ifdef ANDROID // keep'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('editing a check above added lines is neutral', () => {
      const added = Array.from({length: 6}, (_, i) => `int f${i}();`);
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['#ifdef ANDROID'],
          ['#ifdef ANDROID // keep', ...added],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('respacing operators in a check is neutral', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['#if defined(ANDROID)&&defined(RN_X)'],
          ['#if defined(ANDROID) && defined( RN_X )'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('reformatting a check in place is neutral', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['#ifdef   ANDROID // old comment'],
          ['#ifdef ANDROID'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
      expect(result.findings).toEqual([]);
    });

    test('removing a check is clean and is listed, not scored', () => {
      const result = check(
        patch(
          `${RENDERER}components/scrollview/ScrollViewShadowNode.cpp`,
          ['#ifndef ANDROID', '#endif'],
          [],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
      expect(result.removed).toHaveLength(1);
      expect(result.netChange).toBe(-1);
    });
  });

  describe('renames', () => {
    test('a pure rename inside the renderer is neutral', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}components/modal/ModalUtils.cpp b/${RENDERER}components/modal/ModalHostUtils.cpp`,
          'similarity index 100%',
          `rename from ${RENDERER}components/modal/ModalUtils.cpp`,
          `rename to ${RENDERER}components/modal/ModalHostUtils.cpp`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('a file renamed from a platform leaf into shared code is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}components/switch/platform/ios/Thing.cpp b/${RENDERER}components/switch/Thing.cpp`,
          'similarity index 100%',
          `rename from ${RENDERER}components/switch/platform/ios/Thing.cpp`,
          `rename to ${RENDERER}components/switch/Thing.cpp`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
      expect(result.problems.join('\n')).toMatch(/renamed into shared code/);
    });
  });

  describe('scope and legitimate provider boundaries', () => {
    test('platform leaves, tests and other directories are not applicable', () => {
      const result = check(
        patch(
          `${RENDERER}components/view/platform/android/react/renderer/components/view/HostPlatformViewProps.cpp`,
          [],
          ['#ifdef ANDROID'],
        ) +
          patch(
            `${RENDERER}components/view/tests/ViewTest.cpp`,
            [],
            ['#ifdef ANDROID'],
          ) +
          patch(
            'packages/react-native/ReactAndroid/src/main/jni/Foo.cpp',
            [],
            ['#ifdef ANDROID'],
          ),
      );
      expect(result.verdict).toBe(Verdict.NOT_APPLICABLE);
    });

    test('compiler portability macros are info, not findings', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          ['#ifdef _MSC_VER', '#pragma warning(disable : 4244)', '#endif'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
      expect(result.info.map(f => f.rule)).toEqual(['toolchain-macro']);
    });

    test('commented-out checks and strings are not code', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          [
            '// #ifdef ANDROID',
            '#if 0 // ANDROID only',
            '#endif',
            'auto url = "https://example.com"; // ANDROID',
          ],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });
  });

  describe('exceptions', () => {
    const exportPatch = patch(
      `${RENDERER}core/Export.h`,
      [],
      ['#ifdef _WIN32', '#define RN_EXPORT __declspec(dllexport)', '#endif'],
    );

    test('a valid dated exception covers its site', () => {
      const result = check(exportPatch, [VALID_EXCEPTION]);
      expect(result.verdict).toBe(Verdict.CLEAN);
      expect(result.excepted).toEqual([
        expect.objectContaining({exception: 'export-attribute'}),
      ]);
    });

    test('an expired exception is a finding again', () => {
      const result = check(exportPatch, [
        {...VALID_EXCEPTION, reviewBy: '2026-01-01'},
      ]);
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings[0].expiredException).toBe('export-attribute');
    });

    test('an expired exception does not shadow a later valid one', () => {
      const result = check(exportPatch, [
        {...VALID_EXCEPTION, id: 'lapsed', reviewBy: '2026-01-01'},
        VALID_EXCEPTION,
      ]);
      expect(result.verdict).toBe(Verdict.CLEAN);
      expect(result.excepted).toEqual([
        expect.objectContaining({exception: 'export-attribute'}),
      ]);
    });

    test('an exception naming an unknown rule is ignored and reported', () => {
      const result = check(exportPatch, [
        {...VALID_EXCEPTION, rule: 'host_macro'},
      ]);
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.exceptionProblems).toEqual([
        {exception: 'export-attribute', problem: 'unknown rule "host_macro"'},
      ]);
    });

    test('a malformed exception is ignored and reported', () => {
      const result = check(exportPatch, [
        {...VALID_EXCEPTION, rationale: ''},
        {...VALID_EXCEPTION, id: 'never', reviewBy: 'never'},
      ]);
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.exceptionProblems).toHaveLength(2);
    });
  });

  describe('incomplete input is unknown, never clean', () => {
    test.each([
      ['empty input', ''],
      [
        'a truncated hunk',
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '@@ -1,3 +1,9 @@',
          ' context',
          '+#ifdef ANDROID',
          '',
        ].join('\n'),
      ],
      [
        'a binary change',
        [
          `diff --git a/${RENDERER}core/blob.bin b/${RENDERER}core/blob.bin`,
          `Binary files a/${RENDERER}core/blob.bin and b/${RENDERER}core/blob.bin differ`,
          '',
        ].join('\n'),
      ],
      [
        'a file section without hunks',
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '',
        ].join('\n'),
      ],
      ['text that is not a diff', 'hello\nworld\n'],
    ])('%s', (_name, text) => {
      const result = check(text);
      expect(result.verdict).toBe(Verdict.UNKNOWN);
      expect(result.problems.length).toBeGreaterThan(0);
    });

    test('a git format-patch signature is not part of the diff', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, [], ['int x = 1;']) +
          '-- \n2.45.0\n',
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('a mode-only change is not incomplete', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/gen.sh b/${RENDERER}core/gen.sh`,
          'old mode 100644',
          'new mode 100755',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });
  });

  describe('input edge cases', () => {
    test('a hunk that runs past the end of the input is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '@@ -1,2 +1,2 @@',
          '-old',
          '+new',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('changed lines beyond the hunk counts are unknown', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, [], ['int x = 1;']) +
          '+#ifdef ANDROID\n',
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('a new file cut off before its hunk is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/New.cpp b/${RENDERER}core/New.cpp`,
          'new file mode 100644',
          '--- /dev/null',
          `+++ b/${RENDERER}core/New.cpp`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('two sections for one file do not cancel each other', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, ['#ifdef ANDROID'], [], {
          oldStart: 1,
        }) +
          patch(`${RENDERER}core/Props.cpp`, [], ['#ifdef ANDROID'], {
            oldStart: 21,
          }),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('reads plain unified diffs and CRLF line endings', () => {
      const plain = [
        `--- a/${RENDERER}core/Props.cpp\t2026-12-16 10:00:00`,
        `+++ b/${RENDERER}core/Props.cpp\t2026-12-16 10:05:00`,
        '@@ -1,1 +1,2 @@',
        ' int a;',
        '+#ifdef __APPLE__',
        '',
      ].join('\r\n');
      expect(check(plain).verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('a new native file marked only by /dev/null is reported', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Host.swift b/${RENDERER}core/Host.swift`,
          '--- /dev/null',
          `+++ b/${RENDERER}core/Host.swift`,
          '@@ -0,0 +1,1 @@',
          '+import UIKit',
          '',
        ].join('\n'),
      );
      expect(result.findings.map(f => f.rule)).toEqual(['native-file']);
    });

    test('binary and hunkless files outside shared code stay not applicable', () => {
      const result = check(
        [
          'diff --git a/packages/rn-tester/img.png b/packages/rn-tester/img.png',
          'Binary files a/packages/rn-tester/img.png and b/packages/rn-tester/img.png differ',
          'diff --git a/packages/react-native/Libraries/A.js b/packages/react-native/Libraries/A.js',
          '--- a/packages/react-native/Libraries/A.js',
          '+++ b/packages/react-native/Libraries/A.js',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NOT_APPLICABLE);
    });
  });

  describe('incomplete sections', () => {
    test('a new file with an index line but no hunk is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/New.cpp b/${RENDERER}core/New.cpp`,
          'new file mode 100644',
          'index 0000000..43f70dc',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('an empty new file is not incomplete', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Empty.h b/${RENDERER}core/Empty.h`,
          'new file mode 100644',
          'index 0000000..e69de29',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('deleting an empty file is clean, deleting a full one without hunks is unknown', () => {
      const deleted = (index: string) =>
        check(
          [
            `diff --git a/${RENDERER}core/Empty.h b/${RENDERER}core/Empty.h`,
            'deleted file mode 100644',
            `index ${index}`,
            '',
          ].join('\n'),
        );
      expect(deleted('e69de29..0000000').verdict).toBe(Verdict.CLEAN);
      expect(deleted('43f70dc..0000000').verdict).toBe(Verdict.UNKNOWN);
    });

    test('a mode change with content cut after the file lines is unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          'old mode 100644',
          'new mode 100755',
          'index 1111111..2222222',
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test('changed lines before the first hunk are unknown', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Props.cpp b/${RENDERER}core/Props.cpp`,
          `--- a/${RENDERER}core/Props.cpp`,
          `+++ b/${RENDERER}core/Props.cpp`,
          '+#include <jni.h>',
          '@@ -1,1 +1,1 @@',
          '-int a;',
          '+int b;',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.UNKNOWN);
    });

    test.each([
      'react/renderer/core/Foo.cpp',
      'core/Foo.cpp',
      'view/ViewProps.cpp',
      'ViewProps.cpp',
    ])(
      'a path relative to a folder inside the package (%s) is unknown',
      file => {
        const result = check(patch(file, [], ['#include <jni.h>']));
        expect(result.verdict).toBe(Verdict.UNKNOWN);
      },
    );

    test('another tree with its own ReactCommon is not shared renderer code', () => {
      const result = check(
        patch(
          'vendor/other-fork/ReactCommon/react/renderer/core/Foo.cpp',
          [],
          ['#if TARGET_OS_OSX'],
        ),
      );
      expect(result.verdict).toBe(Verdict.NOT_APPLICABLE);
    });

    test('other repositories in a monorepo diff are not mistaken for relative paths', () => {
      const result = check(
        patch('vendor/other-project/Foo.cpp', [], ['#ifdef __APPLE__']) +
          patch('packages/react-native/Libraries/A.js', [], ['x();']),
      );
      expect(result.verdict).toBe(Verdict.NOT_APPLICABLE);
    });

    test('a plain unified diff adding a native file reports it once', () => {
      const result = check(
        [
          '--- /dev/null',
          `+++ b/${RENDERER}core/A.swift`,
          '@@ -0,0 +1,1 @@',
          '+import UIKit',
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.findings).toHaveLength(1);
    });

    test('renaming a shared file to a native extension is reported', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Foo.cpp b/${RENDERER}core/Foo.mm`,
          'similarity index 100%',
          `rename from ${RENDERER}core/Foo.cpp`,
          `rename to ${RENDERER}core/Foo.mm`,
          '',
        ].join('\n'),
      );
      expect(result.findings.map(f => f.rule)).toEqual(['native-file']);
    });

    test('renaming a native file within shared code adds nothing', () => {
      const result = check(
        [
          `diff --git a/${RENDERER}core/Foo.mm b/${RENDERER}core/Bar.mm`,
          'similarity index 100%',
          `rename from ${RENDERER}core/Foo.mm`,
          `rename to ${RENDERER}core/Bar.mm`,
          '',
        ].join('\n'),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });
  });

  describe('lexing', () => {
    test('uncommenting a host check is a new check', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['/*', '#ifdef ANDROID', '#endif', '*/'],
          ['#ifdef ANDROID', '#endif'],
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('removing a comment around an unchanged include reports it', () => {
      const result = check(
        patch(`${RENDERER}core/Props.cpp`, ['/*'], [], {
          context: ['#include <jni.h>', '*/'],
        }).replace(
          // Move the removed line to the top of the hunk.
          / #include <jni.h>\n \*\/\n-\/\*/,
          '-/*\n #include <jni.h>\n */',
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('reformatting the directive spacing is neutral', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['#ifdef ANDROID'],
          ['# ifdef ANDROID'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('Android API levels, Apple SDK versions, simulator and Objective-C checks are host checks', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          [
            '#if __ANDROID_API__ >= 28',
            '#if __IPHONE_OS_VERSION_MIN_REQUIRED >= 150000',
            '#if TARGET_IPHONE_SIMULATOR',
            '#ifdef __OBJC__',
          ],
        ),
      );
      expect(result.findings).toHaveLength(4);
    });

    test('a lowercase platform path inside a CMake condition is info', () => {
      const result = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          [
            'if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/platform/android)',
            'ELSEIF(APPLE)',
          ],
        ),
      );
      expect(result.findings.map(f => f.text)).toEqual(['ELSEIF(APPLE)']);
      expect(result.info.map(f => f.rule)).toEqual(['build-platform-path']);
    });

    test('Ruby string interpolation in a podspec is not a comment', () => {
      const result = check(
        patch(
          `${RENDERER}graphics/React-graphics.podspec`,
          ['  s.source = { :git => "x", :tag => "v#{old}" }'],
          ['  s.source = { :git => "x", :tag => "v#{version}" }'],
          {context: ['  s.ios.deployment_target = "15.1"']},
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('build conditions split across lines and more podspec forms', () => {
      const result = check(
        patch(`${RENDERER}core/CMakeLists.txt`, [], ['if(', '  ANDROID', ')']) +
          patch(
            `${RENDERER}graphics/React-graphics.podspec`,
            [],
            [
              '  s.private_header_files = "platform/apple/**/*.h"',
              '  s.ios.pod_target_xcconfig = { "A" => "B" }',
            ],
          ),
      );
      expect(result.findings.map(f => f.text)).toEqual([
        'if( ANDROID )',
        's.ios.pod_target_xcconfig = { "A" => "B" }',
      ]);
      expect(result.info.map(f => f.rule)).toEqual(['build-platform-path']);
    });

    test('parentheses in build comments do not join or end a command', () => {
      const joined = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          ['set(RN_SOURCES Props.cpp) # note (see below', 'if(ANDROID)'],
        ),
      );
      expect(joined.findings.map(f => f.text)).toEqual(['if(ANDROID)']);

      const ended = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          ['if(', '  # ) not yet', '  ANDROID', ')'],
        ),
      );
      expect(ended.findings.map(f => f.text)).toEqual(['if( ANDROID )']);

      const commentedCondition = check(
        patch(
          `${RENDERER}core/CMakeLists.txt`,
          [],
          ['if(USE_FOO # legacy toggle', '   OR ANDROID)'],
        ),
      );
      expect(commentedCondition.findings.map(f => f.text)).toEqual([
        'if(USE_FOO OR ANDROID)',
      ]);
    });

    test('a host check inside a new block comment is not code', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          ['/* Example:', '#ifdef ANDROID', '#endif */'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('a host name in a string literal is not a check', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          [],
          ['#define HOST_LABEL "ANDROID"'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('a defined() operand on a continuation line is a check', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['    defined(RN_DEBUG)'],
          ['    defined(ANDROID)'],
          {context: ['    defined(A) || defined(B) || \\']},
        ),
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
    });

    test('spacing around parentheses is neutral', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.cpp`,
          ['#if defined(ANDROID)'],
          ['#if defined (ANDROID)'],
        ),
      );
      expect(result.verdict).toBe(Verdict.CLEAN);
    });

    test('quoted platform includes, more host SDKs and C++ header extensions', () => {
      const result = check(
        patch(
          `${RENDERER}core/Props.hh`,
          [],
          [
            '#include "platform/android/Host.h"',
            '#import <AVFoundation/AVFoundation.h>',
          ],
        ) + patch(`${RENDERER}core/Props.inl`, [], ['#ifdef ANDROID']),
      );
      expect(result.findings.map(f => f.rule)).toEqual([
        'host-include',
        'host-include',
        'host-macro',
      ]);
    });

    test('benchmark and example folders are out of scope', () => {
      const result = check(
        patch(`${RENDERER}core/benchmark/Foo.cpp`, [], ['#ifdef ANDROID']) +
          patch(`${RENDERER}core/example/Foo.cpp`, [], ['#ifdef ANDROID']),
      );
      expect(result.verdict).toBe(Verdict.NOT_APPLICABLE);
    });

    test('an exception with an impossible date is ignored', () => {
      const result = check(
        patch(`${RENDERER}core/Export.h`, [], ['#ifdef _WIN32']),
        [{...VALID_EXCEPTION, reviewBy: '2026-99-99'}],
      );
      expect(result.verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      expect(result.exceptionProblems).toHaveLength(1);
    });
  });

  describe('mutation control', () => {
    // Each positive fixture above, as a diff that must be reported.
    const POSITIVES = [
      patch(`${RENDERER}core/Props.cpp`, [], ['#if defined(__ANDROID__)']),
      patch(`${RENDERER}core/Props.cpp`, [], ['#ifdef TARGET_OS_TV']),
      patch(`${RENDERER}core/Props.cpp`, [], ['#import <UIKit/UIKit.h>']),
      patch(`${RENDERER}core/CMakeLists.txt`, [], ['if(ANDROID)']),
      [
        `diff --git a/${RENDERER}core/Host.mm b/${RENDERER}core/Host.mm`,
        'new file mode 100644',
        '--- /dev/null',
        `+++ b/${RENDERER}core/Host.mm`,
        '@@ -0,0 +1,1 @@',
        '+// code',
        '',
      ].join('\n'),
    ];

    test('every positive fixture is reported with the real rules', () => {
      for (const text of POSITIVES) {
        expect(check(text).verdict).toBe(Verdict.NEW_HOST_DEPENDENCIES);
      }
    });

    test.each([
      [
        'forgets __ANDROID__',
        (rule: Rule) =>
          rule.id === 'host-macro'
            ? {
                ...rule,
                pattern: new RegExp(
                  rule.pattern.source.replace('|__ANDROID__', ''),
                ),
              }
            : rule,
      ],
      [
        'drops host includes',
        (rule: Rule) =>
          rule.id === 'host-include' ? {...rule, pattern: /$^/} : rule,
      ],
      [
        'drops native files',
        (rule: Rule) =>
          rule.id === 'native-file' ? {...rule, pattern: /$^/} : rule,
      ],
      [
        'drops build selectors',
        (rule: Rule) =>
          rule.id === 'build-selector' ? {...rule, pattern: /$^/} : rule,
      ],
    ])('a rule set that %s misses at least one fixture', (_name, mutate) => {
      const broken = DEFAULT_RULES.map(mutate);
      const missed = POSITIVES.filter(
        text =>
          checkPatch(text, {asOf: AS_OF, exceptions: [], rules: broken})
            .verdict === Verdict.CLEAN,
      );
      expect(missed.length).toBeGreaterThan(0);
    });
  });
});
