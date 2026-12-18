/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const passthroughSyntaxPlugins = require('../passthrough-syntax-plugins');
const lazyImports = require('./lazy-imports');

const EXCLUDED_FIRST_PARTY_PATHS = [
  /[/\\]node_modules[/\\]/,
  /[/\\]packages[/\\]react-native[/\\]/,
  /[/\\]packages[/\\]flat-list[/\\]/,
  /[/\\]packages[/\\]jest-preset[/\\]/,
  /[/\\]packages[/\\]virtualized-lists[/\\]/,
  /[/\\]private[/\\]react-native-fantom[/\\]/,
];

// customTransformOptions may be strings from URL params, or booleans passed
// programatically. For strings, handle them as Metro does when parsing URLs.
const TRUE_VALS = new Set([true, 'true', '1']);

function isTypeScriptSource(fileName) {
  return !!fileName && fileName.endsWith('.ts');
}

function isTSXSource(fileName) {
  return !!fileName && fileName.endsWith('.tsx');
}

function isFirstParty(fileName) {
  return (
    !!fileName &&
    !EXCLUDED_FIRST_PARTY_PATHS.some(regex => regex.test(fileName))
  );
}

/**
 * BEGIN BABEL CALLER GETTERS
 * Called by Babel whenever caller information changes between transform calls
 * for a given config. If the return value changes, Babel re-evaluates
 * getPreset, which is otherwise cached based on `options`.
 *
 * These functions must be pure and should be cheap.
 **/

// Target transform profile, influencing which plugins are active
function getTransformProfile(caller) {
  return caller?.unstable_transformProfile ?? 'hermes-stable';
}

// The target platform, currently only used for platform inlining.
function getPlatform(caller) {
  return caller?.platform ?? null;
}

// Boolean, whether to inline `Platform`. Separate from `platform` (string)
// because a platform already reaches the preset and may be used for other
// purposes.
function getInlinePlatform(caller) {
  return caller?.inlinePlatform ?? false;
}

// Boolean, whether the caller lowers `import`/`export` itself (Metro's
// `experimentalImportSupport`). When it does, the preset must leave ESM intact.
function getExperimentalImportSupport(caller) {
  return caller?.experimentalImportSupport ?? false;
}

// A boolean to toggle @babel/plugin-transform-runtime, or a string to pin
// a specific @babel/runtime version.
function getEnableBabelRuntime(caller) {
  return caller?.enableBabelRuntime;
}

// Reads the caller-provided @babel/runtime module name that helpers are imported
// from.
function getBabelRuntimeModuleName(caller) {
  return caller?.babelRuntimeModuleName;
}

/* END BABEL CALLER GETTERS */

// use `this.foo = bar` instead of `this.defineProperty('foo', ...)`
const loose = true;

