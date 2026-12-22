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

'use strict';

const {execFileSync} = require('node:child_process');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

// Info.plist parsing goes through plutil (as the pre-B1 swap script did): the
// `plist` npm module is NOT a react-native dependency, so it only resolves
// inside this monorepo via hoisting — requiring it breaks `spm add` in a
// fresh consumer app with "Cannot find module 'plist'".
/** @type {(p: string) => $FlowFixMe} */
function plistJson(p) {
  return JSON.parse(
    execFileSync('plutil', ['-convert', 'json', '-o', '-', p]).toString(),
  );
}

/** @type {ReadonlyArray<'debug' | 'release'>} */
const FLAVORS = ['debug', 'release'];

const FLAVORED_FRAMEWORKS_MANIFEST = 'flavored-frameworks.json';
const PENDING_ARTIFACT_STAMP = '.artifact-stamp.pending';
/** @type {string} */
const PLUGIN_FRAMEWORKS_MANIFEST = path.join(
  'build',
  'generated',
  'autolinking',
  '.spm-plugin-flavored-frameworks.json',
);

const BUILTIN_FRAMEWORKS = [
  {id: 'react', artifactName: 'React'},
  {id: 'react-native-dependencies', artifactName: 'ReactNativeDependencies'},
  {id: 'hermes', artifactName: 'hermes-engine'},
];

const INVARIANT_BINARY_TARGETS = [
  'ReactNativeHeaders',
  'ReactNativeDependenciesHeaders',
];

// What a source build compiles, or stages from the sources, instead of
// linking the prebuilt artifact of that name.
const BUILT_FROM_SOURCE = ['React', 'ReactNativeHeaders'];

// The folder of the ReactNativeHeaders target in a source build.
const REACT_NATIVE_HEADERS_TARGET_DIR = 'ReactNativeHeadersTarget';

/** @type {(filePath: string) => unknown} */
function readJson(filePath) {
  return JSON.parse(fs.readFileSync(filePath, 'utf8'));
}

/** @type {(value: unknown, label: string) => string} */
function requireString(value, label) {
  if (typeof value !== 'string') {
    throw new Error(`${label} must be a string`);
  }
  return value;
}

/** @type {(artifactsDir: string) => import('./spm-types').ArtifactIndex} */
function readArtifactIndex(artifactsDir) {
  const indexPath = path.join(artifactsDir, 'artifacts.json');
  if (!fs.existsSync(indexPath)) {
    throw new Error(`artifacts.json missing in ${artifactsDir}`);
  }
  const parsed = readJson(indexPath);
  if (parsed == null || typeof parsed !== 'object' || Array.isArray(parsed)) {
    throw new Error(`artifacts.json in ${artifactsDir} is not an object`);
  }
  /** @type {import('./spm-types').ArtifactIndex} */
  const result = {};
  for (const name of Object.keys(parsed)) {
    const entry = parsed[name];
    if (
      entry == null ||
      typeof entry !== 'object' ||
      typeof entry.xcframeworkPath !== 'string'
    ) {
      throw new Error(
        `artifacts.json entry '${name}' in ${artifactsDir} is invalid`,
      );
    }
    result[name] = {
      xcframeworkPath: entry.xcframeworkPath,
      ...(typeof entry.url === 'string' ? {url: entry.url} : {}),
    };
  }
  return result;
}

/** @type {(libraryPath: string) => string} */
function frameworkNameFromLibraryPath(libraryPath) {
  if (!libraryPath.endsWith('.framework')) {
    throw new Error(
      `flavored binary '${libraryPath}' is not a dynamic framework; ` +
        'only .framework XCFramework libraries are supported',
    );
  }
  return path.basename(libraryPath, '.framework');
}

/** @type {(platform: string, variant: string | null | undefined) => string} */
function sdkConditionForSlice(platform, variant) {
  if (platform === 'ios' && variant === 'simulator') {
    return 'iphonesimulator*';
  }
  if (platform === 'ios' && variant === 'maccatalyst') {
    return 'macosx*';
  }
  if (platform === 'ios') {
    return 'iphoneos*';
  }
  if (platform === 'tvos' && variant === 'simulator') {
    return 'appletvsimulator*';
  }
  if (platform === 'tvos') {
    return 'appletvos*';
  }
  if (platform === 'xros' && variant === 'simulator') {
    return 'xrsimulator*';
  }
  if (platform === 'xros') {
    return 'xros*';
  }
  if (platform === 'macos') {
    return 'macosx*';
  }
  throw new Error(
    `unsupported XCFramework platform '${platform}'` +
      (variant != null ? ` variant '${variant}'` : ''),
  );
}

/**
 * @type {(
 *   xcframeworkPath: string,
 * ) => import('./spm-types').ParsedXcframework}
 */
