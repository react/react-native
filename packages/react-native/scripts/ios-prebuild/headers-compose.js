/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow
 * @format
 */

/**
 * Headers compose — emits the headers-spec layout (rules R1–R8 in
 * headers-spec.js) into a React.xcframework and builds the headers-only
 * ReactNativeHeaders.xcframework beside it (pure-RN: the third-party deps
 * namespaces ship in the ReactNativeDependenciesHeaders sidecar instead —
 * see headers-xcframework.js). The prebuild path (xcframework.js) composes
 * before signing (R7); `ensureHeadersLayout()` applies the same emission to
 * an already-cached artifact and builds the deps sidecar from the slot's
 * deps headers. One projector, spec-driven, byte-identical output either
 * way.
 */

const {writeTree} = require('./file-tree');
const {
  collectLprojDirs,
  reactResourceEntries,
} = require('./framework-resources');
const {computeSpecPlan} = require('./headers-inventory');
const {DEPS_NAMESPACES} = require('./headers-spec');
const {
  reactFrameworkEntries,
  reactNativeHeadersEntries,
} = require('./headers-stage');
const {
  CATALYST_STUB_SLICE,
  DEFAULT_STUB_SLICES,
  buildDepsHeadersXcframework,
  composeHeadersOnlyXcframework,
} = require('./headers-xcframework');
const {execFileSync} = require('node:child_process');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

// APFS clonefile (-c) is a macOS-only cp flag; plain -R elsewhere (Linux CI
// exercises these paths through the jest integration tests).
const CP_FLAGS = process.platform === 'darwin' ? '-Rc' : '-R';

// Hash of the compose tooling itself. Folded into the freshness marker so a
// local edit to any of these scripts (which changes the composed output)
// forces a recompose even when the cached source xcframework is untouched —
// the Info.plist mtime alone can't catch that. Stable across fresh checkouts
// (content-based, not mtime-based). sha256 to avoid weak-hash lint.
//
// This list must contain every local sibling module headers-compose.js
// requires (i.e. every `require('./*.js')` above) — the guard test in
// __tests__/headers-compose-test.js enforces that by parsing this file's
// source and diffing it against this list, so an added require without a
// matching entry here fails the test instead of silently going stale.
/** @type {Array<string>} */
const COMPOSE_TOOLING_FILES = [
  'file-tree.js',
  'framework-resources.js',
  'headers-inventory.js',
  'headers-spec.js',
  'headers-stage.js',
  'headers-xcframework.js',
  'headers-compose.js',
];

/** @type {() => string} */
function composeToolingHash() {
  const hash = crypto.createHash('sha256');
  for (const name of COMPOSE_TOOLING_FILES) {
    hash.update(fs.readFileSync(path.join(__dirname, name)));
  }
  return hash.digest('hex');
}

/**
 * Emits the React.framework side of the spec (R1, R4, R6) into every slice
 * of an xcframework: Headers root = React/ hoisted to root + bare aliases,
 * generated umbrella + framework module map. Replaces each slice's Headers
 * and Modules. The xcframework's ROOT Headers/ (the CocoaPods header surface)
 * is left untouched.
 *
 * @type {(xcfwPath: string, plan: import('./types').HeadersSpecPlan, rnRoot: string, overlayDir?: string | null | undefined) => void}
 */
function emitReactFrameworkHeaders(xcfwPath, plan, rnRoot, overlayDir = null) {
  const stage = fs.mkdtempSync(
    path.join(path.dirname(xcfwPath), '.react-stage-'),
  );
  // Besides the header surface, the stage carries the resources the pods
  // baked into React.framework ship in source builds: one aggregated
  // PrivacyInfo.xcprivacy at the framework root, where Xcode's privacy report
  // picks it up, and RCTI18nStrings.bundle, which the framework-aware
  // RCTLocalizedString loader resolves via bundleForClass:.
  const resources = reactResourceEntries(rnRoot);
  writeTree(
    stage,
    new Map([
      ...reactFrameworkEntries(plan, rnRoot, {mode: 'copy', overlayDir}),
      ...resources,
    ]),
  );
  const stagedItems = fs.readdirSync(stage);

  // A slice is any entry carrying a React.framework. The framework as built by
  // xcodebuild -create-xcframework ships no Headers/ dir of its own — this
  // emission creates it (and replaces Modules), so detect by the framework, not
  // by a pre-existing Headers/.
  const slices = fs
    .readdirSync(xcfwPath)
    .filter(d => fs.existsSync(path.join(xcfwPath, d, 'React.framework')));

  // Staged once, cloned into every slice. Each staged item replaces the
  // slice's own; anything the stage lacks (say, a bundle without locales) is
  // left as the slice has it.
  for (const slice of slices) {
    const fwk = path.join(xcfwPath, slice, 'React.framework');
    for (const item of stagedItems) {
      fs.rmSync(path.join(fwk, item), {recursive: true, force: true});
      execFileSync('/bin/cp', [
        CP_FLAGS,
        path.join(stage, item),
        path.join(fwk, item),
      ]);
    }
  }
  fs.rmSync(stage, {recursive: true, force: true});
  const i18nLocales = collectLprojDirs(rnRoot).length;
  console.log(
    `headers-compose: React.framework spec layout -> ${slices.join(', ')} ` +
      `(${plan.react.length} headers, umbrella ${plan.umbrella.length}` +
      `${resources.has('PrivacyInfo.xcprivacy') ? ', +PrivacyInfo.xcprivacy' : ''}` +
      `${i18nLocales > 0 ? `, +RCTI18nStrings.bundle (${i18nLocales} locales)` : ''})`,
  );
}

