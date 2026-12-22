/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

export type SwiftpmNameOutcome =
  'created' | 'inserted' | 'already-set' | 'skipped' | 'failed';

// User-authored, so values stay unknown and are validated where consumed.
export type SwiftpmConfig = {
  readonly name?: unknown,
  readonly dependencies?: unknown,
  readonly autolinkingPlugin?: unknown,
  readonly scaffold?: unknown,
  readonly modules?: unknown,
  readonly denyPlugins?: unknown,
  ...
};

// react-native.config.js entries have a user-defined shape, so we use an
// inexact object type and access properties dynamically.
export type RnConfig = {...};

// Where the app gets React Native's native code: the prebuilt React.xcframework,
// or a SwiftPM package that compiles the react-native package it installed.
export type CoreMode = 'prebuilt' | 'source';

export type SetupArgs = {
  action:
    | 'add'
    | 'update'
    | 'deinit'
    | 'sync'
    | 'codegen'
    | 'download'
    | 'scaffold'
    | null,
  version: string | null,
  // Whether to build React Native from source; null keeps the recorded mode.
  core: CoreMode | null,
  // Local two-flavor artifact source (advanced). The directory contains
  // `debug/` and `release/` cache slots, each with artifacts.json.
  artifacts: string | null,
  skipCodegen: boolean,
  // Overrides the autolinking config command; also settable via
  // RCT_SPM_AUTOLINKING_CONFIG_COMMAND.
  configCommand: Array<string> | null,
  // Artifact download policy: 'auto' fetches when missing, 'skip' never
  // fetches, 'force' clears the cache slot and re-downloads.
  downloadPolicy: 'auto' | 'skip' | 'force',
  // `add` target selection: which app target (when several) and which project.
  productName: string | null,
  xcodeprojPath: string | null,
  // `add`: run `pod deintegrate` before injecting. The Podfile is kept.
  deintegrate: boolean,
  // Skip the single remaining confirmation (the add/update dirty-pbxproj
  // warning). Non-TTY auto-proceeds regardless (git is the safety net).
  yes: boolean,
};

// What `spm add` wrote to the app's .gitignore, kept in the injection marker
// so `spm deinit` removes exactly that: whether it created the file, and every
// line it appended (header included), in order, across all `add` runs.
export type GitignoreRecord = {
  created: boolean,
  lines: Array<string>,
};

export type DownloadArgs = {
  version: string | null,
  flavor: string,
  core: CoreMode,
  output: string | null,
  coreTarball: string | null,
  headersTarball: string | null,
  depsTarball: string | null,
  depsHeadersTarball: string | null,
};

export type ResolvedArtifact = {
  url: string,
  version: string,
};

export type ProcessResult = {
  label: string,
  version: string,
  xcframeworkPath: string,
  url: string,
};

export type ArtifactResultEntry =
  | {
      name: string,
      error: void,
      label: string,
      version: string,
      xcframeworkPath: string,
      url: string,
    }
  | {name: string, error: string};

export type AutolinkingArgs = {
  appRoot: string,
  reactNativeRoot: string | null,
  autolinkingJson: string | null,
  output: string | null,
  xcframeworksPath: string | null,
  // Platform floor of every manifest this run writes; sanitized by parseArgs.
  iosDeploymentTarget: string,
  // Passed to the autolinking plugins; the generated manifests do not differ.
  core: CoreMode,
  // React Native C++ stable API macros (CXX_API_DEFINES) the app opted into;
  // defined in the synth packages of its spm.modules.
  cxxApiDefines: ReadonlyArray<string>,
};

export type SpmTarget = {
  name: string,
  path: string,
  exclude: Array<string>,
  publicHeadersPath: string | null,
  resources?: Array<string>,
  // Swift target names this target depends on (already toSwiftName()'d).
  // Emitted into the target's SPM `dependencies:` array so the compiler sees
  // the dependent target's headers / module map.
  spmTargetDependencies?: Array<string>,
  // Explicit allowlist of source files (paths relative to target.path).
  // Mirrors CocoaPods' `s.source_files`. When non-empty, the SPM target
  // declares `sources: [...]` and only these files are compiled — test dirs,
  // .js/.podspec/.md siblings, etc. can never sneak in. Null/empty means
  // fall back to SPM's default scan of target.path.
  sources?: ?Array<string>,
};