function parseXcframework(xcframeworkPath) {
  const infoPath = path.join(xcframeworkPath, 'Info.plist');
  if (!fs.existsSync(infoPath)) {
    throw new Error(`XCFramework Info.plist missing at ${infoPath}`);
  }
  const info = plistJson(infoPath);
  const libraries = info.AvailableLibraries;
  if (!Array.isArray(libraries) || libraries.length === 0) {
    throw new Error(
      `XCFramework has no AvailableLibraries: ${xcframeworkPath}`,
    );
  }
  let frameworkName = null;
  let executableName = null;
  const slices = libraries.map(library => {
    const identifier = library.LibraryIdentifier;
    const libraryPath = library.LibraryPath;
    const platform = library.SupportedPlatform;
    const variant = library.SupportedPlatformVariant ?? null;
    const architectures = library.SupportedArchitectures;
    if (
      typeof identifier !== 'string' ||
      typeof libraryPath !== 'string' ||
      typeof platform !== 'string' ||
      !Array.isArray(architectures) ||
      !architectures.every(a => typeof a === 'string')
    ) {
      throw new Error(
        `XCFramework contains an invalid library entry: ${xcframeworkPath}`,
      );
    }
    const sliceFrameworkName = frameworkNameFromLibraryPath(libraryPath);
    const binaryPath =
      typeof library.BinaryPath === 'string'
        ? library.BinaryPath
        : path.join(libraryPath, sliceFrameworkName);
    const sliceExecutableName = path.basename(binaryPath);
    if (frameworkName == null) {
      frameworkName = sliceFrameworkName;
      executableName = sliceExecutableName;
    } else if (
      frameworkName !== sliceFrameworkName ||
      executableName !== sliceExecutableName
    ) {
      throw new Error(
        `XCFramework changes framework or executable name between slices: ${xcframeworkPath}`,
      );
    }
    return {
      sdk: sdkConditionForSlice(platform, variant),
      platform,
      variant,
      architectures: [...architectures].sort(),
      libraryIdentifier: identifier,
      libraryPath,
      binaryPath,
    };
  });
  if (frameworkName == null || executableName == null) {
    throw new Error(
      `could not identify framework binary in ${xcframeworkPath}`,
    );
  }
  slices.sort((a, b) =>
    `${a.sdk}:${a.libraryIdentifier}`.localeCompare(
      `${b.sdk}:${b.libraryIdentifier}`,
    ),
  );
  return {
    path: xcframeworkPath,
    frameworkName,
    executableName,
    slices,
  };
}

/** @type {(parsed: import('./spm-types').ParsedXcframework) => string} */
function sliceShape(parsed) {
  return JSON.stringify(parsed.slices);
}

/** @type {(root: string) => Array<string>} */
function walkFiles(root) {
  const files = [];
  const visit = (/** @type {string} */ dir) => {
    for (const entry of fs.readdirSync(dir, {withFileTypes: true})) {
      const full = path.join(dir, String(entry.name));
      if (entry.isDirectory()) {
        visit(full);
      } else if (entry.isSymbolicLink()) {
        const stat = fs.statSync(full);
        if (stat.isDirectory()) {
          visit(full);
        } else {
          files.push(full);
        }
      } else if (entry.isFile()) {
        files.push(full);
      }
    }
  };
  if (fs.existsSync(root) && fs.statSync(root).isFile()) {
    files.push(root);
  } else if (fs.existsSync(root)) {
    visit(root);
  }
  return files.sort();
}

/** @type {(roots: Array<string>) => string} */
function hashTrees(roots) {
  const hash = crypto.createHash('sha256');
  for (const root of roots) {
    const realRoot = fs.realpathSync(root);
    for (const file of walkFiles(realRoot)) {
      hash.update(path.relative(realRoot, file));
      hash.update('\0');
      hash.update(fs.readFileSync(file));
      hash.update('\0');
    }
  }
  return hash.digest('hex');
}

/**
 * @type {(parsed: import('./spm-types').ParsedXcframework) => Array<string>}
 */
function frameworkHeaderHashes(parsed) {
  return parsed.slices.map(slice => {
    const framework = path.join(
      parsed.path,
      slice.libraryIdentifier,
      slice.libraryPath,
    );
    const roots = [];
    const headers = path.join(framework, 'Headers');
    const moduleMap = path.join(framework, 'Modules', 'module.modulemap');
    if (fs.existsSync(headers)) {
      roots.push(headers);
    }
    if (fs.existsSync(moduleMap)) {
      roots.push(moduleMap);
    }
    return roots.length === 0 ? '' : hashTrees(roots);
  });
}

/** @type {(xcframeworkPath: string) => Array<string>} */
function invariantHeadersHashes(xcframeworkPath) {
  const info = plistJson(path.join(xcframeworkPath, 'Info.plist'));
  if (!Array.isArray(info.AvailableLibraries)) {
    throw new Error(`XCFramework has no libraries: ${xcframeworkPath}`);
  }
  return info.AvailableLibraries.map(library => {
    const identifier = library.LibraryIdentifier;
    const headersPath = library.HeadersPath;
    if (typeof identifier !== 'string' || typeof headersPath !== 'string') {
      throw new Error(
        `headers XCFramework has an invalid slice: ${xcframeworkPath}`,
      );
    }
    return hashTrees([path.join(xcframeworkPath, identifier, headersPath)]);
  });
}

