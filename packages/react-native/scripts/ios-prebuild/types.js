/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

export type Platform = 'ios' | 'ios-simulator' | 'mac-catalyst';

export type Destination =
  'iOS' | 'iOS Simulator' | 'macOS,variant=Mac Catalyst';

export type BuildFlavor = 'Debug' | 'Release';

export type MavenSubGroup = 'hermes' | 'react';

export type PodSpecConfiguration = Readonly<
  | {
      name: string,
      headerPatterns: Array<string>,
      headerDir?: string,
      excludePatterns?: Array<string>,
      subSpecs?: ReadonlyArray<PodSpecConfiguration>,
      preservePaths?: Array<string>,
    }
  | {disabled: true},
>;

export type HeaderMap = {
  headerDir: string,
  specName: string,
  headers: {source: string, target: string}[],
};

export type SpecEntry = {
  relPath: string, // destination under the artifact's Headers root
  source: string, // repo-relative source file
  naturalPath: string, // canonical include identity (inventory key)
  // R11: when set, the destination is a one-line redirect shim
  // (`#import <redirectTo>`) instead of a copy of the source file.
  redirectTo?: string,
};

export type HeadersSpecPlan = {
  // React.xcframework -> React.framework/Headers (R1)
  react: Array<SpecEntry>,
  // ReactNativeHeaders.xcframework -> Headers (R2); deps namespaces are
  // added by the emitter from the deps artifact (not per-file here).
  reactNativeHeaders: Array<SpecEntry>,
  depsNamespaces: Array<string>,
  // R4: umbrella header list (React/-relative paths)
  umbrella: Array<string>,
  // R5: plain modules for ReactNativeHeaders' module.modulemap
  namespaceModules: {[ns: string]: Array<string>},
  // R13: the namespaceModules members declared `textual header`.
  textualNamespaceHeaders: Array<string>,
  // R10: per-namespace umbrella headers emitted into ReactNativeHeaders.
  namespaceUmbrellas: Array<{relPath: string, content: string}>,
  // R9: private headers added to the React module map (allowlist).
  privateReactHeaders: {modular: Array<string>, textual: Array<string>},
  // R12: React.framework headers declared `exclude header`.
  excludedReactHeaders: Array<string>,
  collisions: Array<string>,
};

export type Identity = {
  pod: string, // pod folder name in Headers/ (specName with '-' -> '_')
  spec: string, // (sub)spec name the header came from
  namespacedPath: string, // path inside the xcframework Headers/ dir
  source: string, // repo-relative path to the physical file
  bareAlias?: boolean, // synthetic root-level alias (React_RCTAppDelegate rule)
};

export type HeaderEntry = {
  naturalPath: string,
  identities: Array<Identity>,
  lang: 'objc' | 'objcxx' | 'cxx' | 'c',
  bucket: 'objc-modular-candidate' | 'objc-blocked' | 'objcxx' | 'cxx',
  includes: {
    internal: Array<{naturalPath: string, cxxGuarded: boolean}>,
    thirdParty: Array<{lib: string, token: string, cxxGuarded: boolean}>,
    hermes: Array<string>,
    system: Array<string>,
    std: Array<{token: string, cxxGuarded: boolean}>,
    metaInternal: Array<string>,
    otherPlatform: Array<string>,
    notShipped: Array<string>,
    unresolved: Array<string>,
    // Quoted includes that do not resolve to a shipped header. Fine inside the
    // framework binary's own compilation, but a consumer compiling the shipped
    // header hits "file not found" (source builds mask this via pod header
    // maps). Gated by the include-health ratchet (headers-verify.js).
    quotedNotShipped: Array<string>,
  },
};

export type AccessedAPIType = {
  NSPrivacyAccessedAPIType: string,
  NSPrivacyAccessedAPITypeReasons?: Array<string>,
  ...
};

export type PrivacyManifest = {
  NSPrivacyAccessedAPITypes?: Array<AccessedAPIType>,
  NSPrivacyCollectedDataTypes?: Array<unknown>,
  NSPrivacyTracking?: boolean,
  NSPrivacyTrackingDomains?: Array<string>,
  ...
};

export type StubSlice = {
  name: string, // human label
  sdk: string, // xcrun --sdk name
  targets: Array<string>, // clang -target triples (lipo'd when > 1)
};

export type TreeEntry =
  | {readonly kind: 'symlink', readonly target: string}
  | {readonly kind: 'copy', readonly source: string}
  | {readonly kind: 'contents', readonly contents: string};

// Keyed by path relative to the tree root, with `/` separators.
export type TreeEntries = Map<string, TreeEntry>;

export type SyncStats = {
  readonly written: number,
  readonly removed: number,
  readonly unchanged: number,
};

export type StageMode = 'symlink' | 'copy';

export type EntryOptions = {
  readonly mode: StageMode,
  // Built header tree whose stamped ReactNativeVersion.h replaces the
  // source tree's.
  readonly overlayDir?: ?string,
};

export type InternalHeaderSource = {
  // Folder relative to the react-native package root.
  readonly source: string,
  // Include prefix the folder's headers, subfolders included, are flattened
  // into. Without one, each folder keeps its source path.
  readonly namespace?: string,
};

export type HeaderFolder = {
  readonly source: string, // absolute
  readonly target: string, // relative to the header tree root
  readonly headers: ReadonlyArray<string>,
};

module.exports = {};
