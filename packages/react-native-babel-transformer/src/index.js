/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

// This file uses Flow comment syntax so that it may be used from source as a
// transformer without itself requiring transformation, such as in
// facebook/react-native's own tests.

'use strict';

/*::
import type {BabelCoreOptions, Plugins, TransformResult} from '@babel/core';
import type {File as BabelNodeFile} from '@babel/types';
import type {
  BabelTransformer,
  BabelTransformerArgs,
  MetroBabelFileMetadata,
} from 'metro-babel-transformer';
*/

const {parseSync, transformFromAstSync} = require('@babel/core');
const {getCacheKey: getPresetCacheKey} = require('@react-native/babel-preset');
const makeHMRConfig = require('@react-native/babel-preset/src/configs/hmr');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const nullthrows = require('nullthrows');

const cacheKeyParts = [getPresetCacheKey(), fs.readFileSync(__filename)];

// TS detection conditions copied from @react-native/babel-preset
function isTypeScriptSource(fileName /*: string */) {
  return !!fileName && fileName.endsWith('.ts');
}

function isTSXSource(fileName /*: string */) {
  return !!fileName && fileName.endsWith('.tsx');
}

/**
 * Return a memoized function that checks for the existence of a
 * project level .babelrc file, and if it doesn't exist, reads the
 * default RN babelrc file and uses that.
 */
const getBabelRC = (function () {
  let babelRC /*: ?BabelCoreOptions */ = null;

  /* $FlowFixMe[missing-local-annot] The type annotation(s) required by Flow's
   * LTI update could not be added via codemod */
  return function _getBabelRC({
    projectRoot,
    extendsBabelConfigPath,
    ...options
  }) {
    if (babelRC != null) {
      return babelRC;
    }

    babelRC = {
      plugins: [],
      extends: extendsBabelConfigPath,
    };

    if (extendsBabelConfigPath) {
      return babelRC;
    }

    // Let's look for a babel config file in the project root.
    let projectBabelRCPath;

    // .babelrc
    if (projectRoot) {
      projectBabelRCPath = path.resolve(projectRoot, '.babelrc');
    }

    if (projectBabelRCPath) {
      // .babelrc.js
      if (!fs.existsSync(projectBabelRCPath)) {
        projectBabelRCPath = path.resolve(projectRoot, '.babelrc.js');
      }

      // .babelrc.cjs
      if (!fs.existsSync(projectBabelRCPath)) {
        projectBabelRCPath = path.resolve(projectRoot, '.babelrc.cjs');
      }

      // babel.config.js
      if (!fs.existsSync(projectBabelRCPath)) {
        projectBabelRCPath = path.resolve(projectRoot, 'babel.config.js');
      }

      // babel.config.cjs
      if (!fs.existsSync(projectBabelRCPath)) {
        projectBabelRCPath = path.resolve(projectRoot, 'babel.config.cjs');
      }

      // If we found a babel config file, extend our config off of it
      // otherwise the default config will be used
      if (fs.existsSync(projectBabelRCPath)) {
        // $FlowFixMe[incompatible-use] `extends` is missing in null or undefined.
        babelRC.extends = projectBabelRCPath;
      }
    }

    // If a babel config file doesn't exist in the project then
    // the default preset for react-native will be used instead.
    // $FlowFixMe[incompatible-use] `extends` is missing in null or undefined.
    if (!babelRC.extends) {
      const {
        babelRuntimeModuleName,
        babelRuntimeVersion,
        experimentalImportSupport,
        ...presetOptions
      } = options;

      // $FlowFixMe[incompatible-use] `presets` is missing in null or undefined.
      babelRC.presets = [
        [
          require('@react-native/babel-preset'),
          {
            projectRoot,
            ...presetOptions,
            disableImportExportTransform: experimentalImportSupport,
            // A version is only safe to target alongside the module it
            // describes, so Metro's `@babel/runtime` is passed as a pair.
            ...(babelRuntimeModuleName != null && babelRuntimeVersion != null
              ? {
                  babelRuntimeModuleName,
                  enableBabelRuntime: babelRuntimeVersion,
                }
              : {enableBabelRuntime: options.enableBabelRuntime}),
          },
        ],
      ];
    }

    return babelRC;
  };
})();

/**
 * Given a filename and options, build a Babel
 * config object with the appropriate plugins.
 */