/**
 * Builds ReactNativeHeaders.xcframework (R2, R5): a headers-only LIBRARY
 * xcframework (stub static archives — nothing embeds in apps) whose Headers
 * root carries every non-React RN namespace, plus module.modulemap with the
 * plain per-namespace modules. PURE-RN: the third-party deps namespaces ship
 * in the ReactNativeDependenciesHeaders sidecar built by the deps prebuild
 * (and by ensureHeadersLayout on the consumer side) — never here. SPM serves
 * its Headers automatically to dependents — no flags.
 *
 * @type {(outDir: string, plan: import('./types').HeadersSpecPlan, rnRoot: string, includeCatalyst?: boolean, hermesHeaders?: string | null | undefined, overlayDir?: string | null | undefined) => string}
 */
function buildReactNativeHeadersXcframework(
  outDir,
  plan,
  rnRoot,
  includeCatalyst = false,
  // Optional dir containing a `hermes/` namespace (Hermes public headers from
  // the hermes-ios tarball's destroot/include). Folded in as a textual
  // namespace so `<hermes/...>` resolves without per-library wiring. null
  // when unstaged — then `<hermes/...>` stays unavailable.
  hermesHeaders = null,
  overlayDir = null,
) {
  // ---- stage headers ----
  const stage = fs.mkdtempSync(path.join(outDir, '.rnh-stage-'));
  // Hermes public headers (separate source from the deps namespaces — they
  // come from the hermes-ios tarball, not ReactNativeDependencies). Vend only
  // the `hermes/` namespace; `jsi/` is already provided elsewhere, so copying
  // it here would double-vend.
  let hermesFolded = false;
  if (hermesHeaders != null) {
    const src = path.join(hermesHeaders, 'hermes');
    if (fs.existsSync(src)) {
      hermesFolded = true;
    } else {
      console.warn(
        `headers-compose: hermes headers missing at ${src} — the composed ` +
          'ReactNativeHeaders will NOT resolve <hermes/...>; a downstream ' +
          'build that imports Hermes headers will fail. Ensure the hermes-ios ' +
          "tarball's destroot/include was staged into the slot.",
      );
    }
  }
  writeTree(
    stage,
    reactNativeHeadersEntries(plan, rnRoot, {
      mode: 'copy',
      overlayDir,
      hermesHeaders: hermesFolded ? hermesHeaders : null,
    }),
  );

  // ---- compose (stub archives + create-xcframework) ----
  const slices = includeCatalyst
    ? [...DEFAULT_STUB_SLICES, CATALYST_STUB_SLICE]
    : DEFAULT_STUB_SLICES;
  const outXcfw = composeHeadersOnlyXcframework(
    outDir,
    'ReactNativeHeaders',
    stage,
    slices,
  );
  fs.rmSync(stage, {recursive: true, force: true});
  console.log(
    `headers-compose: ReactNativeHeaders.xcframework (${slices.map(s => s.name).join(', ')}) -> ${outXcfw} ` +
      `(${plan.reactNativeHeaders.length} RN headers, pure-RN` +
      `${hermesFolded ? ' + hermes' : ''}; ` +
      `${Object.keys(plan.namespaceModules).length} namespace modules)`,
  );
  return outXcfw;
}

