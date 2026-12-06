/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

// $FlowExpectedError[untyped-import] - Preset is untyped
const preset = require('../index');
const babel = require('@babel/core');
const fs = require('node:fs');
const path = require('node:path');

const FIXTURES_DIR = path.join(__dirname, '__fixtures__');
const OUTPUT_DIR = path.join(FIXTURES_DIR, 'output');
const INPUT_FILE = path.join(FIXTURES_DIR, 'kitchen-sink-input.js');

const MOCK_FILENAME = '/absolute/path/to/input.js';

const inputCode = fs.readFileSync(INPUT_FILE, 'utf-8');

const testConfigs = [
  {
    name: 'hermes-stable-dev',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-stable',
    },
    description: 'Hermes stable transform profile in development mode',
  },
  {
    name: 'hermes-stable-prod',
    options: {
      dev: false,
    },
    description: 'Hermes stable transform profile in production mode',
  },
  {
    name: 'hermes-legacy-dev',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-legacy',
    },
    description: 'Default transform profile in development mode',
  },
  {
    name: 'hermes-legacy-prod',
    options: {
      dev: false,
      unstable_transformProfile: 'hermes-legacy',
    },
    description: 'Default transform profile in production mode',
  },
  {
    name: 'hermes-canary-dev',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-canary',
    },
    description: 'Hermes canary transform profile in development mode',
  },
  {
    name: 'hermes-canary-prod',
    options: {
      dev: false,
      unstable_transformProfile: 'hermes-canary',
    },
    description: 'Hermes canary transform profile in production mode',
  },
  {
    name: 'no-import-export-transform',
    options: {
      dev: false,
      disableImportExportTransform: true,
    },
    description: 'With import/export transform disabled',
  },
  {
    name: 'hermes-stable-prod-no-import-export-transform',
    options: {
      dev: false,
      unstable_transformProfile: 'hermes-stable',
      disableImportExportTransform: true,
    },
    description:
      'Hermes stable transform profile in production mode with import/export transform disabled',
  },
  {
    name: 'with-babel-runtime-version',
    options: {
      dev: false,
      enableBabelRuntime: '7.25.0',
    },
    description: 'With specific babel runtime version',
  },
  {
    name: 'no-babel-runtime',
    options: {
      dev: false,
      enableBabelRuntime: false,
    },
    description: 'Without babel runtime helpers',
  },
  {
    name: 'hermes-stable-dev-preserve-class-private',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-stable',
      customTransformOptions: {
        unstable_preserveClassPrivate: true,
      },
    },
    description:
      'Hermes stable transform profile in development mode with unstable_preserveClassPrivate enabled',
  },
  {
    name: 'hermes-stable-dev-preserve-async',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-stable',
      customTransformOptions: {
        unstable_preserveAsync: true,
      },
    },
    description:
      'Hermes stable transform profile in development mode with unstable_preserveAsync enabled',
  },
  {
    name: 'hermes-stable-dev-preserve-block-scoping',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-stable',
      customTransformOptions: {
        unstable_preserveBlockScoping: true,
      },
    },
    description:
      'Hermes stable transform profile in development mode with unstable_preserveBlockScoping enabled',
  },
  {
    name: 'hermes-stable-dev-preserve-destructuring',
    options: {
      dev: true,
      unstable_transformProfile: 'hermes-stable',
      customTransformOptions: {
        unstable_preserveDestructuring: true,
      },
    },
    description:
      'Hermes stable transform profile in development mode with unstable_preserveDestructuring enabled',
  },
];

function transformCode(
  code: string,
  options: {[key: string]: unknown},
): string | null {
  const result = babel.transformSync(code, {
    babelrc: false,
    configFile: false,
    filename: MOCK_FILENAME,
    presets: [[preset, options]],
    sourceMaps: false,
    compact: false,
  });
  return result?.code ?? null;
}

function transformCodeWithSourceOptimization(
  code: string,
  options: {[key: string]: unknown},
): string | null {
  const config = preset.getPreset(code, options);
  const result = babel.transformSync(code, {
    ...config,
    babelrc: false,
    configFile: false,
    filename: MOCK_FILENAME,
    sourceMaps: false,
  });
  return result?.code ?? null;
}

