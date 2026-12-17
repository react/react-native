/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

// Written into every folder syncTree owns. A folder without it is never
// pruned, so pointing a stage function at the wrong folder cannot delete it.
const STAGED_MARKER = '.rn-staged';
const STAGED_MARKER_CONTENTS =
  'Staged by React Native. Every run replaces the contents of this folder.\n';

/*::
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
*/

function lstatIfExists(filePath /*: string */) /*: ?fs.Stats */ {
  try {
    return fs.lstatSync(filePath);
  } catch (e) {
    if (e.code === 'ENOENT') {
      return null;
    }
    throw e;
  }
}

function isUpToDate(dest /*: string */, entry /*: TreeEntry */) /*: boolean */ {
  const stat = lstatIfExists(dest);
  if (stat == null) {
    return false;
  }
  switch (entry.kind) {
    case 'symlink':
      return stat.isSymbolicLink() && fs.readlinkSync(dest) === entry.target;
    case 'copy':
      return (
        stat.isFile() &&
        fs.readFileSync(dest).equals(fs.readFileSync(entry.source))
      );
    case 'contents':
      return (
        stat.isFile() &&
        fs.readFileSync(dest).equals(Buffer.from(entry.contents))
      );
  }
  return false;
}

function swapCase(name /*: string */) /*: string */ {
  return Array.from(name, c =>
    c === c.toLowerCase() ? c.toUpperCase() : c.toLowerCase(),
  ).join('');
}

// Asks the volume itself: the nearest folder whose name has letters is looked
// up under the opposite case.
function isCaseInsensitive(dir /*: string */) /*: boolean */ {
  for (let p = dir; p !== path.dirname(p); p = path.dirname(p)) {
    const name = path.basename(p);
    const swapped = swapCase(name);
    if (swapped !== name) {
      const other = lstatIfExists(path.join(path.dirname(p), swapped));
      return other != null && other.ino === fs.lstatSync(p).ino;
    }
  }
  return false;
}

function countFiles(filePath /*: string */) /*: number */ {
  if (!fs.lstatSync(filePath).isDirectory()) {
    return 1;
  }
  return fs
    .readdirSync(filePath)
    .reduce(
      (count, name) => count + countFiles(path.join(filePath, String(name))),
      0,
    );
}

function assertEntryPaths(entries /*: TreeEntries */) /*: void */ {
  for (const relPath of entries.keys()) {
    if (
      path.isAbsolute(relPath) ||
      path.normalize(relPath) !== relPath ||
      relPath === '.' ||
      relPath.split(path.sep).includes('..') ||
      relPath === STAGED_MARKER
    ) {
      throw new Error(`"${relPath}" is not a path syncTree can own`);
    }
  }
}

// The real path of `p`, which may not exist yet: its deepest existing
// ancestor is resolved and the rest appended.
function realPathOf(p /*: string */) /*: string */ {
  const missing /*: Array<string> */ = [];
  let existing = path.resolve(p);
  while (lstatIfExists(existing) == null) {
    missing.unshift(path.basename(existing));
    existing = path.dirname(existing);
  }
  return path.join(fs.realpathSync.native(existing), ...missing);
}

function isSameOrInside(
  child /*: string */,
  parent /*: string */,
) /*: boolean */ {
  const relPath = path.relative(parent, child);
  return (
    relPath === '' ||
    (!path.isAbsolute(relPath) && !relPath.split(path.sep).includes('..'))
  );
}

function assertSafeOutDir(
  outDir /*: string */,
  sourceRoots /*: ReadonlyArray<string> */,
) /*: void */ {
  const real = realPathOf(outDir);
  if (real === path.parse(real).root) {
    throw new Error(`Refusing to stage into ${outDir}: a filesystem root.`);
  }
  if (isSameOrInside(realPathOf(os.homedir()), real)) {
    throw new Error(
      `Refusing to stage into ${outDir}: it is or contains the home folder.`,
    );
  }
  for (const sourceRoot of sourceRoots) {
    const realSource = realPathOf(sourceRoot);
    if (isSameOrInside(real, realSource) || isSameOrInside(realSource, real)) {
      throw new Error(
        `Refusing to stage into ${outDir}: it overlaps the source folder ` +
          `${sourceRoot}, whose files a later run could delete.`,
      );
    }
  }
}

// Creates `root` or takes over an empty one; anything else must carry the
// marker of an earlier run.
function claimOutDir(root /*: string */) /*: void */ {
  // Follows a symlinked folder; the overlap guard already resolved it.
  const stat = lstatIfExists(root) != null ? fs.statSync(root) : null;
  if (stat == null) {
    fs.mkdirSync(root, {recursive: true});
  } else if (!stat.isDirectory()) {
    throw new Error(`Cannot stage into ${root}: it is not a folder.`);
  } else if (lstatIfExists(path.join(root, STAGED_MARKER)) != null) {
    return;
  } else if (fs.readdirSync(root).length > 0) {
    throw new Error(
      `Refusing to stage into ${root}: it is not empty and was not staged ` +
        `by React Native (no ${STAGED_MARKER}). Empty it or pick another folder.`,
    );
  }
  fs.writeFileSync(path.join(root, STAGED_MARKER), STAGED_MARKER_CONTENTS);
}