// Routing metadata kept alongside an SpmTarget in main(). Lives in a wrapper
// (not on SpmTarget) so the target type stays describable from the outside.
export type TargetEntry = {
  target: SpmTarget,
  origin: 'npm' | 'spmModule',
  // The dep's npm package name (origin 'npm' only). Used in the
  // missing-manifest error so the message names the package the developer
  // installed, not its derived Swift target name.
  npmName?: string,
  // The dep's checked-in package root (origin 'npm' only) — the directory that
  // holds its root `Package.swift` and `.react-native/` metadata. Threaded from
  // the autolinking model (`dep.root`) so the watch file can flag manifest edits
  // without walking up from the (possibly nested) target source dir.
  root?: string,
  // The podspec autolinking.json names (origin 'npm' only). The mixed-language
  // check must read the same podspec the scaffolder would.
  podspecPath?: ?string,
  // Filled in for npm-origin entries during the mirror step; consumed by the
  // synth-package emission step further down.
  mirrorReady?: ?{
    synthPkgDir: string,
    mirroredResources: ?Array<string>,
  },
};

// ---------------------------------------------------------------------------
// autolinking.json shape (output of @react-native-community/cli config).
// All fields are optional because the JSON is user-influenced; the consumer
// checks at runtime.
// ---------------------------------------------------------------------------
export type AutolinkingIosPlatform = {
  sourceDir?: ?string,
  podspecPath?: ?string,
  ...
};
// As parsed from autolinking.json — all fields optional because the JSON is
// user-influenced. main() validates and narrows to AutolinkedDep before use.
export type AutolinkingDepJson = {
  root?: ?string,
  platforms?: ?{ios?: ?AutolinkingIosPlatform, ...},
  ...
};
export type RawAutolinkingJson = {
  dependencies?: ?{[key: string]: AutolinkingDepJson},
  ...
};
// Validated/normalized dep — name and ios platform are guaranteed present.
// Produced from AutolinkingDepJson in main() and passed through
// expandSpmDependencies to autolinkingDepToSpmTarget.
export type AutolinkedDep = {
  name: string,
  root: string,
  platforms: {ios: AutolinkingIosPlatform, ...},
  // Resolved Swift target / module / headers-subdir name — the name the library
  // declares in `swiftpmConfig`, else its podspec's (see resolveSwiftName).
  // Populated by expandSpmDependencies — always present after expansion;
  // optional in the type so caller-side construction stays simple.
  swiftName?: string,
  // Where swiftName came from. Only a podspec-derived name is safe for the
  // scaffolder to record in the library's package.json.
  swiftNameSource?: 'config' | 'podspec' | 'npm',
  // Which podspec field named it ('podspec' source only), so `spm scaffold` can
  // report the choice it made between `header_dir` and `module_name`.
  swiftNamePodspecKey?: 'header_dir' | 'module_name' | 'name',
  // Populated by expandSpmDependencies from each dep's declared
  // `dependencies` array.
  spmDependencies?: Array<string>,
  ...
};

// CLI `config` output minimally typed for the bits we read in
// generate-spm-autolinking-config.js.
export type CliConfigJson = {
  root?: ?string,
  reactNativePath?: ?string,
  project?: ?{ios?: ?{sourceDir?: ?string, ...}, ...},
  ...
};

// Entry shape for an spmModule declared in react-native.config.js.
export type SpmModuleConfig = {
  name: string,
  path: string,
  exclude?: Array<string>,
  // Optional CocoaPods-style glob allowlist (analog of s.source_files).
  // When set, replaces auto source discovery for the module — only files
  // matching one of these patterns are passed to SPM via `sources:`.
  sources?: Array<string>,
};

// ---------------------------------------------------------------------------
// Inputs to the Swift emitters in generate-spm-autolinking.js.
// ---------------------------------------------------------------------------
export type NpmDepRef = {
  swiftName: string,
  // Path passed to .package(path:). Relative to autolinked/ (the aggregator's
  // dir). For in-place synth this is the dep's real source dir.
  packagePath?: string,
  // The npm package name (e.g. react-native-safe-area-context). Used by the
  // aggregator's eval-time missing-manifest guard to name the library a
  // developer installed (not its Swift target name).
  npmName?: string,
};