function transformWithoutBabelApi(code: string): string | null {
  const config = preset.getPreset(code, {dev: false});
  const result = babel.transformSync(code, {
    ...config,
    babelrc: false,
    configFile: false,
    filename: MOCK_FILENAME,
    sourceMaps: false,
  });
  return result?.code ?? null;
}

function getSnapshotPath(configName: string): string {
  return path.join(OUTPUT_DIR, `${configName}.js`);
}

function ensureDirectoryExists(dir: string): void {
  if (!fs.existsSync(dir)) {
    fs.mkdirSync(dir, {recursive: true});
  }
}

function makeHeader(
  description: string,
  options: {[key: string]: unknown},
): string {
  return `/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated
 * @noformat
 * @noflow
 * @nolint
 *
 * This is a snapshot of the transform output for testing purposes.
 * To update, run: js1 test transform-snapshot-test.js -u
 *
 * Transform configuration:
 *   - ${description}
 *   - Options: ${JSON.stringify(options)}
 */

`;
}

function validateCodeIsParseable(
  code: string,
  sourceType: 'module' | 'script' = 'script',
): boolean {
  try {
    babel.parseSync(code, {
      babelrc: false,
      configFile: false,
      filename: 'test.js',
      parserOpts: {
        sourceType,
      },
    });
    return true;
  } catch {
    return false;
  }
}