const getPreset = (src, options, babel) => {
  options = options ?? {};

  const transformProfile =
    options.unstable_transformProfile ??
    babel?.caller(getTransformProfile) ??
    'hermes-stable';

  const dev = options.dev ?? babel?.env('development') ?? false;

  const platform = options.platform ?? babel?.caller(getPlatform);

  const inlinePlatform =
    options.inlinePlatform ?? babel?.caller(getInlinePlatform) ?? false;

  const disableImportExportTransform =
    options.disableImportExportTransform ??
    babel?.caller(getExperimentalImportSupport) ??
    false;

  // Hermes V1 uses more optimised transform profiles. There is currently no
  // difference between stable and canary, but canary may in future be used to
  // test features in pre-prod Hermes V1 versions.
  const isHermesProfile =
    transformProfile === 'hermes-stable' ||
    transformProfile === 'hermes-canary';

  // Preserve class syntax, including fields, private elements and static
  // blocks, for Hermes V1 profiles.
  const preserveClasses = isHermesProfile;

  // Preserve async/await syntax if the experiment is enabled. Async generators
  // are still lowered: Hermes compiles them only behind a compiler flag.
  const preserveAsync = TRUE_VALS.has(
    options.customTransformOptions?.unstable_preserveAsync,
  );

  // Preserve block scoping (let/const) if the experiment is enabled.
  const preserveBlockScoping = TRUE_VALS.has(
    options.customTransformOptions?.unstable_preserveBlockScoping,
  );

  // `enableBabelRuntime` (a boolean toggle or a string @babel/runtime version to
  // pin) and `babelRuntimeModuleName` (the module helpers are imported from) may
  // be provided via options or, for programmatic callers such as Metro, via
  // Babel caller data. Options take precedence over caller data, consistent with
  // the other options resolved here.
  const enableBabelRuntime =
    options.enableBabelRuntime ?? babel?.caller(getEnableBabelRuntime) ?? true;

  // Preserve destructuring syntax by default, as Hermes supports it natively.
  const preserveDestructuring = TRUE_VALS.has(
    options.customTransformOptions?.unstable_preserveDestructuring ?? true,
  );

  const isNull = src == null;
  const hasClass = isNull || src.indexOf('class') !== -1;

  const extraPlugins = [];
  const firstPartyPlugins = [];

  // Inline `Platform.OS` and `Platform.select(...)` for provably React
  // Native-owned `Platform` imports. This must run before the CommonJS module
  // transform below (and before Metro's own import lowering when
  // `disableImportExportTransform` is set), while the source-level import that
  // proves provenance is still intact. It is a no-op when `platform` is null or
  // the empty string.
  if (inlinePlatform) {
    extraPlugins.push([require('../inline-platform-plugin'), {platform}]);
  }

  if (!options.useTransformReactJSXExperimental) {
    extraPlugins.push([
      require('@babel/plugin-transform-react-jsx'),
      {runtime: 'automatic'},
    ]);
  }

  if (
    !options.disableStaticViewConfigsCodegen &&
    (isNull || src.indexOf('codegenNativeComponent') !== -1)
  ) {
    extraPlugins.push([require('@react-native/babel-plugin-codegen')]);
  }

  if (!disableImportExportTransform) {
    extraPlugins.push(
      [require('@babel/plugin-proposal-export-default-from')],
      // Defers evaluating `import defer * as ns` modules within the CommonJS
      // transform. A caller that lowers imports itself sees the declaration.
      // It treats any other import of the same module as eager, so it must run
      // after the TypeScript transform has removed type-only imports.
      [require('@babel/plugin-proposal-import-defer')],
      [
        require('@babel/plugin-transform-modules-commonjs'),
        {
          strict: false,
          strictMode: false, // prevent "use strict" injections
          lazy:
            options.lazyImportExportTransform != null
              ? options.lazyImportExportTransform
              : importSpecifier => lazyImports.has(importSpecifier),
          allowTopLevelThis: true, // dont rewrite global `this` -> `undefined`
        },
      ],
    );
  }

  if (hasClass && !preserveClasses) {
    extraPlugins.push([require('@babel/plugin-transform-classes')]);
  }

  // Hermes V1 supports named capture groups natively.
  if (!isHermesProfile) {
    extraPlugins.push([
      require('@babel/plugin-transform-named-capturing-groups-regex'),
    ]);
  }

  if (!preserveDestructuring) {
    extraPlugins.push([
      require('@babel/plugin-transform-destructuring'),
      {useBuiltIns: true},
    ]);
  }
  if (isNull || src.indexOf('async') !== -1) {
    extraPlugins.push([
      require('@babel/plugin-transform-async-generator-functions'),
    ]);
    if (!preserveAsync) {
      extraPlugins.push([
        require('@babel/plugin-transform-async-to-generator'),
      ]);
    }
  }
  if (
    isNull ||
    src.indexOf('createClass') !== -1 ||
    src.indexOf('createReactClass') !== -1
  ) {
    extraPlugins.push([require('@babel/plugin-transform-react-display-name')]);
  }

  if (dev && !options.disableDeepImportWarnings) {
    firstPartyPlugins.push([require('../plugin-warn-on-deep-imports.js')]);
  }

  if (enableBabelRuntime !== false) {
    // A string value pins a specific runtime version to optimize output.
    const isVersion = typeof enableBabelRuntime === 'string';

    const babelRuntimeModuleName =
      options.babelRuntimeModuleName ??
      babel?.caller(getBabelRuntimeModuleName);

    extraPlugins.push([
      require('@babel/plugin-transform-runtime'),
      {
        helpers: true,
        regenerator: false,
        ...(isVersion && {version: enableBabelRuntime}),
        ...(babelRuntimeModuleName != null && {
          moduleName: babelRuntimeModuleName,
        }),
      },
    ]);
  }

  const flowParserPluginOptions = {
    parseLangTypes: 'flow',
    reactRuntimeTarget: '19',
    ...options.hermesParserOptions,
  };

  return {
    comments: false,
    compact: options.compact !== false,
    overrides: [
      // the flow strip types plugin must go BEFORE class properties!
      // there'll be a test case that fails if you don't.
      {
        plugins: [
          [require('babel-plugin-transform-flow-enums')],
          [require('@babel/plugin-transform-flow-strip-types')],
        ],
      },
      {
        parserOpts: {
          // The mode `flow-parser/babel-plugin` uses when this is unset.
          flow:
            (flowParserPluginOptions.parseLangTypes ?? 'all') === 'all'
              ? 'all'
              : 'detect',
        },
        plugins: [
          [require('flow-parser/babel-plugin'), flowParserPluginOptions],
          ...(preserveBlockScoping
            ? []
            : [[require('@babel/plugin-transform-block-scoping')]]),
          ...(preserveClasses
            ? []
            : [
                [require('@babel/plugin-transform-class-properties'), {loose}],
                [require('@babel/plugin-transform-class-static-block')],
                [require('@babel/plugin-transform-private-methods'), {loose}],
                [
                  require('@babel/plugin-transform-private-property-in-object'),
                  {loose},
                ],
              ]),
          [require('@babel/plugin-syntax-dynamic-import')],
          [require('@babel/plugin-syntax-export-default-from')],
          ...passthroughSyntaxPlugins,
          ...(isHermesProfile
            ? [[require('@babel/plugin-transform-unicode-property-regex')]]
            : [[require('@babel/plugin-transform-unicode-regex')]]),
        ],
      },
      {
        test: isTypeScriptSource,
        plugins: [
          [
            require('@babel/plugin-transform-typescript'),
            {
              isTSX: false,
              allowNamespaces: true,
            },
          ],
        ],
      },
      {
        test: isTSXSource,
        plugins: [
          [
            require('@babel/plugin-transform-typescript'),
            {
              isTSX: true,
              allowNamespaces: true,
            },
          ],
        ],
      },
      {
        test: isFirstParty,
        plugins: firstPartyPlugins,
      },
      {
        plugins: extraPlugins,
      },
    ],
  };
};

module.exports = (options, babel) => {
  return getPreset(null, options, babel);
};

module.exports.getPreset = getPreset;
