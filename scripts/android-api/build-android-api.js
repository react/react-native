/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict-local
 * @format
 */

const {REACT_NATIVE_PACKAGE_DIR, REPO_ROOT} = require('../shared/consts');
const {spawnSync} = require('node:child_process');
const fs = require('node:fs');
const {createRequire} = require('node:module');
const os = require('node:os');
const path = require('node:path');

const API_FILE = path.join(
  REACT_NATIVE_PACKAGE_DIR,
  'ReactAndroid',
  'api',
  'ReactAndroid.api',
);

// The internal backend is stripped from the open source repo. Its existence is
// checked first so that a failure to load it is not mistaken for its absence.
const INTERNAL_BACKEND = path.join(__dirname, 'build-android-api.fb.js');
/** @type {((outputFile: string) => number) | null | undefined} */
const generateWithBuck = fs.existsSync(INTERNAL_BACKEND)
  ? createRequire(__filename)(INTERNAL_BACKEND)
  : null;

/** @type {(outputFile: string) => number} */
function generateWithGradle(outputFile) {
  const gradlew = path.join(
    REPO_ROOT,
    process.platform === 'win32' ? 'gradlew.bat' : 'gradlew',
  );
  const task = ':packages:react-native:ReactAndroid:publicApiDump';
  const property = `-PpublicApiDumpFile=${outputFile}`;
  const options = {cwd: REPO_ROOT, stdio: 'inherit'};
  // gradlew.bat only runs through cmd.exe, which takes one command line.
  const {status, error} =
    process.platform === 'win32'
      ? spawnSync(`"${gradlew}" ${task} "${property}"`, {
          ...options,
          shell: true,
        })
      : spawnSync(gradlew, [task, property], options);
  if (error != null) {
    console.error(`Failed to run ${gradlew}: ${error.message}`);
    return 1;
  }
  return status ?? 1;
}

/**
 * @typedef {{
 *   header: string,
 *   name: string,
 *   isInterface: boolean,
 *   supertypes: Array<string>,
 *   members: Array<string>,
 * }} ApiClass
 */

const MEMBER = /^\t(.*) (fun|field) (\S+) (\S+)$/;
const DEFAULT_IMPLS = '$DefaultImpls';
const MODULE_INFO_PROVIDER = '$$ReactModuleInfoProvider';