/**
 * The folder with the headers of a headers-only XCFramework. Its slices all
 * hold the same headers (see assertOneHash), so any of them will do.
 *
 * @type {(xcframeworkPath: string) => string}
 */
function headersFolder(xcframeworkPath) {
  const info = plistJson(path.join(xcframeworkPath, 'Info.plist'));
  const library = info.AvailableLibraries?.[0];
  if (library?.HeadersPath == null) {
    throw new Error(`XCFramework has no headers: ${xcframeworkPath}`);
  }
  return path.join(
    xcframeworkPath,
    library.LibraryIdentifier,
    library.HeadersPath,
  );
}

/** @type {(label: string, hashes: Array<string>) => string} */
function assertOneHash(label, hashes) {
  const distinct = Array.from(new Set(hashes));
  if (distinct.length !== 1) {
    throw new Error(`${label} headers differ between XCFramework slices`);
  }
  return distinct[0];
}

/**
 * @type {(
 *   parsed: import('./spm-types').ParsedXcframework,
 *   fromSource: boolean,
 * ) => void}
 */
function assertDynamicFramework(parsed, fromSource) {
  for (const slice of parsed.slices) {
    const binary = path.join(
      parsed.path,
      slice.libraryIdentifier,
      slice.binaryPath,
    );
    if (!fs.existsSync(binary)) {
      throw new Error(
        `${parsed.frameworkName} binary is missing from slice ${slice.libraryIdentifier}: ${binary}`,
      );
    }
    let output;
    try {
      output = execFileSync('otool', ['-l', binary], {
        encoding: 'utf8',
        stdio: ['ignore', 'pipe', 'pipe'],
      });
    } catch (e) {
      throw new Error(`could not inspect ${binary}: ${e.message}`);
    }
    if (!output.includes('LC_ID_DYLIB')) {
      throw new Error(
        `${parsed.frameworkName} is not a dynamic framework: ${binary}`,
      );
    }
    // It would crash the app at launch.
    if (fromSource && output.includes('/React.framework/')) {
      throw new Error(
        `${parsed.frameworkName} links the prebuilt React.framework, so it ` +
          'cannot be used while React Native is built from source: ' +
          binary,
      );
    }
    const frameworkRoot = path.join(
      parsed.path,
      slice.libraryIdentifier,
      slice.libraryPath,
    );
    const nested = walkFiles(frameworkRoot).find(file =>
      file.includes(`${path.sep}Frameworks${path.sep}`),
    );
    if (nested != null) {
      throw new Error(
        `${parsed.frameworkName} contains nested code that RN cannot manage: ${nested}`,
      );
    }
  }
}

/**
 * @type {(
 *   id: string,
 *   debugPath: string,
 *   releasePath: string,
 *   declaredFrameworkName: string | null | undefined,
 *   validateBinaries: boolean,
 *   fromSource: boolean,
 * ) => {
 *   id: string,
 *   frameworkName: string,
 *   executableName: string,
 *   linkage: 'dynamic',
 *   slices: Array<import('./spm-types').XcframeworkSlice>,
 * }}
 */
function validatePair(
  id,
  debugPath,
  releasePath,
  declaredFrameworkName,
  validateBinaries,
  fromSource,
) {
  const debug = parseXcframework(debugPath);
  const release = parseXcframework(releasePath);
  if (
    debug.frameworkName !== release.frameworkName ||
    debug.executableName !== release.executableName ||
    sliceShape(debug) !== sliceShape(release)
  ) {
    throw new Error(
      `flavored framework '${id}' has incompatible Debug and Release XCFrameworks`,
    );
  }
  if (
    declaredFrameworkName != null &&
    declaredFrameworkName !== debug.frameworkName
  ) {
    throw new Error(
      `flavored framework '${id}' declared '${declaredFrameworkName}' but contains '${debug.frameworkName}'`,
    );
  }
  // Headers and Swift module interfaces may legitimately differ between SDK
  // slices (for example device vs simulator generated `-Swift.h` files and
  // target-specific `.swiftinterface` names). `sliceShape` above already
  // guarantees a one-to-one slice mapping, so compare each Debug slice with
  // its matching Release slice instead of requiring every slice within one
  // XCFramework to be byte-identical.
  const debugHeaders = frameworkHeaderHashes(debug);
  const releaseHeaders = frameworkHeaderHashes(release);
  if (JSON.stringify(debugHeaders) !== JSON.stringify(releaseHeaders)) {
    throw new Error(
      `flavored framework '${id}' exposes different Debug and Release headers`,
    );
  }
  if (validateBinaries) {
    assertDynamicFramework(debug, fromSource);
    assertDynamicFramework(release, fromSource);
  }
  return {
    id,
    frameworkName: debug.frameworkName,
    executableName: debug.executableName,
    linkage: 'dynamic',
    slices: debug.slices,
  };
}