export type AggregatorInput = {
  npmDeps?: ReadonlyArray<NpmDepRef>,
  inlineTargets?: ReadonlyArray<SpmTarget>,
  hasReactDep?: boolean,
  // Relative path from the aggregator's dir (autolinking/) to
  // build/xcframeworks. Used for the inline-target ReactNative dep.
  xcframeworksRelPath?: ?string,
  // Autolinking-plugin contributions (Expo & other frameworks). Merged into
  // the aggregator's package deps + the AutolinkedAggregate target deps.
  pluginPackageDeps?: ReadonlyArray<PluginPackageDep>,
  pluginProductDeps?: ReadonlyArray<PluginProductDep>,
  iosDeploymentTarget?: ?string,
};

// --- Autolinking plugins (PREVIEW / unstable contract) ---

// A framework's plugin package dependency: local (path) or remote (url+version).
export type PluginPackageDep = {
  name: string,
  path?: string,
  url?: string,
  version?: string,
};

// A product the AutolinkedAggregate target should link.
export type PluginProductDep = {name: string, package: string};

// A generated source file (e.g. Expo's ExpoModulesProvider.swift) to register
// in the codegen package so it compiles.
export type PluginGeneratedSource = {path: string};

// A build-time shell phase for the app target — SwiftPM's missing analog of
// CocoaPods' `script_phase`. `id` is the stable ledger key and deterministic
// UUID seed (charset /^[@A-Za-z0-9_./-]+$/, so a scoped npm name works; `:` is
// excluded because the seed is `plugin:<id>`); `position` is normalized to 'end'
// by invokePlugins so consumers never re-derive the default.
export type PluginScriptPhase = {
  id: string,
  name: string,
  script: string,
  position: 'beforeCompile' | 'end',
  inputPaths?: Array<string>,
  outputPaths?: Array<string>,
  alwaysOutOfDate?: boolean,
};

// A plugin-declared dynamic XCFramework pair. RN validates both paths, stages
// immutable app-local slots, and links/embeds the selected framework outside
// SwiftPM.
export type PluginFlavoredFramework = {
  id: string,
  frameworkName: string,
  linkage: 'dynamic',
  flavors: {debug: string, release: string},
};

export type XcframeworkSlice = {
  sdk: string,
  platform: string,
  variant: ?string,
  architectures: Array<string>,
  libraryIdentifier: string,
  libraryPath: string,
  binaryPath: string,
};

export type ParsedXcframework = {
  path: string,
  frameworkName: string,
  executableName: string,
  slices: Array<XcframeworkSlice>,
};

export type FlavoredFrameworkManifestEntry = {
  id: string,
  frameworkName: string,
  executableName: string,
  linkage: 'dynamic',
  artifactRelativePath: string,
  slices: Array<XcframeworkSlice>,
};

export type FlavoredFrameworksManifest = {
  version: 1,
  frameworks: Array<FlavoredFrameworkManifestEntry>,
};

// How a plugin depends on React — the single source of truth so a plugin's
// own Package.swift doesn't re-derive RN's package path/identity/products.
// Local vs remote is distinguished by which keys are present:
//   - local:  {name, path (absolute), relPath (relative to outputDir)}
//   - remote: {name, url, version}
// `path` is absolute so it's correct no matter which subdir of outputDir the
// plugin writes its manifest into (the manifests are gitignored + regenerated).
export type ReactPackageRef =
  | {name: string, path: string, relPath?: string}
  | {name: string, url: string, version: string};

export type ReactDescriptor = {
  packageRef: ReactPackageRef,
  // The products a React-consuming target may depend on — the same set RN wires
  // into its own autolinked targets (parity), filtered to those resolvable this
  // run. Every listed product is safe to reference without guarding. Note
  // ReactAppHeaders lives in the separate, per-app React-GeneratedCode package.
  products: Array<{name: string, package: string}>,
};