function writeEntry(dest /*: string */, entry /*: TreeEntry */) /*: void */ {
  fs.mkdirSync(path.dirname(dest), {recursive: true});
  switch (entry.kind) {
    case 'symlink':
      fs.symlinkSync(entry.target, dest);
      break;
    case 'copy':
      fs.copyFileSync(entry.source, dest);
      break;
    case 'contents':
      fs.writeFileSync(dest, entry.contents);
      break;
  }
}

/**
 * Writes `entries` into `outDir`, which must be missing or empty. For trees
 * built fresh and handed on, such as the xcframework compose stages: nothing
 * is pruned and no marker is left behind.
 */
function writeTree(
  outDir /*: string */,
  entries /*: TreeEntries */,
) /*: void */ {
  assertEntryPaths(entries);
  const root = path.resolve(outDir);
  fs.mkdirSync(root, {recursive: true});
  if (fs.readdirSync(root).length > 0) {
    throw new Error(`Cannot write a fresh tree into ${root}: it is not empty.`);
  }
  for (const [relPath, entry] of entries) {
    writeEntry(path.join(root, relPath), entry);
  }
}

/**
 * Makes `outDir` hold exactly `entries`: missing or different entries are
 * (re)written, anything else in `outDir` is removed, and entries that already
 * match are left alone so their mtimes survive. Leaving them alone is the
 * point: Xcode's incremental build tracks these trees.
 *
 * Because it deletes, it refuses an `outDir` that overlaps one of
 * `sourceRoots`, is a filesystem root, or is or contains the home folder, and
 * prunes only a folder it created, found empty, or marked on an earlier run.
 */
function syncTree(
  outDir /*: string */,
  entries /*: TreeEntries */,
  {sourceRoots} /*: {readonly sourceRoots: ReadonlyArray<string>} */,
) /*: SyncStats */ {
  assertEntryPaths(entries);
  assertSafeOutDir(outDir, sourceRoots);
  const root = path.resolve(outDir);
  claimOutDir(root);

  // A case-insensitive volume lists React/ and react/ as one folder, under
  // whichever spelling was created first.
  const key = isCaseInsensitive(fs.realpathSync.native(root))
    ? (relPath /*: string */) => relPath.toLowerCase()
    : (relPath /*: string */) => relPath;
  const wanted /*: Set<string> */ = new Set();
  const folders /*: Set<string> */ = new Set();
  // Every spelling an entry or folder name is wanted in. More than one is
  // possible for a folder (React/ and react/), and any of them is kept;
  // anything else is respelled.
  const spellings /*: Map<string, Set<string>> */ = new Map();
  const addSpelling = (relPath /*: string */) => {
    const names = spellings.get(key(relPath)) ?? new Set();
    names.add(path.basename(relPath));
    spellings.set(key(relPath), names);
  };
  for (const relPath of entries.keys()) {
    wanted.add(key(relPath));
    addSpelling(relPath);
    for (
      let dir = path.dirname(relPath);
      dir !== '.';
      dir = path.dirname(dir)
    ) {
      folders.add(key(dir));
      addSpelling(dir);
    }
  }

  let removed = 0;
  const prune = (relDir /*: string */) => {
    for (const dirent of fs.readdirSync(path.join(root, relDir), {
      withFileTypes: true,
    })) {
      const relPath = path.join(relDir, String(dirent.name));
      if (relPath === STAGED_MARKER) {
        continue;
      }
      const spelledAsWanted =
        spellings.get(key(relPath))?.has(String(dirent.name)) === true;
      // Dirents describe the link itself, so a symlinked folder is pruned as a
      // link and never followed.
      if (
        dirent.isDirectory() &&
        folders.has(key(relPath)) &&
        spelledAsWanted
      ) {
        prune(relPath);
      } else if (
        dirent.isDirectory() ||
        !wanted.has(key(relPath)) ||
        !spelledAsWanted
      ) {
        const stale = path.join(root, relPath);
        removed += countFiles(stale);
        fs.rmSync(stale, {recursive: true, force: true});
      }
    }
  };
  prune('');

  let written = 0;
  let unchanged = 0;
  for (const [relPath, entry] of entries) {
    const dest = path.join(root, relPath);
    if (isUpToDate(dest, entry)) {
      unchanged++;
      continue;
    }
    if (lstatIfExists(dest) != null) {
      fs.unlinkSync(dest);
    }
    writeEntry(dest, entry);
    written++;
  }

  return {written, removed, unchanged};
}

module.exports = {
  STAGED_MARKER,
  syncTree,
  writeTree,
};