/** @type {(contents: string) => string} */
function transformReactModuleMap(contents) {
  if (!/framework\s+module\s+React\b/.test(contents)) {
    throw new Error('React module map does not declare framework module React');
  }
  return contents
    .replace(/framework\s+module\s+React\b/, 'module React')
    .replace(
      /(umbrella header|textual header|private header|header)\s+"([^"]+)"/g,
      (match, kind, header) =>
        `${kind} "${header.startsWith('React/') ? header : `React/${header}`}"`,
    );
}

/**
 * @type {(
 *   destination: string,
 *   populate: (temp: string) => void,
 * ) => void}
 */
function replaceDirectoryAtomically(destination, populate) {
  const temp = `${destination}.tmp-${process.pid}`;
  fs.rmSync(temp, {recursive: true, force: true});
  fs.mkdirSync(temp, {recursive: true});
  populate(temp);
  fs.rmSync(destination, {recursive: true, force: true});
  fs.renameSync(temp, destination);
}

/**
 * @type {(
 *   packageRoot: string,
 *   canonicalReact: import('./spm-types').ParsedXcframework,
 * ) => void}
 */
function stageReactHeadersTarget(packageRoot, canonicalReact) {
  const slice = canonicalReact.slices[0];
  const framework = path.join(
    canonicalReact.path,
    slice.libraryIdentifier,
    slice.libraryPath,
  );
  const sourceHeaders = path.join(framework, 'Headers');
  const sourceModuleMap = path.join(framework, 'Modules', 'module.modulemap');
  if (!fs.existsSync(sourceHeaders) || !fs.existsSync(sourceModuleMap)) {
    throw new Error(
      `React headers or module map missing from canonical framework ${framework}`,
    );
  }
  const destination = path.join(packageRoot, 'ReactHeadersTarget');
  const transformed = transformReactModuleMap(
    fs.readFileSync(sourceModuleMap, 'utf8'),
  );
  const expectedHash = crypto
    .createHash('sha256')
    .update(hashTrees([sourceHeaders]))
    .update(transformed)
    .digest('hex');
  const marker = path.join(destination, '.headers-hash');
  try {
    if (fs.readFileSync(marker, 'utf8') === `${expectedHash}\n`) {
      return;
    }
  } catch {}
  replaceDirectoryAtomically(destination, temp => {
    const include = path.join(temp, 'include');
    fs.mkdirSync(include, {recursive: true});
    fs.cpSync(sourceHeaders, path.join(include, 'React'), {
      recursive: true,
      dereference: true,
    });
    fs.writeFileSync(
      path.join(include, 'module.modulemap'),
      transformed,
      'utf8',
    );
    fs.writeFileSync(
      path.join(temp, 'empty.c'),
      'void RNReactHeadersAnchor(void) {}\n',
      'utf8',
    );
    fs.writeFileSync(path.join(temp, '.headers-hash'), `${expectedHash}\n`);
  });
}

/** @type {(sourcePackageRoot: string) => string} */
function sourceReactModuleMap(sourcePackageRoot) {
  return transformReactModuleMap(
    fs.readFileSync(
      path.join(
        sourcePackageRoot,
        'public-headers',
        'React.framework',
        'Modules',
        'module.modulemap',
      ),
      'utf8',
    ),
  );
}

/**
 * The ReactHeaders and ReactNativeHeaders targets of a source build: Clang
 * targets over the header trees that source-package.js stages from the sources.
 *
 * @type {(packageRoot: string, sourcePackageRoot: string) => void}
 */
function stageSourceHeaderTargets(packageRoot, sourcePackageRoot) {
  const publicHeaders = path.join(sourcePackageRoot, 'public-headers');
  const react = path.join(packageRoot, 'ReactHeadersTarget');
  ensureSymlink(
    path.join(publicHeaders, 'React.framework', 'Headers'),
    path.join(react, 'include', 'React'),
  );
  writeIfChanged(
    path.join(react, 'include', 'module.modulemap'),
    sourceReactModuleMap(sourcePackageRoot),
  );
  writeIfChanged(
    path.join(react, 'empty.c'),
    'void RNReactHeadersAnchor(void) {}\n',
  );
  const reactNative = path.join(packageRoot, REACT_NATIVE_HEADERS_TARGET_DIR);
  ensureSymlink(
    path.join(publicHeaders, 'ReactNativeHeaders'),
    path.join(reactNative, 'include'),
  );
  writeIfChanged(
    path.join(reactNative, 'empty.c'),
    'void RNReactNativeHeadersAnchor(void) {}\n',
  );
}