// Context handed to every plugin. Includes the JS root (projectRoot) and the
// parsed autolinking data so a framework can scan the discovered deps.
export type PluginContext = {
  appRoot: string,
  projectRoot: string,
  reactNativeRoot: string,
  // Whether the app links the prebuilt React.framework or builds React Native
  // from source. In 'source', no plugin framework may link React.framework.
  core: CoreMode,
  autolinking: {readonly [key: string]: unknown},
  outputDir: string,
  // How to depend on React (package ref + product set); null only when there is
  // no resolvable React dependency at all.
  react: ?ReactDescriptor,
};

export type PluginResult = {
  packageDependencies: Array<PluginPackageDep>,
  productDependencies: Array<PluginProductDep>,
  generatedSources: Array<PluginGeneratedSource>,
  flavoredFrameworks: Array<PluginFlavoredFramework>,
  // Absolute paths (dirs or files) the Xcode auto-sync build phase should watch
  // for staleness, e.g. the plugin dep's own `Package.swift` and per-module
  // manifests. Folded into `.spm-sync-watch-paths` (or `.spm-sync-watch-absent`
  // while missing) by main().
  watchPaths: Array<string>,
  // Build-time shell phases for the app target, recorded to
  // `.spm-plugin-script-phases.json` by main() and injected by `spm add`/
  // `update`.
  scriptPhases: Array<PluginScriptPhase>,
};

export type SpmAutolinkingPlugin = (context: PluginContext) => ?{
  packageDependencies?: Array<PluginPackageDep>,
  productDependencies?: Array<PluginProductDep>,
  generatedSources?: Array<PluginGeneratedSource>,
  flavoredFrameworks?: Array<PluginFlavoredFramework>,
  watchPaths?: Array<string>,
  // `position` may be omitted here; invokePlugins normalizes it to 'end'.
  scriptPhases?: Array<{
    ...PluginScriptPhase,
    position?: 'beforeCompile' | 'end',
  }>,
};

export type DiscoveredPlugin = {
  depName: string,
  pluginPath: string,
  plugin: SpmAutolinkingPlugin,
};

export type SynthPackageSpec = {
  swiftName: string,
  exclude?: Array<string>,
  publicHeadersPath?: ?string,
  // Explicit allowlist of source paths (relative to `targetPath`). When
  // present and non-empty, the synth Package.swift emits `sources: [...]`
  // — SPM will only compile these files.
  sources?: ?Array<string>,
  spmDependencies?: Array<{swiftName: string}>,
  hasReactDep?: boolean,
  // Relative path (posix, from the synth dir <outputDir>/packages/<Name>) to
  // the app's React xcframeworks package and codegen package. Computed by the
  // caller at generation time — the synth holds no runtime discovery.
  reactNativePackagePath?: string,
  codegenPackagePath?: string,
  resources?: ?Array<string>,
  isDynamic?: boolean,
  targetPath?: string,
  // Fallback relative base for sibling synth packages when the caller does not
  // supply absolute paths (tests). Production uses siblingSynthAbsolutePaths.
  siblingPackageBaseRelative?: string,
  siblingSynthAbsolutePaths?: {[swiftName: string]: string},
  iosDeploymentTarget?: ?string,
  // React Native C++ stable API macros defined in the synth target.
  cxxApiDefines?: ReadonlyArray<string>,
};

export type GeneratePackageArgs = {
  appRoot: string,
  reactNativeRoot: string | null,
  version: string | null,
  debugArtifactsDir: string | null,
  releaseArtifactsDir: string | null,
  core: CoreMode,
  appName: string | null,
  targetName: string | null,
  sourcePath: string | null,
  iosVersion: string,
};

// A preprocessor define lifted from a podspec's pod_target_xcconfig
// (OTHER_CFLAGS `-D...` tokens + GCC_PREPROCESSOR_DEFINITIONS entries). `value`
// is null for a bare `-DNAME` (define with no value); `config` scopes the
// define to a build configuration (from `[config=*Debug*]`/`[config=*Release*]`
// xcconfig keys), null = unconditional. Emitted as SPM `.define(...)`.
export type PreprocessorDefine = {
  name: string,
  value: ?string,
  config: ?('debug' | 'release'),
};