/** @type {(text: string) => Array<ApiClass>} */
function parseApi(text) {
  return text.split('\n}\n').flatMap(chunk => {
    const lines = chunk.split('\n').filter(line => line !== '');
    if (lines.length === 0) {
      return [];
    }
    const [header, ...members] = lines;
    const [declaration, supertypes = ''] = header
      .replace(/ \{$/, '')
      .split(' : ');
    return [
      {
        header,
        name: declaration.slice(declaration.lastIndexOf(' ') + 1),
        isInterface: declaration.includes(' interface class '),
        supertypes: supertypes.split(', ').filter(Boolean),
        members,
      },
    ];
  });
}

/** @type {(classes: ReadonlyArray<ApiClass>) => string} */
function renderApi(classes) {
  return classes
    .map(
      apiClass => `${[apiClass.header, ...apiClass.members].join('\n')}\n}\n\n`,
    )
    .join('');
}

/** @type {(member: string) => [string, string, string, string]} */
function parseMember(member) {
  const match = MEMBER.exec(member);
  if (match == null) {
    throw new Error(`Unexpected API member: ${member}`);
  }
  return [match[1], match[2], match[3], match[4]];
}

// The binary-compatibility-validator dump order: fields, then methods, each by
// name and then descriptor.
/** @type {(a: string, b: string) => number} */
function compareMembers(a, b) {
  /** @type {(member: string) => Array<string>} */
  const sortKey = member => {
    const [, kind, name, desc] = parseMember(member);
    return [kind === 'field' ? '1' : '2', name, desc];
  };
  const keyA = sortKey(a);
  const keyB = sortKey(b);
  for (let i = 0; i < keyA.length; i++) {
    if (keyA[i] !== keyB[i]) {
      return keyA[i] < keyB[i] ? -1 : 1;
    }
  }
  return 0;
}

/**
 * ReactAndroid.api is generated from the Buck build, which also emits entries
 * the Gradle build does not: `$DefaultImpls` classes and forwarders to
 * inherited interface default methods (from modules compiled in
 * DefaultImpls-compatible mode), `$$ReactModuleInfoProvider` classes, and
 * bridges for internal members overridden across modules.
 *
 * Those entries are carried over from the committed snapshot. `$DefaultImpls`
 * members follow their interface's default methods; `$DefaultImpls` classes,
 * forwarders and bridges go away with the class or default method they belong
 * to. New Buck-only entries are not predicted; internal CI reports them, and
 * the internal build adds them.
 * @type {(snapshot: string, dump: string) => string}
 */
function mergeBuckOnlyEntries(snapshot, dump) {
  const committed = new Map(
    parseApi(snapshot).map(apiClass => [apiClass.name, apiClass]),
  );
  const dumped = new Map(
    parseApi(dump).map(apiClass => [apiClass.name, apiClass]),
  );
  /** @type {(member: string) => string} */
  const memberKey = member => {
    const [, , name, desc] = parseMember(member);
    return `${name} ${desc}`;
  };
  const hasModifier = (
    /** @type {string} */ member,
    /** @type {string} */ modifier,
  ) => new RegExp(`\\b${modifier}\\b`).test(parseMember(member)[0]);

  // Default methods of an interface, including those inherited from
  // interfaces that have `$DefaultImpls` themselves.
  /** @type {(name: string, seen?: Set<string>) => Map<string, string>} */
  const interfaceDefaults = (
    name,
    /** @type {Set<string>} */ seen = new Set(),
  ) => {
    const apiClass = dumped.get(name);
    /** @type {Map<string, string>} */
    const defaults = new Map();
    if (apiClass == null || seen.has(name)) {
      return defaults;
    }
    seen.add(name);
    for (const supertype of apiClass.supertypes) {
      if (committed.has(supertype + DEFAULT_IMPLS)) {
        for (const [key, member] of interfaceDefaults(supertype, seen)) {
          if (!defaults.has(key)) {
            defaults.set(key, member);
          }
        }
      }
    }
    for (const member of apiClass.members) {
      if (parseMember(member)[1] !== 'fun' || hasModifier(member, 'static')) {
        continue;
      }
      if (hasModifier(member, 'abstract')) {
        defaults.delete(memberKey(member));
      } else {
        defaults.set(memberKey(member), member);
      }
    }
    return defaults;
  };

  /** @type {(apiClass: ApiClass) => Set<string>} */
  const inheritedDefaults = apiClass => {
    /** @type {Set<string>} */
    const inherited = new Set();
    for (const supertype of apiClass.supertypes) {
      const superclass = dumped.get(supertype);
      if (superclass == null) {
        continue;
      }
      const members = superclass.isInterface
        ? interfaceDefaults(supertype).values()
        : inheritedDefaults(superclass);
      for (const member of members) {
        inherited.add(member);
      }
    }
    return inherited;
  };

  /** @type {(name: string) => Array<string>} */
  const defaultImpls = name => {
    /** @type {Set<string>} */
    const members = new Set();
    for (const key of interfaceDefaults(name).keys()) {
      const [memberName, desc] = key.split(' ');
      members.add(
        `\tpublic static fun ${memberName} (L${name};${desc.slice(1)}`,
      );
    }
    for (const member of dumped.get(name)?.members ?? []) {
      if (
        hasModifier(member, 'static') &&
        parseMember(member)[2].endsWith('$default')
      ) {
        members.add(member);
      }
    }
    return [...members].sort(compareMembers);
  };

  /** @type {Map<string, ApiClass>} */
  const merged = new Map();
  for (const apiClass of dumped.values()) {
    const snapshotClass = committed.get(apiClass.name);
    const members = [...apiClass.members];
    if (snapshotClass != null && !apiClass.isInterface) {
      const dumpedMembers = new Set(members);
      const inherited = inheritedDefaults(apiClass);
      for (const member of snapshotClass.members) {
        if (
          !dumpedMembers.has(member) &&
          (inherited.has(member) || / synthetic fun \S*\$xplat_js/.test(member))
        ) {
          members.push(member);
        }
      }
    }
    merged.set(apiClass.name, {
      ...apiClass,
      members: members.sort(compareMembers),
    });
  }
  for (const [name, snapshotClass] of committed) {
    if (name.endsWith(DEFAULT_IMPLS)) {
      const owner = dumped.get(name.slice(0, -DEFAULT_IMPLS.length));
      const members =
        owner?.isInterface === true ? defaultImpls(owner.name) : [];
      if (members.length > 0) {
        merged.set(name, {...snapshotClass, members});
      }
    } else if (name.endsWith(MODULE_INFO_PROVIDER)) {
      merged.set(name, snapshotClass);
    }
  }
  return renderApi(
    [...merged.entries()]
      .sort(([a], [b]) => (a < b ? -1 : a > b ? 1 : 0))
      .map(([, apiClass]) => apiClass),
  );
}

function reportDifference(
  /** @type {string} */ expected,
  /** @type {string} */ actual,
  /** @type {string} */ tempDir,
) {
  for (const [directory, content] of [
    ['committed', expected],
    ['generated', actual],
  ]) {
    fs.mkdirSync(path.join(tempDir, directory));
    fs.writeFileSync(
      path.join(tempDir, directory, 'ReactAndroid.api'),
      content,
    );
  }
  const {error} = spawnSync(
    'git',
    [
      '-c',
      'core.autocrlf=false',
      '--no-pager',
      'diff',
      '--no-index',
      '--',
      'committed/ReactAndroid.api',
      'generated/ReactAndroid.api',
    ],
    {cwd: tempDir, stdio: 'inherit'},
  );
  if (error != null) {
    const expectedLines = new Set(expected.split('\n'));
    const actualLines = new Set(actual.split('\n'));
    for (const line of expectedLines) {
      if (!actualLines.has(line)) {
        console.log(`-${line}`);
      }
    }
    for (const line of actualLines) {
      if (!expectedLines.has(line)) {
        console.log(`+${line}`);
      }
    }
  }
}

/** @type {() => number} */
function main() {
  const args = process.argv.slice(2);
  if (args.includes('--help') || args.includes('-h')) {
    console.log(`
  Usage: node ./scripts/android-api/build-android-api.js [--validate]

  Regenerate the React Native Android public API snapshot
  (packages/react-native/ReactAndroid/api/ReactAndroid.api).

  Options:
    --validate | --compareApis
                Verify the committed snapshot is up to date instead of
                regenerating it. Exits non-zero when it differs.
    `);
    return 0;
  }
  const validate =
    args.includes('--validate') || args.includes('--compareApis');
  const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), 'android-api-'));
  try {
    return run(validate, tempDir);
  } finally {
    fs.rmSync(tempDir, {recursive: true, force: true});
  }
}

/** @type {(validate: boolean, tempDir: string) => number} */
function run(validate, tempDir) {
  const rawFile = path.join(tempDir, 'ReactAndroid.raw.api');
  const status = (generateWithBuck ?? generateWithGradle)(rawFile);
  if (status !== 0 || !fs.existsSync(rawFile)) {
    console.error('Failed to generate the ReactAndroid API dump.');
    return status !== 0 ? status : 1;
  }
  const expected = fs.existsSync(API_FILE)
    ? fs.readFileSync(API_FILE, 'utf8').replace(/\r\n/g, '\n')
    : '';
  const dump = fs.readFileSync(rawFile, 'utf8');
  const api =
    generateWithBuck != null ? dump : mergeBuckOnlyEntries(expected, dump);

  if (!validate) {
    fs.writeFileSync(API_FILE, api);
    console.log(`Wrote ${API_FILE}`);
    return 0;
  }

  if (expected === api) {
    console.log('ReactAndroid.api is up to date.');
    return 0;
  }
  reportDifference(expected, api, tempDir);
  console.error(
    '\nThe public Android API of React Native changed. If the change is intended, run `yarn android-api-build` and commit ReactAndroid.api.',
  );
  return 1;
}

process.exitCode = main();