/** @type {(target: string, link: string) => void} */
function ensureSymlink(target, link) {
  try {
    if (fs.lstatSync(link).isSymbolicLink()) {
      const current = path.resolve(path.dirname(link), fs.readlinkSync(link));
      if (current === path.resolve(target)) {
        return;
      }
    }
  } catch {}
  const temp = `${link}.tmp-${process.pid}`;
  fs.rmSync(temp, {recursive: true, force: true});
  fs.mkdirSync(path.dirname(link), {recursive: true});
  fs.symlinkSync(target, temp);
  fs.rmSync(link, {recursive: true, force: true});
  fs.renameSync(temp, link);
}

/** @type {(target: string, link: string) => boolean} */
function symlinkPointsTo(target, link) {
  try {
    return (
      fs.lstatSync(link).isSymbolicLink() &&
      path.resolve(path.dirname(link), fs.readlinkSync(link)) ===
        path.resolve(target)
    );
  } catch {
    return false;
  }
}

/**
 * @type {(framework: import('./spm-types').StagedFramework) => {
 *   debug: {
 *     path: string,
 *     info: number,
 *     binaries: Array<{path: string, size: number, mtime: number}>,
 *   },
 *   release: {
 *     path: string,
 *     info: number,
 *     binaries: Array<{path: string, size: number, mtime: number}>,
 *   },
 * }}
 */
function sourceIdentity(framework) {
  /**
   * @type {{
   *   [key: string]: {
   *     path: string,
   *     info: number,
   *     binaries: Array<{path: string, size: number, mtime: number}>,
   *   },
   * }}
   */
  const identity = {};
  for (const flavor of FLAVORS) {
    const xcframeworkPath = framework.sourcePaths[flavor];
    identity[flavor] = {
      path: fs.realpathSync(xcframeworkPath),
      info: fs.statSync(path.join(xcframeworkPath, 'Info.plist')).mtimeMs,
      binaries: framework.slices.map(slice => {
        const binary = path.join(
          xcframeworkPath,
          slice.libraryIdentifier,
          slice.binaryPath,
        );
        const stat = fs.statSync(binary);
        return {path: slice.binaryPath, size: stat.size, mtime: stat.mtimeMs};
      }),
    };
  }
  return {
    debug: identity.debug,
    release: identity.release,
  };
}

/**
 * @type {(
 *   packageRoot: string,
 *   sources: ReadonlyArray<import('./spm-types').StagedFramework>,
 *   debugIndex: import('./spm-types').ArtifactIndex,
 *   stamp: string,
 *   manifestContents: string,
 *   fromSource: boolean,
 * ) => boolean}
 */
function publicationIsCurrent(
  packageRoot,
  sources,
  debugIndex,
  stamp,
  manifestContents,
  fromSource,
) {
  try {
    const pendingStamp = path.join(packageRoot, PENDING_ARTIFACT_STAMP);
    const currentStamp = fs.existsSync(pendingStamp)
      ? pendingStamp
      : path.join(packageRoot, '.artifact-stamp');
    if (
      fs.readFileSync(currentStamp, 'utf8') !== stamp ||
      fs.readFileSync(
        path.join(packageRoot, FLAVORED_FRAMEWORKS_MANIFEST),
        'utf8',
      ) !== manifestContents ||
      !fs.existsSync(
        fromSource
          ? path.join(packageRoot, REACT_NATIVE_HEADERS_TARGET_DIR, 'empty.c')
          : path.join(packageRoot, 'ReactHeadersTarget', '.headers-hash'),
      )
    ) {
      return false;
    }
    for (const flavor of FLAVORS) {
      for (const framework of sources) {
        if (
          !symlinkPointsTo(
            framework.sourcePaths[flavor],
            path.join(packageRoot, flavor, framework.artifactRelativePath),
          )
        ) {
          return false;
        }
      }
    }
    return invariantBinaryTargets(fromSource).every(name =>
      symlinkPointsTo(
        debugIndex[name].xcframeworkPath,
        path.join(packageRoot, `${name}.xcframework`),
      ),
    );
  } catch {
    return false;
  }
}

/** @type {(fromSource: boolean) => Array<string>} */
function invariantBinaryTargets(fromSource) {
  return INVARIANT_BINARY_TARGETS.filter(
    name => !fromSource || !BUILT_FROM_SOURCE.includes(name),
  );
}

/** @type {(staged: string, destination: string) => void} */
function publishDirectoryAtomically(staged, destination) {
  const previous = `${destination}.previous-${process.pid}`;
  fs.rmSync(previous, {recursive: true, force: true});
  const hadPrevious = fs.existsSync(destination);
  if (hadPrevious) {
    fs.renameSync(destination, previous);
  }
  try {
    fs.renameSync(staged, destination);
  } catch (error) {
    if (hadPrevious && !fs.existsSync(destination)) {
      fs.renameSync(previous, destination);
    }
    throw error;
  }
  fs.rmSync(previous, {recursive: true, force: true});
}