// ---------------------------------------------------------------------------
// Scaffold types — for the `npx react-native spm scaffold` command that
// generates a `Package.swift` into `node_modules/<dep>/` for community RN
// libraries that don't ship SPM support. Inputs come from the dep's podspec
// (read via `pod ipc spec --format=json` when CocoaPods is available, or a
// regex fallback). The output Package.swift is treated as "self-managed" by
// the autolinker — see isSelfManagedPackage in generate-spm-autolinking.js.
// ---------------------------------------------------------------------------

// Flattened, subspec-merged view of a podspec — what the translation layer
// consumes. HEADER_SEARCH_PATHS / source globs are kept as raw strings;
// substitution of `$(PODS_TARGET_SRCROOT)` etc. happens during translation
// so the raw model stays portable.
export type PodspecModel = {
  name: string,
  version: string,
  sourceFiles: Array<string>,
  publicHeaderFiles: Array<string>,
  privateHeaderFiles: Array<string>,
  excludeFiles: Array<string>,
  headerMappingsDir: ?string,
  // Every subspec's header_mappings_dir (union). dirname() of each is added as
  // a header search path so `<namespace/...>` includes resolve from the
  // physical source tree (SPM has no header_mappings_dir copy step).
  headerMappingsDirs: Array<string>,
  headerDir: ?string,
  // What CocoaPods compiles the module as, and so what Swift and `@import`
  // consumers spell (`s.module_name`). Defaults to the pod name in CocoaPods;
  // null here when the podspec does not declare it.
  moduleName: ?string,
  frameworks: Array<string>,
  weakFrameworks: Array<string>,
  libraries: Array<string>,
  // Merged dependency name list. With pod-ipc, includes the deps materialized
  // by `install_modules_dependencies(s)` (React-Core, React-Fabric, ...).
  // Version constraints stripped — we only need the name to bucket.
  dependencies: Array<string>,
  compilerFlags: Array<string>,
  // Raw header-search-path entries from `pod_target_xcconfig['HEADER_SEARCH_PATHS']`.
  // May contain Xcode build setting placeholders like `$(PODS_TARGET_SRCROOT)`.
  headerSearchPaths: Array<string>,
  // Preprocessor defines lifted from pod_target_xcconfig OTHER_CFLAGS (`-D`
  // tokens) + GCC_PREPROCESSOR_DEFINITIONS (incl. per-config variants). Already
  // resolved by `pod ipc` (e.g. `-DWORKLETS_VERSION=#{package['version']}` →
  // `WORKLETS_VERSION=0.9.2`). Emitted as `.define(...)` on the SPM target.
  preprocessorDefines: Array<PreprocessorDefine>,
  // File paths or glob patterns the dep declares as bundled resources.
  resources: Array<string>,
  requiresArc: boolean,
  // Warnings collected during parsing — surfaced in the scaffold summary so
  // a user can spot fields that didn't translate cleanly (unknown env vars,
  // unrecognized $(...) tokens, etc.). Never throws on parse errors.
  warnings: Array<string>,
  // True when produced by the regex fallback rather than pod-ipc. Used to
  // emit a louder banner in the scaffold summary explaining that dependency
  // wiring may be incomplete.
  partial: boolean,
  // True when the podspec source calls `install_modules_dependencies(s)` —
  // RN's Podfile-side helper that injects the React-Core family. We strip that
  // helper before evaluating the spec (and the regex parser can't expand it),
  // so React-Core never surfaces in `dependencies`. The scaffolder treats this
  // flag as an implicit React-core dependency (a plain ObjC module using the
  // helper has no `codegenConfig` to key off).
  usesInstallModulesDependencies: boolean,
};