/**
 * Ensures the headers-spec layout exists at `outDir`, composed from the cache
 * slot's artifacts: clones React.xcframework (APFS clonefile), strips the
 * stale signature (R7 — production signs after compose), emits the spec
 * layout into every slice, builds the pure-RN ReactNativeHeaders.xcframework
 * from the plan, and builds the ReactNativeDependenciesHeaders sidecar from
 * the slot's deps headers.
 *
 * Skips when the freshness marker matches the source artifact (same
 * realpath + Info.plist mtime) unless `force`. Any consumer with a cache slot
 * gets composed artifacts automatically — no published ReactNativeHeaders /
 * ReactNativeDependenciesHeaders required.
 *
 * @type {(artifactsDir: string, rnRoot: string, outDir: string, force?: boolean) => {reactXcfw: string, headersXcfw: string, depsHeadersXcfw: string}}
 */
function ensureHeadersLayout(artifactsDir, rnRoot, outDir, force = false) {
  const sourceXcfw = fs.realpathSync(
    path.join(artifactsDir, 'React.xcframework'),
  );
  const depsHeaders = path.join(
    artifactsDir,
    'ReactNativeDependencies.xcframework',
    'Headers',
  );
  // Hermes public headers staged into the slot by download-spm-artifacts
  // (the hermes-ios tarball ships them in destroot/include, which the
  // xcframework extraction otherwise discards). null when absent — then
  // ReactNativeHeaders composes without the hermes namespace.
  const hermesHeadersDir = path.join(artifactsDir, 'hermes-headers');
  const hermesHeaders = fs.existsSync(path.join(hermesHeadersDir, 'hermes'))
    ? hermesHeadersDir
    : null;
  const reactXcfw = path.join(outDir, 'React.xcframework');
  const headersXcfw = path.join(outDir, 'ReactNativeHeaders.xcframework');
  const depsHeadersXcfw = path.join(
    outDir,
    'ReactNativeDependenciesHeaders.xcframework',
  );
  const markerPath = path.join(outDir, '.composed-from');

  const sourceStat = fs.statSync(path.join(sourceXcfw, 'Info.plist'));
  // Fold the hermes-headers presence into the marker so a slot that gains
  // staged hermes headers (e.g. after a tooling upgrade re-downloads them)
  // recomposes instead of reusing a hermes-less ReactNativeHeaders. The
  // compose-tooling hash makes a local edit to headers-{inventory,spec,compose}
  // recompose too (the source xcframework's Info.plist mtime can't detect that).
  const marker = `${sourceXcfw}\n${sourceStat.mtimeMs}\n${hermesHeaders ?? 'no-hermes'}\ntooling:${composeToolingHash()}\n`;
  if (
    !force &&
    fs.existsSync(reactXcfw) &&
    fs.existsSync(headersXcfw) &&
    fs.existsSync(depsHeadersXcfw) &&
    fs.existsSync(markerPath) &&
    fs.readFileSync(markerPath, 'utf8') === marker
  ) {
    return {reactXcfw, headersXcfw, depsHeadersXcfw};
  }

  console.log(
    `headers-compose: composing layout from ${path.basename(artifactsDir)} slot...`,
  );
  fs.rmSync(reactXcfw, {recursive: true, force: true});
  fs.rmSync(markerPath, {force: true});
  fs.mkdirSync(outDir, {recursive: true});
  execFileSync('/bin/cp', [CP_FLAGS, sourceXcfw, reactXcfw]);
  fs.rmSync(path.join(reactXcfw, '_CodeSignature'), {
    recursive: true,
    force: true,
  });

  const plan = computeSpecPlan(rnRoot);
  emitReactFrameworkHeaders(reactXcfw, plan, rnRoot);
  buildReactNativeHeadersXcframework(
    outDir,
    plan,
    rnRoot,
    false,
    hermesHeaders,
  );
  // The deps sidecar (like ReactNativeHeaders here) skips the catalyst slice
  // on the consumer repackage path to stay fast.
  buildDepsHeadersXcframework(
    outDir,
    depsHeaders,
    plan.depsNamespaces,
    DEFAULT_STUB_SLICES,
  );
  fs.writeFileSync(markerPath, marker);
  return {reactXcfw, headersXcfw, depsHeadersXcfw};
}

module.exports = {
  computeSpecPlan,
  emitReactFrameworkHeaders,
  buildReactNativeHeadersXcframework,
  ensureHeadersLayout,
  DEPS_NAMESPACES,
  COMPOSE_TOOLING_FILES,
  composeToolingHash,
};