/** @type {(filePath: string, contents: string) => boolean} */
function writeIfChanged(filePath, contents) {
  try {
    if (fs.readFileSync(filePath, 'utf8') === contents) {
      return false;
    }
  } catch {}
  fs.mkdirSync(path.dirname(filePath), {recursive: true});
  fs.writeFileSync(filePath, contents, 'utf8');
  return true;
}

/**
 * @type {(
 *   appRoot: string,
 * ) => Array<import('./spm-types').PluginFlavoredFramework>}
 */
function readPluginFrameworks(appRoot) {
  const manifestPath = path.join(appRoot, PLUGIN_FRAMEWORKS_MANIFEST);
  if (!fs.existsSync(manifestPath)) {
    return [];
  }
  const parsed = readJson(manifestPath);
  if (!Array.isArray(parsed)) {
    throw new Error(`${PLUGIN_FRAMEWORKS_MANIFEST} must contain an array`);
  }
  /** @type {Array<import('./spm-types').PluginFlavoredFramework>} */
  const frameworks = [];
  for (const plugin of parsed) {
    if (
      plugin == null ||
      typeof plugin !== 'object' ||
      typeof plugin.id !== 'string' ||
      !/^[A-Za-z0-9_.-]+$/.test(plugin.id) ||
      typeof plugin.frameworkName !== 'string' ||
      plugin.linkage !== 'dynamic' ||
      plugin.flavors == null ||
      typeof plugin.flavors !== 'object' ||
      typeof plugin.flavors.debug !== 'string' ||
      typeof plugin.flavors.release !== 'string'
    ) {
      throw new Error(
        'plugin flavoredFrameworks entries require a stable id, frameworkName, ' +
          'linkage="dynamic", and absolute debug/release paths',
      );
    }
    frameworks.push({
      id: plugin.id,
      frameworkName: plugin.frameworkName,
      linkage: 'dynamic',
      flavors: {
        debug: plugin.flavors.debug,
        release: plugin.flavors.release,
      },
    });
  }
  return frameworks;
}

/**
 * Publishes build/xcframeworks. With `sourcePackageRoot`, the package that
 * source-package.js generated, React is built from source: it leaves the
 * frameworks the app links and embeds, and its headers come from the sources.
 *
 * @type {(opts: {
 *   appRoot: string,
 *   debugArtifactsDir: string,
 *   releaseArtifactsDir: string,
 *   validateBinaries?: boolean,
 *   sourcePackageRoot?: string | null | undefined,
 * }) => import('./spm-types').FlavoredFrameworksManifest}
 */
