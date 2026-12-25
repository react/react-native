/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @oncall react_native
 */

'use strict';

export type Lang = 'c' | 'build';

export type Rule = Readonly<{
  id: string,
  // 'finding' rules are reported as new host dependencies; 'info' rules are
  // counted and shown, but never change the verdict.
  severity: 'finding' | 'info',
  // A line rule matches normalized logical lines; a file rule matches a new
  // file's path.
  kind: 'line' | 'file',
  langs: ReadonlyArray<Lang>,
  linePrefix?: RegExp,
  // Match against the line with string contents emptied, so a host name in a
  // string literal is not taken for a check.
  ignoreStrings?: boolean,
  pattern: RegExp,
  why: string,
}>;

export type Scope = Readonly<{
  include: RegExp,
  exclude: ReadonlyArray<RegExp>,
}>;

/**
 * Shared renderer code. Host implementations live in `platform/<host>/`
 * folders (the provider boundary), so those are out of scope, as are tests and
 * benchmarks.
 */
const SHARED_RENDERER: Scope = {
  include: /^packages\/react-native\/ReactCommon\/react\/renderer\//,
  exclude: [
    /\/platform\//,
    /\/(tests?|test_utils|testing|__tests__|mocks|fixtures|benchmarks?|examples?)\//,
  ],
};

const HOST_MACROS =
  /\b(ANDROID|__ANDROID__|__ANDROID_API__|__APPLE__|__MAC_OS_X_VERSION_\w+|__IPHONE_OS_VERSION_\w+|TARGET_IPHONE_\w+|__OBJC__|TARGET_OS_\w+|_WIN32|_WIN64|WINAPI_FAMILY\w*|__linux__|__MACH__|__EMSCRIPTEN__|RN_SERIALIZABLE_STATE)\b/;

const DEFAULT_RULES: ReadonlyArray<Rule> = [
  {
    id: 'host-macro',
    severity: 'finding',
    kind: 'line',
    langs: ['c'],
    // A directive, or a `defined(...)` operand on a continuation line whose
    // directive is outside the diff's context.
    linePrefix:
      /^#\s*(if|ifdef|ifndef|elif|elifdef|elifndef|define)\b|\bdefined\s*\(?\s*[A-Z_]/,
    ignoreStrings: true,
    pattern: HOST_MACROS,
    why: 'Shared renderer code checks for a host directly. Move the host behavior into a platform/<host> implementation.',
  },
  {
    id: 'host-include',
    severity: 'finding',
    kind: 'line',
    langs: ['c'],
    linePrefix: /^#\s*(include|import|if|elif)\b/,
    pattern:
      /[<"](jni\.h|fbjni\/|android\/|UIKit\/|AppKit\/|Foundation\/|CoreFoundation\/|CoreGraphics\/|CoreText\/|CoreImage\/|CoreVideo\/|CoreMedia\/|QuartzCore\/|AVFoundation\/|Metal\/|MetalKit\/|ImageIO\/|WebKit\/|objc\/|TargetConditionals\.h|Availability\.h|os\/log\.h|mach\/|windows\.h|Windows\.h|winrt\/)|(^|[<"/])platform\/(android|ios|macos|windows|tvos|apple|cxx)\//,
    why: 'Shared renderer code includes a host SDK or a platform folder directly instead of the shared header that platforms provide.',
  },
  {
    id: 'native-file',
    severity: 'finding',
    kind: 'file',
    langs: [],
    pattern: /\.(m|mm|java|kt|swift)$/,
    why: 'Objective-C, Java, Kotlin or Swift added to shared renderer code outside a platform folder.',
  },
  {
    // CMake (`react_native_android_selector` is a CMake function from
    // ReactCommon/cmake-utils) and podspec forms. Buck files are not read.
    id: 'build-selector',
    severity: 'finding',
    kind: 'line',
    langs: ['build'],
    pattern:
      // CMake commands are case-insensitive; variable names are not.
      /\breact_native_android_selector\s*\(|^(?:[Ee][Ll][Ss][Ee])?[Ii][Ff]\s*\(.*\b(ANDROID|APPLE|IOS|WIN32|CMAKE_SYSTEM_NAME)\b|\.(ios|osx|tvos|visionos|watchos)\.\w+/,
    why: 'A renderer build file selects sources or settings per host.',
  },
  {
    // Naming a platform folder is how host implementations are wired up
    // today, including when code moves out of shared files into one.
    id: 'build-platform-path',
    severity: 'info',
    kind: 'line',
    langs: ['build'],
    pattern: /platform\/(ios|android|macos|apple|windows)\b/i,
    why: 'A renderer build file names a platform folder.',
  },
  {
    id: 'toolchain-macro',
    severity: 'info',
    kind: 'line',
    langs: ['c'],
    linePrefix: /^#\s*(if|ifdef|ifndef|elif|elifdef|elifndef)\b/,
    ignoreStrings: true,
    pattern: /\b(_MSC_VER|__clang__|__GNUC__)\b/,
    why: 'Compiler portability check, not a host check.',
  },
];

module.exports = {DEFAULT_RULES, SHARED_RENDERER};