// Intermediate translation result — concrete data the Swift emitter consumes.
// Decouples podspec reading from SPM-specific shaping so each side can be
// tested in isolation.
export type SpmScaffoldSpec = {
  // Swift target / module name, as resolved by expandSpmDependencies.
  swiftName: string,
  // Source file paths relative to the dep root, ready for `sources: [...]`
  // emission after the `root/` wrapper-dir prefix is applied at emit time.
  sources: Array<string>,
  // Header search paths resolved to dep-root-relative form. Each entry
  // becomes `.headerSearchPath("<path>")` in cSettings + cxxSettings.
  headerSearchPaths: Array<string>,
  // Preprocessor defines (resolved by pod ipc) — emitted as `.define(...)` in
  // cSettings + cxxSettings, honoring any per-config scope.
  preprocessorDefines: Array<PreprocessorDefine>,
  // True when the target has ObjC(++) sources (.m/.mm). Drives emitting +
  // `-include`ing a prefix header that ambient-imports Foundation/UIKit (which
  // CocoaPods provides via a generated prefix.pch and SPM does not).
  needsObjCPrefix: boolean,
  // Bucketed dependency references — pre-computed by the translation layer.
  // `coreReactNative` is true when ANY React-* / RCT* / RCT-Folly / glog
  // dep is present (so we add React's invariant header products).
  // `siblingNames` are npm names that match other autolinked deps.
  // `siblingSwiftNames` carries each one's resolved Swift name (honoring the
  // sibling's `spm.name`); a sibling absent from it falls back to
  // toSwiftName(npmName) at emit time.
  coreReactNative: boolean,
  siblingNames: Array<string>,
  siblingSwiftNames?: {[npmName: string]: string},
  // Extra frameworks beyond the autolinker's default UIKit/Foundation/CoreGraphics
  // set. Merged with the defaults at emit time.
  extraFrameworks: Array<string>,
  weakFrameworks: Array<string>,
  // Compiler flags lifted from `s.compiler_flags`. Tokenized, ready for
  // `cxxSettings: [.unsafeFlags([...])]`.
  compilerFlags: Array<string>,
  // Public-headers strategy. `mappingsDir` (when set) drives publicHeadersPath
  // so the autolinker's centralized headers tree exposes `#import <SwiftName/...>`.
  publicHeadersPath: ?string,
  // Root-level headers (podspecs like `s.source_files = "*.{h,m,mm}"`) that the
  // scaffold writer mirrors into a generated include/<SwiftName>/ shim dir so
  // the CocoaPods header-map spelling `#import <SwiftName/Header.h>` resolves
  // for dependents (publicHeadersPath is then "include").
  namespacedShimHeaders: Array<string>,
  // File paths (relative to dep root) the emitter should declare as `.copy(...)`
  // resources on the target.
  resources: Array<string>,
  // Carried through from the PodspecModel; surfaced in the scaffold summary.
  warnings: Array<string>,
};

// Per-dep outcome from one scaffold run. The orchestrator returns an array
// of these so the CLI summary can print a structured table.
export type ScaffoldResult =
  | {
      depName: string,
      status: 'written',
      packageSwiftPath: string,
      warnings: Array<string>,
      // True when the dep's Package.swift already existed (a regen — slot
      // changed, --force, etc.); false on first-time scaffolds. The CLI
      // orchestrator prompts only for first-time scaffolds.
      previouslyExisted: boolean,
      // What became of `swiftpmConfig.name` in the library's package.json.
      // Absent when the name was not podspec-derived, so nothing was attempted.
      swiftpmName?: SwiftpmNameOutcome,
    }
  | {
      depName: string,
      status:
        | 'skipped-self-managed'
        | 'skipped-autogen'
        | 'skipped-scaffolder-marker'
        | 'skipped-no-ios'
        | 'skipped-no-podspec'
        | 'skipped-opt-out'
        | 'skipped-mixed-language'
        | 'skipped-is-react-native',
      reason: string,
    }
  | {
      depName: string,
      status: 'error',
      reason: string,
    };

export type AutolinkingConfigResult = {
  config: CliConfigJson,
  outputPath: string,
  rawJson: string,
};

export type ProgressCallback = (
  label: string,
  downloaded: number,
  total: number,
  speed: number,
  done: boolean,
  elapsed: number,
) => void;