function prepareFlavoredFrameworks(opts) {
  const appRoot = path.resolve(opts.appRoot);
  const packageRoot = path.join(appRoot, 'build', 'xcframeworks');
  const debugIndex = readArtifactIndex(path.resolve(opts.debugArtifactsDir));
  const releaseIndex = readArtifactIndex(
    path.resolve(opts.releaseArtifactsDir),
  );
  const validateBinaries = opts.validateBinaries !== false;
  const {sourcePackageRoot} = opts;
  const fromSource = sourcePackageRoot != null;
  /** @type {Array<import('./spm-types').StagedFramework>} */
  const sources = [];
  /** @type {Set<string>} */
  const destinations = new Set();
  /** @type {Set<string>} */
  const frameworkIds = new Set();

  for (const builtin of BUILTIN_FRAMEWORKS) {
    if (fromSource && BUILT_FROM_SOURCE.includes(builtin.artifactName)) {
      // No plugin may bring its own.
      frameworkIds.add(builtin.id);
      destinations.add(builtin.artifactName);
      continue;
    }
    const debugEntry = debugIndex[builtin.artifactName];
    const releaseEntry = releaseIndex[builtin.artifactName];
    if (debugEntry == null || releaseEntry == null) {
      throw new Error(
        `both flavors must contain '${builtin.artifactName}' in artifacts.json`,
      );
    }
    const normalized = validatePair(
      builtin.id,
      path.resolve(debugEntry.xcframeworkPath),
      path.resolve(releaseEntry.xcframeworkPath),
      null,
      validateBinaries,
      fromSource,
    );
    const artifactRelativePath = `${builtin.artifactName}.xcframework`;
    if (destinations.has(normalized.frameworkName)) {
      throw new Error(
        `multiple flavored frameworks embed as ${normalized.frameworkName}.framework`,
      );
    }
    frameworkIds.add(normalized.id);
    destinations.add(normalized.frameworkName);
    sources.push({
      id: normalized.id,
      frameworkName: normalized.frameworkName,
      executableName: normalized.executableName,
      linkage: 'dynamic',
      slices: normalized.slices,
      artifactRelativePath,
      sourcePaths: {
        debug: path.resolve(debugEntry.xcframeworkPath),
        release: path.resolve(releaseEntry.xcframeworkPath),
      },
    });
  }

  for (const plugin of readPluginFrameworks(appRoot)) {
    if (
      plugin == null ||
      typeof plugin !== 'object' ||
      typeof plugin.id !== 'string' ||
      !/^[A-Za-z0-9_.-]+$/.test(plugin.id) ||
      typeof plugin.frameworkName !== 'string' ||
      plugin.linkage !== 'dynamic' ||
      plugin.flavors == null ||
      typeof plugin.flavors.debug !== 'string' ||
      typeof plugin.flavors.release !== 'string' ||
      !path.isAbsolute(plugin.flavors.debug) ||
      !path.isAbsolute(plugin.flavors.release)
    ) {
      throw new Error(
        'plugin flavoredFrameworks entries require a stable id, frameworkName, ' +
          'linkage="dynamic", and absolute debug/release paths',
      );
    }
    const normalized = validatePair(
      plugin.id,
      plugin.flavors.debug,
      plugin.flavors.release,
      plugin.frameworkName,
      validateBinaries,
      fromSource,
    );
    if (frameworkIds.has(normalized.id)) {
      throw new Error(`duplicate flavored framework id '${normalized.id}'`);
    }
    if (destinations.has(normalized.frameworkName)) {
      throw new Error(
        `multiple flavored frameworks embed as ${normalized.frameworkName}.framework`,
      );
    }
    frameworkIds.add(normalized.id);
    destinations.add(normalized.frameworkName);
    sources.push({
      id: normalized.id,
      frameworkName: normalized.frameworkName,
      executableName: normalized.executableName,
      linkage: 'dynamic',
      slices: normalized.slices,
      artifactRelativePath: `plugins/${plugin.id}.xcframework`,
      sourcePaths: {
        debug: plugin.flavors.debug,
        release: plugin.flavors.release,
      },
    });
  }

  for (const name of invariantBinaryTargets(fromSource)) {
    const debugEntry = debugIndex[name];
    const releaseEntry = releaseIndex[name];
    if (debugEntry == null || releaseEntry == null) {
      throw new Error(`both flavors must contain invariant target '${name}'`);
    }
    const debugHash = assertOneHash(
      `${name} Debug`,
      invariantHeadersHashes(debugEntry.xcframeworkPath),
    );
    const releaseHash = assertOneHash(
      `${name} Release`,
      invariantHeadersHashes(releaseEntry.xcframeworkPath),
    );
    if (debugHash !== releaseHash) {
      throw new Error(`${name} headers differ between Debug and Release`);
    }
  }

  /** @type {import('./spm-types').FlavoredFrameworksManifest} */
  const manifest = {
    version: 1,
    frameworks: sources.map(({sourcePaths, ...framework}) => framework),
  };
  const contents = `${JSON.stringify(manifest, null, 2)}\n`;
  const stampMaterial = JSON.stringify(
    sources.map(framework => ({
      id: framework.id,
      sourceIdentity: sourceIdentity(framework),
    })),
  );
  const stamp = `${crypto
    .createHash('sha256')
    .update(contents)
    .update(stampMaterial)
    .update(
      sourcePackageRoot != null
        ? sourcePackageRoot + sourceReactModuleMap(sourcePackageRoot)
        : '',
    )
    .digest('hex')}\n`;
  if (
    publicationIsCurrent(
      packageRoot,
      sources,
      debugIndex,
      stamp,
      contents,
      fromSource,
    )
  ) {
    return manifest;
  }

  const staged = `${packageRoot}.publish-${process.pid}`;
  fs.rmSync(staged, {recursive: true, force: true});
  fs.mkdirSync(staged, {recursive: true});
  try {
    for (const flavor of FLAVORS) {
      for (const framework of sources) {
        ensureSymlink(
          framework.sourcePaths[flavor],
          path.join(staged, flavor, framework.artifactRelativePath),
        );
      }
    }
    for (const name of invariantBinaryTargets(fromSource)) {
      ensureSymlink(
        debugIndex[name].xcframeworkPath,
        path.join(staged, `${name}.xcframework`),
      );
    }
    if (sourcePackageRoot != null) {
      stageSourceHeaderTargets(staged, sourcePackageRoot);
    } else {
      stageReactHeadersTarget(
        staged,
        parseXcframework(debugIndex.React.xcframeworkPath),
      );
    }
    writeIfChanged(path.join(staged, FLAVORED_FRAMEWORKS_MANIFEST), contents);
    writeIfChanged(path.join(staged, PENDING_ARTIFACT_STAMP), stamp);
    const existingPackage = path.join(packageRoot, 'Package.swift');
    if (fs.existsSync(existingPackage)) {
      fs.copyFileSync(existingPackage, path.join(staged, 'Package.swift'));
    }
    const existingStamp = path.join(packageRoot, '.artifact-stamp');
    if (fs.existsSync(existingStamp)) {
      fs.copyFileSync(existingStamp, path.join(staged, '.artifact-stamp'));
    }
    fs.mkdirSync(path.dirname(packageRoot), {recursive: true});
    publishDirectoryAtomically(staged, packageRoot);
  } finally {
    fs.rmSync(staged, {recursive: true, force: true});
  }
  return manifest;
}

