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

/*:: import type {TreeEntries} from '../file-tree'; */

const {STAGED_MARKER, syncTree, writeTree} = require('../file-tree');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('syncTree', () => {
  let tmp = '';
  let sources = '';
  let out = '';

  const writeSource = (name: string, contents: string): string => {
    const file = path.join(sources, name);
    fs.mkdirSync(path.dirname(file), {recursive: true});
    fs.writeFileSync(file, contents);
    return file;
  };

  const listTree = (dir: string): Array<string> =>
    fs
      .readdirSync(dir, {recursive: true})
      .map(String)
      .filter(rel => rel !== STAGED_MARKER)
      .sort();

  // Every test stages from `sources` into its sibling `out`.
  const sync = (entries: TreeEntries) =>
    syncTree(out, entries, {sourceRoots: [sources]});

  // Makes `out` a folder syncTree owns, before a test puts strays into it.
  const claimOut = () => sync(new Map());

  const mtimes = (dir: string): {[relPath: string]: number} =>
    Object.fromEntries(
      listTree(dir).map(rel => [
        rel,
        fs.lstatSync(path.join(dir, rel)).mtimeMs,
      ]),
    );

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'file-tree-test-'));
    sources = path.join(tmp, 'sources');
    out = path.join(tmp, 'out');
    fs.mkdirSync(sources);
  });

  afterEach(() => {
    jest.restoreAllMocks();
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('materializes symlinks, copies and generated contents', () => {
    const header = writeSource('React/RCTBridge.h', '// bridge\n');
    const strings = writeSource('en.lproj/Localizable.strings', '"a" = "b";\n');
    const entries: TreeEntries = new Map([
      ['React/RCTBridge.h', {kind: 'symlink', target: header}],
      ['Bundle/en.lproj/Localizable.strings', {kind: 'copy', source: strings}],
      ['Bundle/Info.plist', {kind: 'contents', contents: '<plist/>\n'}],
    ]);

    const stats = sync(entries);

    expect(stats).toEqual({written: 3, removed: 0, unchanged: 0});
    expect(fs.readlinkSync(path.join(out, 'React/RCTBridge.h'))).toBe(header);
    const copied = path.join(out, 'Bundle/en.lproj/Localizable.strings');
    expect(fs.lstatSync(copied).isSymbolicLink()).toBe(false);
    expect(fs.readFileSync(copied, 'utf8')).toBe('"a" = "b";\n');
    expect(fs.readFileSync(path.join(out, 'Bundle/Info.plist'), 'utf8')).toBe(
      '<plist/>\n',
    );
  });

  it('changes nothing on a second run with the same entries', () => {
    const header = writeSource('React/RCTBridge.h', '// bridge\n');
    const strings = writeSource('Localizable.strings', '"a" = "b";\n');
    const entries: TreeEntries = new Map([
      ['React/RCTBridge.h', {kind: 'symlink', target: header}],
      ['Bundle/Localizable.strings', {kind: 'copy', source: strings}],
      ['Bundle/Info.plist', {kind: 'contents', contents: '<plist/>\n'}],
    ]);
    sync(entries);
    const before = mtimes(out);
    const symlinkSync = jest.spyOn(fs, 'symlinkSync');
    const writeFileSync = jest.spyOn(fs, 'writeFileSync');
    const copyFileSync = jest.spyOn(fs, 'copyFileSync');

    const stats = sync(entries);

    expect(stats).toEqual({written: 0, removed: 0, unchanged: 3});
    expect(symlinkSync).not.toHaveBeenCalled();
    expect(writeFileSync).not.toHaveBeenCalled();
    expect(copyFileSync).not.toHaveBeenCalled();
    expect(mtimes(out)).toEqual(before);
  });

  it('retargets a symlink whose target changed', () => {
    const v1 = writeSource('v1/RCTBridge.h', '// v1\n');
    const v2 = writeSource('v2/RCTBridge.h', '// v2\n');
    sync(new Map([['RCTBridge.h', {kind: 'symlink', target: v1}]]));

    const stats = sync(
      new Map([['RCTBridge.h', {kind: 'symlink', target: v2}]]),
    );

    expect(stats).toEqual({written: 1, removed: 0, unchanged: 0});
    expect(fs.readlinkSync(path.join(out, 'RCTBridge.h'))).toBe(v2);
  });

  it('rewrites a copy or generated file whose bytes differ', () => {
    const source = writeSource('Localizable.strings', '"a" = "b";\n');
    const entries: TreeEntries = new Map([
      ['Localizable.strings', {kind: 'copy', source}],
      ['Info.plist', {kind: 'contents', contents: '<plist/>\n'}],
    ]);
    sync(entries);
    fs.writeFileSync(source, '"a" = "c";\n');
    fs.writeFileSync(path.join(out, 'Info.plist'), 'edited by hand\n');

    const stats = sync(entries);

    expect(stats).toEqual({written: 2, removed: 0, unchanged: 0});
    expect(fs.readFileSync(path.join(out, 'Localizable.strings'), 'utf8')).toBe(
      '"a" = "c";\n',
    );
    expect(fs.readFileSync(path.join(out, 'Info.plist'), 'utf8')).toBe(
      '<plist/>\n',
    );
  });

  it('replaces a symlink with a copy instead of writing through it', () => {
    const source = writeSource('Localizable.strings', '"a" = "b";\n');
    const elsewhere = writeSource('elsewhere.strings', '// keep\n');
    claimOut();
    fs.symlinkSync(elsewhere, path.join(out, 'Localizable.strings'));

    sync(new Map([['Localizable.strings', {kind: 'copy', source}]]));

    const dest = path.join(out, 'Localizable.strings');
    expect(fs.lstatSync(dest).isSymbolicLink()).toBe(false);
    expect(fs.readFileSync(dest, 'utf8')).toBe('"a" = "b";\n');
    expect(fs.readFileSync(elsewhere, 'utf8')).toBe('// keep\n');
  });

  it('removes entries that are no longer wanted, and their empty folders', () => {
    const kept = writeSource('React/RCTBridge.h', '');
    const dropped = writeSource('React/RCTOld.h', '');
    const nested = writeSource('Old/Deep/RCTGone.h', '');
    sync(
      new Map([
        ['React/RCTBridge.h', {kind: 'symlink', target: kept}],
        ['React/RCTOld.h', {kind: 'symlink', target: dropped}],
        ['Old/Deep/RCTGone.h', {kind: 'symlink', target: nested}],
      ]),
    );

    const stats = sync(
      new Map([['React/RCTBridge.h', {kind: 'symlink', target: kept}]]),
    );

    expect(stats).toEqual({written: 0, removed: 2, unchanged: 1});
    expect(listTree(out)).toEqual(['React', 'React/RCTBridge.h']);
  });

  it('removes files it did not write', () => {
    const kept = writeSource('RCTBridge.h', '');
    claimOut();
    fs.mkdirSync(path.join(out, 'Stray'), {recursive: true});
    fs.writeFileSync(path.join(out, 'Stray', 'notes.txt'), '');

    sync(new Map([['RCTBridge.h', {kind: 'symlink', target: kept}]]));

    expect(listTree(out)).toEqual(['RCTBridge.h']);
  });

  it('replaces a folder that stands where a file is wanted, and vice versa', () => {
    const header = writeSource('RCTBridge.h', '');
    claimOut();
    fs.mkdirSync(path.join(out, 'RCTBridge.h'), {recursive: true});
    fs.writeFileSync(path.join(out, 'React'), 'a file where a folder goes');

    sync(
      new Map([
        ['RCTBridge.h', {kind: 'symlink', target: header}],
        ['React/RCTView.h', {kind: 'symlink', target: header}],
      ]),
    );

    expect(fs.readlinkSync(path.join(out, 'RCTBridge.h'))).toBe(header);
    expect(fs.readlinkSync(path.join(out, 'React/RCTView.h'))).toBe(header);
  });

  it('is stable when two folders differ only in case', () => {
    // On a case-insensitive volume React/ and react/ are one folder, and it
    // lists under whichever spelling was created first.
    const a = writeSource('RCTImage.h', '');
    const b = writeSource('ImageManager.h', '');
    const entries: TreeEntries = new Map([
      ['React/RCTImage.h', {kind: 'symlink', target: a}],
      ['react/renderer/ImageManager.h', {kind: 'symlink', target: b}],
    ]);
    sync(entries);

    const stats = sync(entries);

    expect(stats).toEqual({written: 0, removed: 0, unchanged: 2});
    expect(
      fs.readlinkSync(path.join(out, 'react/renderer/ImageManager.h')),
    ).toBe(b);
  });

  it('does not follow a symlinked folder when pruning', () => {
    const header = writeSource('RCTBridge.h', '');
    const outside = path.join(tmp, 'outside');
    fs.mkdirSync(outside);
    fs.writeFileSync(path.join(outside, 'precious.h'), '');
    claimOut();
    fs.symlinkSync(outside, path.join(out, 'Linked'));

    sync(new Map([['RCTBridge.h', {kind: 'symlink', target: header}]]));

    expect(listTree(out)).toEqual(['RCTBridge.h']);
    expect(fs.existsSync(path.join(outside, 'precious.h'))).toBe(true);
  });

  it('respells an entry whose name differs only in case', () => {
    const header = writeSource('RCTBridge.h', '');
    sync(new Map([['react/rctbridge.h', {kind: 'symlink', target: header}]]));

    const stats = sync(
      new Map([['React/RCTBridge.h', {kind: 'symlink', target: header}]]),
    );

    expect(stats).toEqual({written: 1, removed: 1, unchanged: 0});
    expect(listTree(out)).toEqual(['React', 'React/RCTBridge.h']);
  });

  it('accepts a name that merely starts with two dots', () => {
    const header = writeSource('RCTBridge.h', '');

    sync(new Map([['..hidden.h', {kind: 'symlink', target: header}]]));

    expect(listTree(out)).toEqual(['..hidden.h']);
  });

  it.each(['../escape.h', '/abs.h', 'a/../b.h', 'a//b.h', STAGED_MARKER])(
    'rejects the entry path %s',
    relPath => {
      const header = writeSource('RCTBridge.h', '');

      expect(() =>
        sync(new Map([[relPath, {kind: 'symlink', target: header}]])),
      ).toThrow(/not a path syncTree can own/);
    },
  );

  describe('ownership', () => {
    it('marks a folder it creates and keeps the mark on later runs', () => {
      sync(new Map());
      const marker = path.join(out, STAGED_MARKER);
      const mtime = fs.statSync(marker).mtimeMs;

      sync(new Map());

      expect(fs.readdirSync(out)).toEqual([STAGED_MARKER]);
      expect(fs.statSync(marker).mtimeMs).toBe(mtime);
    });

    it('claims an existing empty folder', () => {
      fs.mkdirSync(out);

      sync(new Map([['Info.plist', {kind: 'contents', contents: '<plist/>'}]]));

      expect(fs.readdirSync(out).sort()).toEqual(
        [STAGED_MARKER, 'Info.plist'].sort(),
      );
    });

    it('refuses a non-empty folder it did not mark, touching nothing', () => {
      fs.mkdirSync(out);
      fs.writeFileSync(path.join(out, 'precious.txt'), 'keep');

      expect(() => sync(new Map())).toThrow(/not empty/);
      expect(fs.readdirSync(out)).toEqual(['precious.txt']);
    });

    it('refuses a file where the folder should be', () => {
      fs.writeFileSync(out, 'a file');

      expect(() => sync(new Map())).toThrow(/not a folder/);
      expect(fs.readFileSync(out, 'utf8')).toBe('a file');
    });
  });

  describe('refuses an output folder that could delete sources', () => {
    // Some of these point syncTree at / and the home folder. Every write is
    // stubbed to throw first, so a broken guard fails the test instead of
    // deleting anything.
    const refuse = (outDir: string, pattern: RegExp) => {
      const writes = [
        'rmSync',
        'unlinkSync',
        'mkdirSync',
        'writeFileSync',
        'symlinkSync',
        'copyFileSync',
      ].map(method =>
        jest.spyOn(fs, method).mockImplementation(() => {
          throw new Error(`test blocked fs.${method}`);
        }),
      );
      try {
        expect(() =>
          syncTree(outDir, new Map(), {sourceRoots: [sources]}),
        ).toThrow(pattern);
        for (const write of writes) {
          expect(write).not.toHaveBeenCalled();
        }
      } finally {
        jest.restoreAllMocks();
      }
    };

    it('that is a source root', () => {
      refuse(sources, /source/);
    });

    it('that contains a source root', () => {
      refuse(tmp, /source/);
    });

    it('that is inside a source root', () => {
      refuse(path.join(sources, 'React', 'staged'), /source/);
    });

    it('that names a source root in another letter case', () => {
      if (!fs.existsSync(path.join(tmp, 'SOURCES'))) {
        return;
      }
      refuse(path.join(tmp, 'SOURCES', 'staged'), /source/);
    });

    it('that reaches a source root through a symlink', () => {
      fs.symlinkSync(sources, path.join(tmp, 'alias'));
      refuse(path.join(tmp, 'alias', 'staged'), /source/);
    });

    it('that is a filesystem root', () => {
      refuse(path.parse(tmp).root, /filesystem root/);
    });

    it('that is or contains the home folder', () => {
      refuse(os.homedir(), /home folder/);
      refuse(path.dirname(os.homedir()), /home folder/);
    });
  });
});

describe('writeTree', () => {
  let tmp = '';

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'write-tree-test-'));
  });

  afterEach(() => {
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('writes the entries into an empty folder and nothing else', () => {
    writeTree(
      tmp,
      new Map([
        ['Modules/module.modulemap', {kind: 'contents', contents: 'm'}],
      ]),
    );

    expect(fs.readdirSync(tmp, {recursive: true}).map(String).sort()).toEqual([
      'Modules',
      'Modules/module.modulemap',
    ]);
  });

  it('refuses a folder that already has contents', () => {
    fs.writeFileSync(path.join(tmp, 'precious.txt'), 'keep');

    expect(() => writeTree(tmp, new Map())).toThrow(/not empty/);
  });
});