export type ReadConfig = (root: string) => ?RnConfig;
export type ResolveDep = (name: string, fromRoot: string) => ?string;
// Where a resolved name came from: what the library declared, what its podspec
// says, or the npm-name guess. `podspecKey` narrows a podspec-sourced name to
// the field it was read from — `header_dir` and `module_name` can name the same
// library differently, and only one of them wins.
export type PodspecNameKey = 'header_dir' | 'module_name' | 'name';
export type ResolvedSwiftName = {
  name: string,
  source: 'config' | 'podspec' | 'npm',
  podspecKey?: PodspecNameKey,
};
// The podspec fields that name a library. A PodspecModel satisfies it.
export type PodspecFacts = {
  readonly name?: ?string,
  readonly moduleName?: ?string,
  readonly headerDir?: ?string,
  ...
};
export type ReadPodspec = (root: string, podspecPath: ?string) => ?PodspecFacts;
export type ReadSwiftpmConfig = (
  root: string,
  rnConfig: ?RnConfig,
) => ?SwiftpmConfig;
// Keyed by swiftNameKey, valued with the canonical spelling: a name that only
// differs from a reserved one in case or punctuation is not distinct enough for
// the build to keep the two apart.
export type ReservedNames = ReadonlyMap<string, string>;
export type ExpandSpmDependenciesOptions = {
  readConfig: ReadConfig,
  resolveDep: ResolveDep,
  readPodspec?: ?ReadPodspec,
  readSwiftpmConfig?: ?ReadSwiftpmConfig,
  // Names to reserve alongside RESERVED_SWIFT_NAMES, supplied by the caller
  // (remote mode relabels the RN package) since this module reads no config.
  extraReservedNames?: ?ReadonlyArray<string>,
};

export type ArtifactIndexEntry = {xcframeworkPath: string, url?: string};
export type ArtifactIndex = {[key: string]: ArtifactIndexEntry};
export type StagedFramework = {
  id: string,
  frameworkName: string,
  executableName: string,
  linkage: 'dynamic',
  artifactRelativePath: string,
  slices: Array<XcframeworkSlice>,
  sourcePaths: {debug: string, release: string},
};

export type CliRunnerResult = {
  stdout: string,
  stderr: string,
  exitCode: number,
};
export type CliRunner = (
  command: Array<string>,
  opts: {cwd: string},
) => CliRunnerResult;
export type GenerateAutolinkingConfigOptions = {
  projectRoot: string,
  configCommand?: Array<string>,
  cliRunner?: CliRunner,
};
export type GenerateAutolinkingConfigResult = {
  config: CliConfigJson,
  outputPath: string,
  rawJson: string,
};

export type ExtensionFilter = ReadonlySet<string>;

// Precise record of the build-setting edits injection made to ONE build config,
// written by versions that put the React build settings into project.pbxproj
// directly. Now only read back, so the next sync or deinit can reverse exactly
// those edits (and nothing the user already had).
export type BuildSettingChange = {
  configUuid: string,
  createdArrayKeys: Array<string>,
  appendedArrayValues: {[key: string]: Array<string>},
  createdScalars: Array<string>,
  // Scalars whose pre-injection value was replaced (key → original raw
  // value), e.g. a ${PODS_ROOT}-anchored REACT_NATIVE_PATH that dangles once
  // CocoaPods is deintegrated. Deinit restores the original.
  replacedScalars?: {[key: string]: string},
  // Array settings that existed as a SCALAR and were promoted to a `( … )`
  // array (key → the pre-injection raw value text, quotes included). Deinit
  // restores that value verbatim; removing the injected members would leave
  // the promoted array and its `"$(inherited)"` seed behind.
  promotedArrayScalars?: {[key: string]: string},
};
// An array field injection CREATED (rather than appended to a pre-existing
// one), so deinit removes the whole field and lands byte-identical.
export type CreatedArrayField = {container: 'project' | 'target', key: string};
// How the app configurations were based on the generated xcconfig. Deinit
// clears `baseConfigurationReference` only on these, and only while it still
// points at `fileRefUuid`. `includedByConfigUuids` keep a base of the user's
// own whose xcconfig #includes the generated one, so deinit keeps that file;
// markers written before it existed lack it. `removedPodsRootReactNativePath`
// is sticky and informational: deinit does not put that value back, because it
// resolves empty without CocoaPods.
export type XcconfigRecord = {
  fileRefUuid: string,
  configUuids: Array<string>,
  includedByConfigUuids?: Array<string>,
  removedPodsRootReactNativePath: boolean,
};
// A plugin-contributed source, normalized for pbxproj emission. `path` is
// SRCROOT-relative when under the app root, else absolute; `sourceTree` is the
// matching pbxproj token ('SOURCE_ROOT' or '"<absolute>"').
export type GeneratedSource = {
  path: string,
  name: string,
  sourceTree: string,
  fileType: string,
};
export type SpmGraph = {
  uniquePackages: Array<{packagePath: string, packageName: string}>,
  localPkgRefs: Array<{uuid: string, packagePath: string, comment: string}>,
  remotePkgRef: ?{
    uuid: string,
    url: string,
    version: string,
    identity: string,
    comment: string,
  },
  products: Array<{
    product: string,
    depUuid: string,
    buildFileUuid: string,
    pkgRefUuid: string,
    refComment: string,
  }>,
};
export type PbxEntryT = {
  uuid: string,
  comment: string,
  fields: {[key: string]: string},
};