function buildBabelConfig(
  filename /*: string */,
  options /*: BabelTransformerArgs['options'] */,
  plugins /*:: ?: Plugins*/ = [],
) /*: BabelCoreOptions*/ {
  const babelRC = getBabelRC(options);

  const extraConfig /*: BabelCoreOptions */ = {
    babelrc:
      typeof options.enableBabelRCLookup === 'boolean'
        ? options.enableBabelRCLookup
        : true,
    code: false,
    cwd: options.projectRoot,
    envName: options.dev
      ? 'development'
      : process.env.BABEL_ENV || 'production',
    filename,
    highlightCode: true,
  };

  let config /*: BabelCoreOptions */ = {
    ...babelRC,
    ...extraConfig,
  };

  const withExtraPlugins = (config.plugins = [
    ...(config.plugins ?? []),
    ...plugins,
  ]);

  // Callers that don't define `$RefreshReg$` and `$RefreshSig$` (e.g. Jest)
  // opt out with `hot: false`. Metro doesn't pass `hot`.
  // $FlowFixMe[prop-missing] `hot` is our own option, not one of Metro's.
  if (options.dev && options.hot !== false) {
    // Note: this intentionally doesn't include the path separator because
    // I'm not sure which one it should use on Windows, and false positives
    // are unlikely anyway. If you later decide to include the separator,
    // don't forget that the string usually *starts* with "node_modules" so
    // the first one often won't be there.
    const mayContainEditableReactComponents =
      filename.indexOf('node_modules') === -1;

    if (mayContainEditableReactComponents) {
      const hmrConfig = makeHMRConfig();
      hmrConfig.plugins = withExtraPlugins.concat(hmrConfig.plugins);
      config = {...config, ...hmrConfig};
    }
  }

  return {
    ...babelRC,
    ...config,
  };
}

const transform /*: BabelTransformer['transform'] */ = ({
  filename,
  options,
  src,
  plugins,
}) => {
  const {babelRuntimeModuleName, babelRuntimeVersion} = options;
  const babelConfig /*: BabelCoreOptions */ = {
    // ES modules require sourceType='module' but OSS may not always want that
    sourceType: 'unambiguous',
    ...buildBabelConfig(filename, options, plugins),
    caller: {
      // Varies Babel's config cache - presets will be re-initialized
      // if they use caller information.
      name: 'metro',
      bundler: 'metro',
      platform: options.platform,
      inlinePlatform: options.inlinePlatform,
      experimentalImportSupport: options.experimentalImportSupport,
      unstable_transformProfile: options.unstable_transformProfile,
      // Metro's own `@babel/runtime`, for a preset configured by a project
      // Babel config. The keys match the preset's own options.
      ...(babelRuntimeModuleName != null && babelRuntimeVersion != null
        ? {babelRuntimeModuleName, enableBabelRuntime: babelRuntimeVersion}
        : null),
      // Whether `metro:inline` specifiers will resolve.
      supportsInlineModules: options.supportsInlineModules,
    },
    ast: true,

    // NOTE(EvanBacon): We split the parse/transform steps up to accommodate
    // Hermes parsing, but this defaults to cloning the AST which increases
    // the transformation time by a fair amount.
    // You get this behavior by default when using Babel's `transform` method directly.
    cloneInputAst: false,
  };
  const sourceAst /*: BabelNodeFile */ =
    isTypeScriptSource(filename) ||
    isTSXSource(filename) ||
    !options.hermesParser
      ? parseSync(src, babelConfig)
      : // $FlowFixMe[incompatible-exact]
        require('flow-parser').parse(src, {
          babel: true,
          flow: 'detect',
          reactRuntimeTarget: '19',
          sourceType: babelConfig.sourceType,
        });

  const result /*: TransformResult<MetroBabelFileMetadata> */ =
    transformFromAstSync(sourceAst, src, babelConfig);

  // The result from `transformFromAstSync` can be null (if the file is ignored)
  if (!result) {
    /* $FlowFixMe[incompatible-type] BabelTransformer specifies that the `ast` can never be null but
     * the function returns here. Discovered when typing `BabelNode`. */
    return {ast: null};
  }

  return {ast: nullthrows(result.ast), metadata: result.metadata};
};

function getCacheKey() {
  var key = crypto.createHash('md5');
  cacheKeyParts.forEach(part => key.update(part));
  return key.digest('hex');
}

const babelTransformer /*: BabelTransformer */ = {
  transform,
  getCacheKey,
};

module.exports = babelTransformer;