describe('react-native-babel-preset transform snapshots', () => {
  beforeAll(() => {
    ensureDirectoryExists(OUTPUT_DIR);
  });

  describe.each(testConfigs)(
    '$name ($description)',
    ({name, options, description}) => {
      const snapshotPath = getSnapshotPath(name);

      it('transforms the kitchen-sink input correctly', () => {
        const transformedCode = transformCode(inputCode, options);
        const header = makeHeader(description, options);
        const fullContent = header + (transformedCode ?? '');

        // Check if we're in update mode - this allows our snapshots to be
        // updated when Jest is run with -u in the usual way. Unfortunately
        // it's a private API.
        const isUpdateMode =
          // $FlowFixMe[prop-missing] - private API
          expect.getState().snapshotState._updateSnapshot === 'all';

        if (isUpdateMode) {
          fs.writeFileSync(snapshotPath, fullContent);
        }

        // Compare against file
        expect(fs.existsSync(snapshotPath)).toBe(true);
        const expectedContent = fs.readFileSync(snapshotPath, 'utf-8');
        expect(fullContent).toBe(expectedContent);
      });

      it('produces parseable JavaScript output', () => {
        const transformedCode = transformCode(inputCode, options);
        const sourceType =
          options.disableImportExportTransform === true ? 'module' : 'script';
        expect(validateCodeIsParseable(transformedCode ?? '', sourceType)).toBe(
          true,
        );
      });
    },
  );

  describe('specific feature transformations', () => {
    it('builds the default config without options or a Babel API', () => {
      expect(() => preset()).not.toThrow();
    });

    it('uses the default transform profile without a Babel API', () => {
      const result = transformWithoutBabelApi('class Animal {}');
      expect(result).toContain('class Animal');
    });

    it('adds display names when React.createClass contains trivia', () => {
      const code = `
        const Component = React /* comment */ . createClass({
          render() { return null; }
        });
      `;
      const result = transformCodeWithSourceOptimization(code, {dev: false});
      expect(result).toContain('displayName:"Component"');
    });

    it('runs codegen when the type arguments are separated by trivia', () => {
      const code = `
        // @flow strict-local
        import {
          codegenNativeComponent,
          type HostComponent,
          type ViewProps,
        } from 'react-native';

        type NativeProps = Readonly<{
          ...ViewProps,
        }>;

        export default codegenNativeComponent /* comment */ <NativeProps>(
          'View',
        ) as HostComponent<NativeProps>;
      `;
      const config = preset.getPreset(code, {});
      const result = babel.transformSync(code, {
        ...config,
        babelrc: false,
        configFile: false,
        filename: MOCK_FILENAME,
        sourceMaps: false,
      });

      expect(result?.code).toContain('__INTERNAL_VIEW_CONFIG');
    });

    it('handles async generators', () => {
      const code = `
        async function* gen() {
          yield 1;
          await Promise.resolve();
          yield 2;
        }
      `;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('_wrapAsyncGenerator');
    });

    it('preserves optional chaining in dev with hermes-stable profile', () => {
      const code = `const x = obj?.a?.b?.c;`;
      const result = transformCode(code, {
        dev: true,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).toContain('obj?.a?.b?.c');
    });

    it('preserves nullish coalescing in dev with hermes-stable profile', () => {
      const code = `const x = a ?? b;`;
      const result = transformCode(code, {
        dev: true,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).toContain('a ?? b');
    });

    it('preserves generators, for-of and optional catch binding in dev without Babel runtime', () => {
      const code = `
        function* gen() {
          try {
            yield 1;
          } catch {
            yield 2;
          }
        }
        for (const x of gen()) {
          console.log(x);
        }
      `;
      const result = transformCode(code, {
        dev: true,
        unstable_transformProfile: 'hermes-stable',
        enableBabelRuntime: false,
      });
      expect(result).toContain('function* gen()');
      expect(result).toContain('x of gen()');
      expect(result).toContain('catch {');
      expect(result).not.toContain('_regenerator');
      expect(result).not.toContain('_createForOfIteratorHelperLoose');
    });

    it('handles flow enums', () => {
      const code = `
        // @flow
        enum Status { Active, Inactive }
        const s: Status = Status.Active;
      `;
      const result = transformCode(code, {dev: false});
      expect(result).toContain(
        'var Status = require("flow-enums-runtime").Mirrored(["Active", "Inactive"]);',
      );
    });

    it('preserves classes with hermes-stable profile in prod', () => {
      const code = `
        class Animal {
          constructor(name) {
            this.name = name;
          }
          speak() {
            return this.name;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).toContain('class Animal');
    });

    it('transforms classes with default profile', () => {
      const code = `
        class Animal {
          constructor(name) {
            this.name = name;
          }
          speak() {
            return this.name;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-legacy',
      });
      expect(result).not.toContain('class Animal');
    });

    it('does not transform classes with default profile', () => {
      const code = `
        class Animal {
          constructor(name) {
            this.name = name;
          }
          speak() {
            return this.name;
          }
        }
      `;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('class Animal');
    });

    it('handles named capturing groups in regex', () => {
      const code = `const match = str.match(/(?<year>\\d{4})-(?<month>\\d{2})/);`;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('_wrapRegExp');
    });

    it('handles destructuring with defaults', () => {
      const code = `const {a, b = 10, ...rest} = obj;`;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('b = 10');
      expect(result).toContain('...rest');
      expect(result).not.toContain('_objectWithoutProperties');
    });

    it('handles JSX transformation', () => {
      const code = `const el = <div className="test">Hello</div>;`;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('jsx');
    });

    it('strips flow types', () => {
      const code = `
        // @flow
        type User = {name: string, age: number};
        function greet(user: User): string {
          return user.name;
        }
      `;
      const result = transformCode(code, {dev: false});
      expect(result).not.toContain(': User');
      expect(result).not.toContain(': string');
    });

    it('transforms export default from syntax', () => {
      const code = `export {default} from './module';`;
      const result = transformCode(code, {dev: false});
      expect(result).toContain('require');
    });

    it('preserves import/export with disableImportExportTransform', () => {
      const code = `
        import {foo} from './module';
        export const bar = foo;
      `;
      const result = transformCode(code, {
        dev: false,
        disableImportExportTransform: true,
      });
      expect(result).toContain('import');
      expect(result).toContain('export');
    });

    it('preserves private class fields with unstable_preserveClassPrivate', () => {
      const code = `
        class Counter {
          #count = 0;
          #privateMethod() { return this.#count; }
          increment() { this.#count++; }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveClassPrivate: true,
        },
      });
      expect(result).toContain('#count');
      expect(result).toContain('#privateMethod');
    });

    it('transforms private class fields without unstable_preserveClassPrivate', () => {
      const code = `
        class Counter {
          #count = 0;
          #privateMethod() { return this.#count; }
          increment() { this.#count++; }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).not.toContain('#count');
      expect(result).not.toContain('#privateMethod');
      expect(result).toContain('_classPrivateFieldLooseKey');
    });

    it('transforms private class fields when the profile lowers classes', () => {
      const code = `
        class Counter {
          #count = 0;
          #privateMethod() { return this.#count; }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-legacy',
        customTransformOptions: {
          unstable_preserveClassPrivate: true,
        },
      });
      expect(result).not.toContain('#count');
      expect(result).not.toContain('#privateMethod');
      expect(result).toContain('_classPrivateFieldLooseKey');
    });

    it('transforms class static blocks without unstable_preserveClassPrivate', () => {
      const code = `
        class Config {
          static value = 0;
          static {
            Config.value = 2;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).not.toContain('static {');
      expect(result).toContain('Config.value = 2');
    });

    it('transforms class static blocks when the profile lowers classes', () => {
      const code = `
        class Config {
          static value = 0;
          static {
            Config.value = 2;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-legacy',
        customTransformOptions: {
          unstable_preserveClassPrivate: true,
        },
      });
      expect(result).not.toContain('static {');
      expect(result).toContain('Config.value = 2');
    });

    it('transforms class static blocks that use private fields and super', () => {
      const code = `
        class Base {
          static base = 1;
        }
        class Config extends Base {
          static #secret = 1;
          static value = 0;
          static {
            Config.value = Config.#secret + super.base;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).not.toContain('static {');
      expect(result).not.toContain('#secret');
    });

    it('preserves class static blocks with unstable_preserveClassPrivate', () => {
      const code = `
        class Config {
          static #secret = 1;
          static {
            Config.value = Config.#secret;
          }
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveClassPrivate: true,
        },
      });
      expect(result).toContain('static {');
      expect(result).toContain('#secret');
    });

    it('preserves async/await with unstable_preserveAsync', () => {
      const code = `
        async function fetchData() {
          const response = await fetch('/api');
          return response.json();
        }
        const fetchJson = async url => (await fetch(url)).json();
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveAsync: true,
        },
      });
      expect(result).toContain('async function fetchData');
      expect(result).toContain('await fetch');
      expect(result).toContain('async url =>');
      expect(result).not.toContain('_asyncToGenerator');
    });

    it('lowers async generators with unstable_preserveAsync', () => {
      const code = `
        async function* asyncGen() {
          yield await Promise.resolve(1);
          yield await Promise.resolve(2);
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveAsync: true,
        },
      });
      expect(result).not.toMatch(/async\s+function\s*\*/);
      expect(result).toContain('_wrapAsyncGenerator');
      expect(result).not.toContain('_asyncToGenerator');
    });

    it('transforms async/await without unstable_preserveAsync', () => {
      const code = `
        async function fetchData() {
          const response = await fetch('/api');
          return response.json();
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).toContain('_asyncToGenerator');
    });

    it('preserves block scoping with unstable_preserveBlockScoping', () => {
      const code = `
        let x = 1;
        const y = 2;
        {
          let x = 3;
          const z = 4;
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveBlockScoping: true,
        },
      });
      expect(result).toContain('let x = 1');
      expect(result).toContain('const y = 2');
      expect(result).toContain('let x = 3');
      expect(result).toContain('const z = 4');
    });

    it('transforms block scoping without unstable_preserveBlockScoping', () => {
      const code = `
        let x = 1;
        const y = 2;
        {
          let x = 3;
        }
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
      });
      expect(result).toContain('var ');
      expect(result).not.toContain('let ');
      expect(result).not.toContain('const ');
    });

    it('preserves destructuring with unstable_preserveDestructuring', () => {
      const code = `
        const {a, b, ...rest} = obj;
        const [x, y, z = 10] = arr;
        const {nested: {value}} = data;
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveDestructuring: true,
        },
      });
      // Check that destructuring syntax is preserved (not transformed)
      expect(result).toContain('...rest');
      expect(result).toContain('z = 10');
      expect(result).toContain('nested:');
      expect(result).not.toContain('_objectWithoutProperties');
      expect(result).not.toContain('_slicedToArray');
    });

    it('transforms destructuring when unstable_preserveDestructuring is false', () => {
      const code = `
        const {a, b, ...rest} = obj;
      `;
      const result = transformCode(code, {
        dev: false,
        unstable_transformProfile: 'hermes-stable',
        customTransformOptions: {
          unstable_preserveDestructuring: false,
        },
      });
      expect(result).toContain('_objectWithoutProperties');
    });
  });
});