// Everything the reader needs to follow a configuration's xcconfig. Without a
// srcRoot the xcconfig step is skipped (a caller with only pbxproj text).
export type XcconfigContext = {
  srcRoot: ?string,
  readFile: (absPath: string) => ?string,
};

export type RawSpec = {[key: string]: unknown};

export type EmitContext = {
  // Identifier embedded as a comment so SPM's manifest hash bumps when the
  // active xcframework slot changes (otherwise cached evaluations would
  // keep pointing at the prior slot's headers).
  cacheSlotLabel: ?string,
  // Remote SPM package mode (url/version/identity) — see remotePackageConfig.
  remote?: ?{url: string, version: string, identity: string},
  // Relative path (posix, from the dep's package dir) to the app's codegen
  // package (<appRoot>/build/generated/ios). Computed at scaffold time —
  // safe because the file is re-scaffolded per app/cache slot, and any
  // node_modules relayout implies a reinstall that drops the file anyway.
  codegenPackageDir?: ?string,
  // Relative path to the app's local xcframeworks package
  // (<appRoot>/build/xcframeworks). Only referenced when remote == null.
  localXcfwPackageDir?: ?string,
  iosDeploymentTarget?: ?string,
};
export type ScaffoldContext = {
  appRoot: string,
  projectRoot: string,
  reactNativeRoot: string,
  // Forces overwrite of files carrying the scaffolder marker. Files
  // WITHOUT the marker (user-edited, upstream-shipped) are never touched.
  force: boolean,
  // When true, no file is written — caller gets the would-be content and
  // can preview.
  dryRun: boolean,
  // Slot label (e.g. "0.87.0-nightly-20260513-6e262624f/debug") embedded as
  // a comment so SPM's manifest hash bumps on slot changes.
  cacheSlotLabel: ?string,
  // podspec-name → npm-name index over all autolinked deps, so pod-style
  // `s.dependency` names (e.g. "RNWorklets") wire to the right sibling.
  podToNpm?: Map<string, string>,
  // npm-name → resolved Swift name over all autolinked deps, so sibling
  // references honor each sibling's declared name.
  swiftNameByNpm?: Map<string, string>,
  remote: ?{url: string, version: string, identity: string},
  iosDeploymentTarget?: ?string,
};
export type ScaffoldAllOptions = {
  appRoot: string,
  projectRoot: string,
  reactNativeRoot: string,
  force?: boolean,
  dryRun?: boolean,
  cacheSlotLabel?: ?string,
  autolinkingJsonPath?: string,
  iosDeploymentTarget?: ?string,
  // npm dep names to skip entirely — used when the user declined the
  // confirmation prompt for first-time scaffolds. Skipped deps still
  // appear in the returned results array with status='skipped-opt-out'.
  skipDeps?: ReadonlyArray<string>,
};

// Any object whose body range is known — field accessors only need the body
// bounds, so they accept the richer shapes callers carry (e.g. app targets
// with a name, or buildSettings dicts) inexactly.
export type BodyRange = {bodyOpen: number, bodyClose: number, ...};

module.exports = {};