/** @type {(appRoot: string) => boolean} */
function finalizeArtifactPublication(appRoot) {
  const packageRoot = path.join(path.resolve(appRoot), 'build', 'xcframeworks');
  const pending = path.join(packageRoot, PENDING_ARTIFACT_STAMP);
  if (!fs.existsSync(pending)) {
    return false;
  }
  const stamp = fs.readFileSync(pending, 'utf8');
  writeIfChanged(path.join(packageRoot, '.artifact-stamp'), stamp);
  fs.rmSync(pending, {force: true});
  return true;
}

/**
 * @type {(
 *   appRoot: string,
 * ) => import('./spm-types').FlavoredFrameworksManifest}
 */
function readFlavoredFrameworksManifest(appRoot) {
  const manifestPath = path.join(
    appRoot,
    'build',
    'xcframeworks',
    FLAVORED_FRAMEWORKS_MANIFEST,
  );
  if (!fs.existsSync(manifestPath)) {
    throw new Error(
      `${FLAVORED_FRAMEWORKS_MANIFEST} is missing; run npx react-native spm update`,
    );
  }
  const parsed = readJson(manifestPath);
  if (
    parsed == null ||
    typeof parsed !== 'object' ||
    parsed.version !== 1 ||
    !Array.isArray(parsed.frameworks)
  ) {
    throw new Error(`${FLAVORED_FRAMEWORKS_MANIFEST} has an invalid format`);
  }
  /** @type {Array<import('./spm-types').FlavoredFrameworkManifestEntry>} */
  const frameworks = [];
  for (const framework of parsed.frameworks) {
    if (
      framework == null ||
      typeof framework !== 'object' ||
      typeof framework.id !== 'string' ||
      typeof framework.frameworkName !== 'string' ||
      typeof framework.executableName !== 'string' ||
      framework.linkage !== 'dynamic' ||
      typeof framework.artifactRelativePath !== 'string' ||
      !Array.isArray(framework.slices)
    ) {
      throw new Error(`${FLAVORED_FRAMEWORKS_MANIFEST} has an invalid entry`);
    }
    const id = framework.id;
    const frameworkName = framework.frameworkName;
    const executableName = framework.executableName;
    const artifactRelativePath = framework.artifactRelativePath;
    const rawSlices = framework.slices;
    /** @type {Array<import('./spm-types').XcframeworkSlice>} */
    const slices = [];
    for (const slice of rawSlices) {
      if (
        slice == null ||
        typeof slice !== 'object' ||
        typeof slice.sdk !== 'string' ||
        typeof slice.platform !== 'string' ||
        (slice.variant != null && typeof slice.variant !== 'string') ||
        !Array.isArray(slice.architectures) ||
        typeof slice.libraryIdentifier !== 'string' ||
        typeof slice.libraryPath !== 'string' ||
        typeof slice.binaryPath !== 'string'
      ) {
        throw new Error(
          `${FLAVORED_FRAMEWORKS_MANIFEST} has an invalid XCFramework slice`,
        );
      }
      /** @type {Array<string>} */
      const architectures = [];
      for (const architecture of slice.architectures) {
        if (typeof architecture !== 'string') {
          throw new Error(
            `${FLAVORED_FRAMEWORKS_MANIFEST} has an invalid XCFramework architecture`,
          );
        }
        architectures.push(architecture);
      }
      const sdk = requireString(slice.sdk, 'XCFramework SDK');
      const platform = requireString(slice.platform, 'XCFramework platform');
      const variant = typeof slice.variant === 'string' ? slice.variant : null;
      const libraryIdentifier = requireString(
        slice.libraryIdentifier,
        'XCFramework library identifier',
      );
      const libraryPath = requireString(
        slice.libraryPath,
        'XCFramework library path',
      );
      const binaryPath = requireString(
        slice.binaryPath,
        'XCFramework binary path',
      );
      slices.push({
        sdk,
        platform,
        variant,
        architectures,
        libraryIdentifier,
        libraryPath,
        binaryPath,
      });
    }
    frameworks.push({
      id,
      frameworkName,
      executableName,
      linkage: 'dynamic',
      artifactRelativePath,
      slices,
    });
  }
  return {version: 1, frameworks};
}

module.exports = {
  BUILTIN_FRAMEWORKS,
  BUILT_FROM_SOURCE,
  FLAVORED_FRAMEWORKS_MANIFEST,
  REACT_NATIVE_HEADERS_TARGET_DIR,
  PENDING_ARTIFACT_STAMP,
  INVARIANT_BINARY_TARGETS,
  PLUGIN_FRAMEWORKS_MANIFEST,
  ensureSymlink,
  headersFolder,
  parseXcframework,
  readArtifactIndex,
  finalizeArtifactPublication,
  prepareFlavoredFrameworks,
  readFlavoredFrameworksManifest,
  readPluginFrameworks,
  sdkConditionForSlice,
  transformReactModuleMap,
  validatePair,
  writeIfChanged,
};
