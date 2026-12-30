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

const withBabelRegister = require('./with-babel-register');
const path = require('node:path');

// We use the prepack hook before publishing package to set this value to true
const PACKAGE_USAGE = false;
let RNModuleParser;
let RNParserUtils;
let RNFlowParser;
let RNParserCommons;
let RNFlowParserUtils;

function requireModuleParser() {
  if (
    RNModuleParser == null ||
    RNParserUtils == null ||
    RNFlowParser == null ||
    RNParserCommons == null ||
    RNFlowParserUtils == null
  ) {
    // If using this externally, we leverage @react-native/codegen as published form
    if (!PACKAGE_USAGE) {
      const config = {
        babelrc: false,
        configFile: false,
        only: [/react-native-codegen\/src\//],
        parserOpts: {flow: 'all'},
        plugins: [
          require('flow-parser/babel-plugin'),
          require('@babel/plugin-transform-flow-strip-types').default,
        ],
      };

      withBabelRegister(config, () => {
        RNModuleParser = require('@react-native/codegen/src/parsers/flow/modules');
        RNParserUtils = require('@react-native/codegen/src/parsers/utils');
        RNFlowParser = require('@react-native/codegen/src/parsers/flow/parser');
        RNParserCommons = require('@react-native/codegen/src/parsers/parsers-commons');
        RNFlowParserUtils = require('@react-native/codegen/src/parsers/flow/utils');
      });
    } else {
      const config = {
        babelrc: false,
        configFile: false,
        only: [/@react-native\/codegen\/lib\//],
        parserOpts: {flow: 'all'},
        plugins: [
          require('flow-parser/babel-plugin'),
          require('@babel/plugin-transform-flow-strip-types').default,
        ],
      };

      withBabelRegister(config, () => {
        RNModuleParser = require('@react-native/codegen/lib/parsers/flow/modules');
        RNParserUtils = require('@react-native/codegen/lib/parsers/utils');
        RNFlowParser = require('@react-native/codegen/lib/parsers/flow/parser');
        RNParserCommons = require('@react-native/codegen/lib/parsers/parsers-commons');
        RNFlowParserUtils = require('@react-native/codegen/lib/parsers/flow/utils');
      });
    }
  }

  return {
    buildModuleSchema: RNParserCommons.buildModuleSchema,
    createParserErrorCapturer: RNParserUtils.createParserErrorCapturer,
    parser: new RNFlowParser.FlowParser(),
    translateTypeAnnotation: RNModuleParser.flowTranslateTypeAnnotation,
  };
}

const VALID_SPEC_NAMES = /^Native\S+$/;

function isModuleRequire(node) {
  if (node.type !== 'CallExpression') {
    return false;
  }

  const callExpression = node;

  if (callExpression.callee.type !== 'MemberExpression') {
    return false;
  }

  const memberExpression = callExpression.callee;
  if (!(
    memberExpression.object.type === 'Identifier' &&
    memberExpression.object.name === 'TurboModuleRegistry'
  )) {
    return false;
  }

  if (!(
    memberExpression.property.type === 'Identifier' &&
    (memberExpression.property.name === 'get' ||
      memberExpression.property.name === 'getEnforcing')
  )) {
    return false;
  }
  return true;
}

// `context.sourceCode` and `context.filename` were added in ESLint 8.40, and
// the method forms were removed in ESLint 10.
function getSourceCode(context) {
  return context.sourceCode ?? context.getSourceCode();
}

function getFilename(context) {
  return context.filename ?? context.getFilename();
}

function isGeneratedFile(context) {
  return (
    getSourceCode(context)
      .getText()
      .indexOf('@' + 'generated SignedSource<<') !== -1
  );
}

/**
 * A lint rule to guide best practices in writing type safe React NativeModules.
 */
module.exports = {
  meta: {
    type: 'problem',
    docs: {
      description:
        'Enforce best practices for writing type-safe React Native TurboModules',
      recommended: false,
    },
    messages: {
      misnamedHasteModule:
        'Module {{hasteModuleName}}: All files using TurboModuleRegistry must start with Native.',
      parsingError: '{{message}}',
    },
    schema: [],
  },

  create(context) {
    const filename = getFilename(context);
    const hasteModuleName = path.basename(filename).replace(/\.js$/, '');

    if (isGeneratedFile(context)) {
      return {};
    }

    let isModule = false;

    return {
      'Program:exit': function (node) {
        if (!isModule) {
          return;
        }

        // Report invalid file names
        if (!VALID_SPEC_NAMES.test(hasteModuleName)) {
          context.report({
            node,
            messageId: 'misnamedHasteModule',
            data: {
              hasteModuleName,
            },
          });
        }

        const {
          buildModuleSchema,
          createParserErrorCapturer,
          parser,
          translateTypeAnnotation,
        } = requireModuleParser();

        const [parsingErrors, tryParse] = createParserErrorCapturer();

        const sourceCode = getSourceCode(context).getText();
        const ast = parser.getAst(sourceCode, filename);

        tryParse(() => {
          buildModuleSchema(
            hasteModuleName,
            ast,
            tryParse,
            parser,
            translateTypeAnnotation,
          );
        });

        parsingErrors.forEach(error => {
          error.nodes.forEach(flowNode => {
            context.report({
              loc: flowNode.loc,
              messageId: 'parsingError',
              data: {
                message: error.message,
              },
            });
          });
        });
      },
      CallExpression(node) {
        if (!isModuleRequire(node)) {
          return;
        }

        isModule = true;
      },
      InterfaceExtends(node) {
        if (node.id.name !== 'TurboModule') {
          return;
        }

        isModule = true;
      },
    };
  },
};
