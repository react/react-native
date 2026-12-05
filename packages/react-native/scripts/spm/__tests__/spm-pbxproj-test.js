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

const {
  addArrayMembers,
  addArrayStringValues,
  commentSafe,
  ensureScalarField,
  findApplicationTargets,
  findField,
  findObjectByUuid,
  findProjectObject,
  generateUUID,
  insertObjectsIntoSection,
  namespacedUUID,
  quoteIfNeeded,
  removeArrayMembersByUuid,
  removeArrayStringValues,
  removeCocoaPodsIntegration,
  removeDanglingJavaScriptCoreRef,
  removeEmptyPodsGroup,
  removeField,
  removeObjectByUuid,
  scanToClose,
  serializeEntry,
  setScalarField,
  uuidsInArray,
} = require('../spm-pbxproj');
const fs = require('node:fs');
const path = require('node:path');

const PLAIN_PBXPROJ = fs.readFileSync(
  path.join(__dirname, '__fixtures__', 'plain-app.pbxproj'),
  'utf8',
);

// The app target's Debug buildSettings dict, as a body range.
function targetDebugDict(text) {
  const cfg = findObjectByUuid(text, 'AA0000000000000000000901');
  const bs = findField(text, cfg, 'buildSettings');
  return {uuid: 'x', bodyOpen: bs.valueStart, bodyClose: bs.tokenEnd - 1};
}

// Delimiter balance, checked with the module's own quote-aware scanner: the
// outermost `{` must close on the file's last `}`.
function isBalanced(text) {
  return scanToClose(text, text.indexOf('{')) === text.lastIndexOf('}');
}

// ---------------------------------------------------------------------------
// generateUUID
// ---------------------------------------------------------------------------

describe('generateUUID', () => {
  it('produces a 24-character uppercase hex string', () => {
    const result = generateUUID('test-seed');
    expect(result).toMatch(/^[0-9A-F]{24}$/);
  });

  it('is deterministic', () => {
    expect(generateUUID('same')).toBe(generateUUID('same'));
  });

  it('produces different results for different seeds', () => {
    expect(generateUUID('seed-a')).not.toBe(generateUUID('seed-b'));
  });
});

// ---------------------------------------------------------------------------
// quoteIfNeeded
// ---------------------------------------------------------------------------

describe('quoteIfNeeded', () => {
  it.each([
    ['foo.bar/baz', 'foo.bar/baz'],
    ['foo bar', '"foo bar"'],
    ['a\\b', '"a\\\\b"'],
    ['a"b', '"a\\"b"'],
    ['<group>', '"<group>"'],
    ['a\nb', '"a\\nb"'],
    // A literal CR or tab inside a quoted value is legal, but Xcode rewrites it
    // to its escape on the next save — a spurious diff in the user's repo. A
    // plugin `script` with CRLF line endings is the way one gets in.
    ['a\r\nb', '"a\\r\\nb"'],
    ['a\tb', '"a\\tb"'],
  ])('quoteIfNeeded(%j) => %j', (input, expected) => {
    expect(quoteIfNeeded(input)).toBe(expected);
  });
});

// ---------------------------------------------------------------------------
// commentSafe — a pbxproj `/* … */` comment is cosmetic (Xcode regenerates it
// from the object's fields), so nothing a scanner could read as structure is
// allowed to reach one.
// ---------------------------------------------------------------------------

describe('commentSafe', () => {
  it.each([
    ['Sync SPM Autolinking', 'Sync SPM Autolinking'],
    ['Générer la config 📦', 'Générer la config 📦'],
    ['Bad */ = { x', 'Bad x'],
    ['A , B', 'A B'],
    ['He said "hi', 'He said hi'],
    ['A\tB', 'A B'],
    ['a\r\nb', 'a b'],
    ['Copy A/B', 'Copy A B'],
    ['*/*', ''],
    ['  padded  ', 'padded'],
  ])('commentSafe(%j) => %j', (input, expected) => {
    expect(commentSafe(input)).toBe(expected);
  });

  it('is stable under repetition (so a re-sync stays byte-identical)', () => {
    const once = commentSafe('Bad */ = {  x,  y');
    expect(commentSafe(once)).toBe(once);
  });
});

// ---------------------------------------------------------------------------
// Surgical-edit toolkit (in-place injection primitives)
// ---------------------------------------------------------------------------

describe('namespacedUUID', () => {
  it('is deterministic and 24-hex', () => {
    const a = namespacedUUID('ROOT', 'sec', 'id');
    expect(a).toMatch(/^[0-9A-F]{24}$/);
    expect(namespacedUUID('ROOT', 'sec', 'id')).toBe(a);
  });

  it('differs by root, section, id, and salt', () => {
    const base = namespacedUUID('ROOT', 'sec', 'id');
    expect(namespacedUUID('OTHER', 'sec', 'id')).not.toBe(base);
    expect(namespacedUUID('ROOT', 'other', 'id')).not.toBe(base);
    expect(namespacedUUID('ROOT', 'sec', 'other')).not.toBe(base);
    expect(namespacedUUID('ROOT', 'sec', 'id', '2')).not.toBe(base);
  });
});

describe('scanToClose', () => {
  it('matches braces and parens, skipping quoted delimiters', () => {
    const t = 'x = { a = ("a)b"); };';
    const open = t.indexOf('{');
    expect(t[scanToClose(t, open)]).toBe('}');
    const paren = t.indexOf('(');
    // The ")" inside the quoted string must not close the paren early.
    expect(scanToClose(t, paren)).toBe(t.indexOf(');') + 0);
  });
});

describe('findObjectByUuid / findField', () => {
  it('locates an object body and reads scalar + array fields', () => {
    const target = findApplicationTargets(PLAIN_PBXPROJ)[0];
    expect(target.name).toBe('MyApp');
    const obj = findObjectByUuid(PLAIN_PBXPROJ, target.uuid);
    expect(obj).not.toBeNull();
    const productType = findField(PLAIN_PBXPROJ, obj, 'productType');
    expect(productType.value).toContain('application');
    const buildPhases = findField(PLAIN_PBXPROJ, obj, 'buildPhases');
    expect(uuidsInArray(buildPhases.value).size).toBe(3);
  });

  it('returns null for an absent field', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    expect(findField(PLAIN_PBXPROJ, project, 'packageReferences')).toBeNull();
  });
});

describe('addArrayMembers', () => {
  it('creates an absent array field after the body open', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const out = addArrayMembers(PLAIN_PBXPROJ, project, 'packageReferences', [
      {uuid: 'CAFE0000000000000000CAFE', comment: 'ref'},
    ]);
    expect(out).toMatch(/packageReferences = \(/);
    expect(out).toContain('CAFE0000000000000000CAFE /* ref */');
  });

  it('appends to and dedupes an existing array', () => {
    const target = findApplicationTargets(PLAIN_PBXPROJ)[0];
    const member = [{uuid: 'AA0000000000000000000301'}]; // already in buildPhases
    const out = addArrayMembers(PLAIN_PBXPROJ, target, 'buildPhases', member);
    // Dedup: no second occurrence added.
    expect(out.match(/AA0000000000000000000301/g)).toHaveLength(
      PLAIN_PBXPROJ.match(/AA0000000000000000000301/g).length,
    );
  });

  it('prepends when requested', () => {
    const target = findApplicationTargets(PLAIN_PBXPROJ)[0];
    const out = addArrayMembers(
      PLAIN_PBXPROJ,
      target,
      'buildPhases',
      [{uuid: 'BEEF0000000000000000BEEF', comment: 'First'}],
      {prepend: true},
    );
    const firstIdx = out.indexOf('BEEF0000000000000000BEEF');
    const sourcesIdx = out.indexOf('AA0000000000000000000301 /* Sources */');
    expect(firstIdx).toBeLessThan(sourcesIdx);
  });
});

describe('addArrayStringValues', () => {
  it('creates an array seeded with $(inherited)', () => {
    const out = addArrayStringValues(
      PLAIN_PBXPROJ,
      targetDebugDict(PLAIN_PBXPROJ),
      'OTHER_LDFLAGS',
      ['"-ObjC"'],
    );
    expect(out).toMatch(/OTHER_LDFLAGS = \(/);
    expect(out).toContain('"$(inherited)"');
    expect(out).toContain('"-ObjC"');
  });

  it('promotes an existing scalar to an array, preserving the old value', () => {
    const scalar = PLAIN_PBXPROJ.replace(
      'PRODUCT_NAME = "$(TARGET_NAME)";',
      'OTHER_LDFLAGS = "-lz"; PRODUCT_NAME = "$(TARGET_NAME)";',
    );
    const out = addArrayStringValues(
      scalar,
      targetDebugDict(scalar),
      'OTHER_LDFLAGS',
      ['"-ObjC"'],
    );
    expect(out).toMatch(/OTHER_LDFLAGS = \(/);
    expect(out).toContain('"-lz"');
    expect(out).toContain('"-ObjC"');
  });

  // Xcode writes the seed quoted, but the unquoted form is just as valid and
  // appears in hand-edited projects. Both are the same value to the build
  // system, so neither may be re-emitted alongside the seed.
  it.each(['"$(inherited)"', '$(inherited)'])(
    'promotes a bare %s scalar without emitting the seed twice',
    priorValue => {
      const scalar = PLAIN_PBXPROJ.replace(
        'PRODUCT_NAME = "$(TARGET_NAME)";',
        `OTHER_LDFLAGS = ${priorValue}; PRODUCT_NAME = "$(TARGET_NAME)";`,
      );
      const out = addArrayStringValues(
        scalar,
        targetDebugDict(scalar),
        'OTHER_LDFLAGS',
        ['"-ObjC"'],
      );
      const members = /OTHER_LDFLAGS = \(\n([\s\S]*?)\t+\);/
        .exec(out)[1]
        .split('\n')
        .map(line => line.trim().replace(/,$/, ''))
        .filter(member => member.length > 0);
      // The scalar's value IS the seed the array is created with.
      expect(members).toEqual(['"$(inherited)"', '"-ObjC"']);
    },
  );

  it('promotes an empty scalar without emitting a bare `,` member', () => {
    const scalar = PLAIN_PBXPROJ.replace(
      'PRODUCT_NAME = "$(TARGET_NAME)";',
      'OTHER_LDFLAGS =   ; PRODUCT_NAME = "$(TARGET_NAME)";',
    );
    const out = addArrayStringValues(
      scalar,
      targetDebugDict(scalar),
      'OTHER_LDFLAGS',
      ['"-ObjC"'],
    );
    const block = /OTHER_LDFLAGS = \(\n([\s\S]*?)\t+\);/.exec(out)[1];
    // Asserted on the raw block: a member list filtered for emptiness (as the
    // test above does) would hide the malformed element this guards against.
    expect(block.split('\n').filter(line => /^\s*,$/.test(line))).toEqual([]);
    expect(block).toContain('"-ObjC"');
  });

  it('dedups by EXACT token, not substring (adds "-ObjC" even when "-ObjCFoo" is present)', () => {
    const withArray = PLAIN_PBXPROJ.replace(
      'PRODUCT_NAME = "$(TARGET_NAME)";',
      'OTHER_LDFLAGS = ("-ObjCFoo", ); PRODUCT_NAME = "$(TARGET_NAME)";',
    );
    const out = addArrayStringValues(
      withArray,
      targetDebugDict(withArray),
      'OTHER_LDFLAGS',
      ['"-ObjC"'],
    );
    // A substring check would have seen "-ObjC" inside "-ObjCFoo" and skipped it.
    expect(out).toContain('"-ObjC"');
    expect(out).toContain('"-ObjCFoo"');
  });

  it('does not re-add an exact existing member', () => {
    const withArray = PLAIN_PBXPROJ.replace(
      'PRODUCT_NAME = "$(TARGET_NAME)";',
      'OTHER_LDFLAGS = ("-ObjC", ); PRODUCT_NAME = "$(TARGET_NAME)";',
    );
    const out = addArrayStringValues(
      withArray,
      targetDebugDict(withArray),
      'OTHER_LDFLAGS',
      ['"-ObjC"'],
    );
    expect((out.match(/"-ObjC"/g) || []).length).toBe(1);
  });
});

// Xcode writes array build settings multi-line, but hand-edited projects and
// other generators (XcodeGen, Tuist) emit compact one-line ones. Members must
// land INSIDE the array whatever its shape, and `deinit` must be able to take
// them back out again — hence the byte-identical add→remove round trip.
describe('array build settings of every written shape', () => {
  const NEW = '"/new"';

  // Seed `OTHER_LDFLAGS = <value>;` into the app target's Debug config.
  function withValue(value) {
    return PLAIN_PBXPROJ.replace(
      '\t\t\t\tPRODUCT_NAME = "$(TARGET_NAME)";',
      `\t\t\t\tOTHER_LDFLAGS = ${value};\n\t\t\t\tPRODUCT_NAME = "$(TARGET_NAME)";`,
    );
  }

  function add(text, values) {
    return addArrayStringValues(
      text,
      targetDebugDict(text),
      'OTHER_LDFLAGS',
      values,
    );
  }

  function remove(text, values) {
    return removeArrayStringValues(
      text,
      targetDebugDict(text),
      'OTHER_LDFLAGS',
      values,
    );
  }

  describe.each([
    ['an empty array', '()'],
    ['a lone member with no trailing comma', '("/a")'],
    ['a trailing comma and space', '("/a", )'],
    ['no space after the comma', '("/a","/b")'],
    ['a space after the comma', '("/a", "/b")'],
    ['a member whose quotes hold a comma and parens', '("$(FOO(x)),weird")'],
    ['the multi-line shape Xcode writes', '(\n\t\t\t\t\t"/a",\n\t\t\t\t)'],
  ])('%s', (_label, shape) => {
    const input = withValue(shape);

    it('adds the value inside the array, leaving the file balanced', () => {
      const out = add(input, [NEW]);
      const field = findField(out, targetDebugDict(out), 'OTHER_LDFLAGS');
      expect(field.value.trimStart().startsWith('(')).toBe(true);
      expect(field.value).toContain(NEW);
      // Nothing was spliced ahead of the field — i.e. outside the array.
      expect(out.slice(0, field.matchStart)).toBe(
        input.slice(0, field.matchStart),
      );
      expect(isBalanced(out)).toBe(true);
    });

    it.each([[[NEW]], [[NEW, '"/new2"']]])(
      'remove undoes add of %j byte-for-byte',
      values => {
        const added = add(input, values);
        expect(added).not.toBe(input);
        expect(remove(added, values)).toBe(input);
      },
    );
  });

  it.each([
    ['a value that is not there', '("/a", )', '"/zzz"'],
    ['a member stripped of its quotes', '("$(inherited)", )', '$(inherited)'],
  ])('removes nothing when asked for %s', (_label, shape, value) => {
    const input = withValue(shape);
    expect(remove(input, [value])).toBe(input);
  });

  it('is a no-op when a one-line array already holds the value', () => {
    const input = withValue(`(${NEW})`);
    expect(add(input, [NEW])).toBe(input);
  });

  it('dedupes a member whose quotes hold a comma', () => {
    const weird = '"$(FOO(x)),weird"';
    const input = withValue(`(${weird}, )`);
    expect(add(input, [weird])).toBe(input);
  });

  it('splices a multi-line array on its own line, before the closing `)`', () => {
    const input = withValue('(\n\t\t\t\t\t"/a",\n\t\t\t\t)');
    expect(add(input, [NEW])).toBe(
      input.replace(
        '\t\t\t\t\t"/a",\n',
        `\t\t\t\t\t"/a",\n\t\t\t\t\t${NEW},\n`,
      ),
    );
  });
});

describe('ensureScalarField', () => {
  it('adds a scalar only when absent', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const out = ensureScalarField(
      PLAIN_PBXPROJ,
      project,
      'ORGANIZATIONNAME',
      'Acme',
    );
    expect(out).toContain('ORGANIZATIONNAME = Acme;');
    // Re-running is a no-op.
    const project2 = findProjectObject(out);
    expect(ensureScalarField(out, project2, 'ORGANIZATIONNAME', 'Other')).toBe(
      out,
    );
  });

  // Xcode writes an object's fields `isa` first, then alphabetically — landing
  // anywhere else plants a diff the next time Xcode saves the project.
  it('adds the field directly after `after` when that field exists', () => {
    const config = findObjectByUuid(PLAIN_PBXPROJ, 'AA0000000000000000000901');
    const out = ensureScalarField(
      PLAIN_PBXPROJ,
      config,
      'baseConfigurationReference',
      'DD0000000000000000000101 /* App.xcconfig */',
      {after: 'isa'},
    );
    expect(out).toContain(
      'AA0000000000000000000901 /* Debug */ = {\n' +
        '\t\t\tisa = XCBuildConfiguration;\n' +
        '\t\t\tbaseConfigurationReference = DD0000000000000000000101 /* App.xcconfig */;\n' +
        '\t\t\tbuildSettings = {',
    );
    expect(
      removeField(
        out,
        findObjectByUuid(out, 'AA0000000000000000000901'),
        'baseConfigurationReference',
      ),
    ).toBe(PLAIN_PBXPROJ);
  });

  it('falls back to the top of the body when `after` is absent', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    expect(
      ensureScalarField(PLAIN_PBXPROJ, project, 'ORGANIZATIONNAME', 'Acme', {
        after: 'NO_SUCH_FIELD',
      }),
    ).toBe(
      ensureScalarField(PLAIN_PBXPROJ, project, 'ORGANIZATIONNAME', 'Acme'),
    );
  });
});

describe('setScalarField', () => {
  it('replaces an existing value in place, preserving field order', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const withOrg = ensureScalarField(
      PLAIN_PBXPROJ,
      project,
      'ORGANIZATIONNAME',
      'Acme',
    );
    const before = withOrg.indexOf('ORGANIZATIONNAME');
    const project2 = findProjectObject(withOrg);
    const out = setScalarField(withOrg, project2, 'ORGANIZATIONNAME', 'Other');
    expect(out).toContain('ORGANIZATIONNAME = Other;');
    expect(out).not.toContain('ORGANIZATIONNAME = Acme;');
    // Field stayed at the same position — no remove+re-append shuffling.
    expect(out.indexOf('ORGANIZATIONNAME')).toBe(before);
  });

  it('is byte-identical when the value is unchanged', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const withOrg = ensureScalarField(
      PLAIN_PBXPROJ,
      project,
      'ORGANIZATIONNAME',
      'Acme',
    );
    const project2 = findProjectObject(withOrg);
    const out = setScalarField(withOrg, project2, 'ORGANIZATIONNAME', 'Acme');
    expect(out).toBe(withOrg);
  });

  it('appends the field when absent, like ensureScalarField', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const out = setScalarField(
      PLAIN_PBXPROJ,
      project,
      'ORGANIZATIONNAME',
      'Acme',
    );
    expect(out).toContain('ORGANIZATIONNAME = Acme;');
    expect(
      ensureScalarField(PLAIN_PBXPROJ, project, 'ORGANIZATIONNAME', 'Acme'),
    ).toBe(out);
  });

  it('preserves a quoted value fully, including its quotes', () => {
    const project = findProjectObject(PLAIN_PBXPROJ);
    const withScript = ensureScalarField(
      PLAIN_PBXPROJ,
      project,
      'SOME_SCRIPT',
      '"echo hi"',
    );
    const project2 = findProjectObject(withScript);
    const out = setScalarField(
      withScript,
      project2,
      'SOME_SCRIPT',
      '"echo bye"',
    );
    expect(out).toContain('SOME_SCRIPT = "echo bye";');
    expect(out).not.toContain('echo hi');
  });
});

describe('insertObjectsIntoSection', () => {
  it('creates a new section before the objects dict closes', () => {
    const entry = serializeEntry({
      uuid: 'DEAD0000000000000000DEAD',
      comment: 'XCLocalSwiftPackageReference "x"',
      fields: {isa: 'XCLocalSwiftPackageReference', relativePath: 'x'},
    });
    const out = insertObjectsIntoSection(
      PLAIN_PBXPROJ,
      'XCLocalSwiftPackageReference',
      entry,
    );
    expect(out).toContain('/* Begin XCLocalSwiftPackageReference section */');
    expect(out).toContain('DEAD0000000000000000DEAD');
    // Still inside the objects dict (before rootObject).
    expect(out.indexOf('DEAD0000000000000000DEAD')).toBeLessThan(
      out.indexOf('rootObject ='),
    );
  });
});

// ---------------------------------------------------------------------------
// Surgical removal — inverses used by `deinit`
// ---------------------------------------------------------------------------

describe('surgical removal (deinit inverse)', () => {
  const FAKE = 'DEADBEEF0000000000001234';

  it('removeObjectByUuid exactly inverts insertObjectsIntoSection', () => {
    const inserted = insertObjectsIntoSection(
      PLAIN_PBXPROJ,
      'PBXBuildFile',
      serializeEntry({
        uuid: FAKE,
        comment: 'Fake',
        fields: {isa: 'PBXBuildFile'},
      }),
    );
    expect(inserted).not.toBe(PLAIN_PBXPROJ);
    expect(removeObjectByUuid(inserted, FAKE)).toBe(PLAIN_PBXPROJ);
  });

  it('removeObjectByUuid is a no-op when the uuid is absent', () => {
    expect(removeObjectByUuid(PLAIN_PBXPROJ, FAKE)).toBe(PLAIN_PBXPROJ);
  });

  it('removeArrayMembersByUuid inverts addArrayMembers on an existing array', () => {
    const [target] = findApplicationTargets(PLAIN_PBXPROJ);
    const added = addArrayMembers(PLAIN_PBXPROJ, target, 'buildPhases', [
      {uuid: FAKE, comment: 'Fake'},
    ]);
    expect(added).not.toBe(PLAIN_PBXPROJ);
    expect(removeArrayMembersByUuid(added, [FAKE])).toBe(PLAIN_PBXPROJ);
  });

  it('removeField inverts ensureScalarField', () => {
    const [target] = findApplicationTargets(PLAIN_PBXPROJ);
    const added = ensureScalarField(
      PLAIN_PBXPROJ,
      target,
      'SPM_TEST_FLAG',
      '"yes"',
    );
    expect(added).not.toBe(PLAIN_PBXPROJ);
    const [target2] = findApplicationTargets(added);
    expect(removeField(added, target2, 'SPM_TEST_FLAG')).toBe(PLAIN_PBXPROJ);
  });

  // What makes it safe for the marker to carry a created-field record forward
  // across syncs: a field the user has since deleted by hand costs nothing.
  it('removeField is a no-op when the field is absent', () => {
    const [target] = findApplicationTargets(PLAIN_PBXPROJ);
    expect(removeField(PLAIN_PBXPROJ, target, 'SPM_TEST_FLAG')).toBe(
      PLAIN_PBXPROJ,
    );
  });

  it('removeArrayStringValues removes only the named values', () => {
    const [target] = findApplicationTargets(PLAIN_PBXPROJ);
    const seeded = addArrayStringValues(PLAIN_PBXPROJ, target, 'SPM_TEST_ARR', [
      '"-A"',
    ]);
    const [t2] = findApplicationTargets(seeded);
    const appended = addArrayStringValues(seeded, t2, 'SPM_TEST_ARR', ['"-B"']);
    const [t3] = findApplicationTargets(appended);
    // Removing the appended "-B" returns to the seeded (single-value) state.
    expect(
      removeArrayStringValues(appended, t3, 'SPM_TEST_ARR', ['"-B"']),
    ).toBe(seeded);
  });
});

// ---------------------------------------------------------------------------
// removeEmptyPodsGroup — clean up the leftover empty `Pods` group after
// `pod deintegrate` (which `add --deintegrate` runs).
// ---------------------------------------------------------------------------

describe('removeEmptyPodsGroup', () => {
  // A main group referencing an empty `Pods` group (what pod deintegrate leaves).
  const WITH_EMPTY_PODS = [
    '// !$*UTF8*$!',
    '{',
    '\tobjects = {',
    '/* Begin PBXGroup section */',
    '\t\tAA0000000000000000000001 = {',
    '\t\t\tisa = PBXGroup;',
    '\t\t\tchildren = (',
    '\t\t\t\t13B07FAE1A68108700A75B9A /* App */,',
    '\t\t\t\tBBD78D7AC51CEA395F1C20DB /* Pods */,',
    '\t\t\t);',
    '\t\t\tsourceTree = "<group>";',
    '\t\t};',
    '\t\tBBD78D7AC51CEA395F1C20DB /* Pods */ = {',
    '\t\t\tisa = PBXGroup;',
    '\t\t\tchildren = (',
    '\t\t\t);',
    '\t\t\tpath = Pods;',
    '\t\t\tsourceTree = "<group>";',
    '\t\t};',
    '/* End PBXGroup section */',
    '\t};',
    '}',
    '',
  ].join('\n');

  it('removes the empty Pods group object and its parent reference', () => {
    const out = removeEmptyPodsGroup(WITH_EMPTY_PODS);
    expect(out).not.toContain('/* Pods */');
    expect(out).not.toContain('path = Pods;');
    // The unrelated child survives.
    expect(out).toContain('13B07FAE1A68108700A75B9A /* App */,');
  });

  it('leaves a NON-empty Pods group untouched (still integrated)', () => {
    const nonEmpty = WITH_EMPTY_PODS.replace(
      'children = (\n\t\t\t);\n\t\t\tpath = Pods;',
      'children = (\n\t\t\t\tDEADBEEF0000000000000001 /* libPods.a */,\n\t\t\t);\n\t\t\tpath = Pods;',
    );
    expect(removeEmptyPodsGroup(nonEmpty)).toBe(nonEmpty);
  });

  it('is a no-op when there is no Pods group', () => {
    const noPods = WITH_EMPTY_PODS.split('\n')
      .filter(l => !l.includes('Pods'))
      .join('\n');
    expect(removeEmptyPodsGroup(noPods)).toBe(noPods);
  });
});

// ---------------------------------------------------------------------------
// removeDanglingJavaScriptCoreRef — strip the community template's leftover
// `JavaScriptCore.framework` PBXFileReference (navigator-only since RN 0.60,
// meaningless under Hermes) unless it's actually linked.
// ---------------------------------------------------------------------------

describe('removeDanglingJavaScriptCoreRef', () => {
  const JSC_FILE_REF =
    '\t\tED297162215061F000B7C4FE /* JavaScriptCore.framework */ = {isa = PBXFileReference; lastKnownFileType = wrapper.framework; name = JavaScriptCore.framework; path = System/Library/Frameworks/JavaScriptCore.framework; sourceTree = SDKROOT; };';

  // A Frameworks group referencing the dangling JavaScriptCore.framework ref.
  const WITH_DANGLING_JSC = [
    '// !$*UTF8*$!',
    '{',
    '\tobjects = {',
    '/* Begin PBXFileReference section */',
    JSC_FILE_REF,
    '/* End PBXFileReference section */',
    '/* Begin PBXGroup section */',
    '\t\t13B07FAF1A68108700A75B9A /* Frameworks */ = {',
    '\t\t\tisa = PBXGroup;',
    '\t\t\tchildren = (',
    '\t\t\t\tED297162215061F000B7C4FE /* JavaScriptCore.framework */,',
    '\t\t\t);',
    '\t\t\tname = Frameworks;',
    '\t\t\tsourceTree = "<group>";',
    '\t\t};',
    '/* End PBXGroup section */',
    '\t};',
    '}',
    '',
  ].join('\n');

  it('removes both the file reference object and its group membership when dangling', () => {
    const out = removeDanglingJavaScriptCoreRef(WITH_DANGLING_JSC);
    expect(out).not.toContain('JavaScriptCore.framework');
    expect(out).not.toContain('ED297162215061F000B7C4FE');
    // The parent group survives, now childless.
    expect(out).toContain('13B07FAF1A68108700A75B9A /* Frameworks */ = {');
  });

  it('leaves a still-linked reference untouched (a PBXBuildFile references it)', () => {
    const linked = WITH_DANGLING_JSC.replace(
      '/* Begin PBXFileReference section */',
      '/* Begin PBXBuildFile section */\n' +
        '\t\tED2971642150620600B7C4FE /* JavaScriptCore.framework in Frameworks */ = {isa = PBXBuildFile; fileRef = ED297162215061F000B7C4FE /* JavaScriptCore.framework */; };\n' +
        '/* End PBXBuildFile section */\n' +
        '/* Begin PBXFileReference section */',
    );
    expect(removeDanglingJavaScriptCoreRef(linked)).toBe(linked);
  });

  it('is a no-op when there is no JavaScriptCore reference', () => {
    const noJsc = WITH_DANGLING_JSC.split('\n')
      .filter(l => !l.includes('JavaScriptCore'))
      .join('\n');
    expect(removeDanglingJavaScriptCoreRef(noJsc)).toBe(noJsc);
  });

  it('is idempotent', () => {
    const once = removeDanglingJavaScriptCoreRef(WITH_DANGLING_JSC);
    const twice = removeDanglingJavaScriptCoreRef(once);
    expect(twice).toBe(once);
  });
});

describe('removeCocoaPodsIntegration', () => {
  // private/helloworld's project after `pod install`: two targets, six [CP]
  // phases, two libPods archives and four Pods xcconfigs.
  const COCOAPODS_PBXPROJ = fs.readFileSync(
    path.join(__dirname, '__fixtures__', 'cocoapods-app.pbxproj'),
    'utf8',
  );
  const COCOAPODS_UUIDS = [
    // [CP] shell script phases
    'A55EABD7B0C7F3A422A6CC61',
    'F6A41C54EA430FDDC6A6ED99',
    'A44ED3CC3037C88F69E3AF15',
    'C38B50BA6285516D6DCD4F65',
    'E235C05ADACE081382539298',
    'D32CB2BA406E97DB62F51C6B',
    // libPods build files and file references
    'C5E681697D864CB241D83EFA',
    'F139D3B2B0DB3E81C6EC8497',
    '7A8E5ECDA77F0C61C263AE4C',
    '3E4454510AD252A40B7E239F',
    // Pods xcconfig file references
    '3B4392A12AC88292D35C810B',
    '5709B34CF0A7D63546082F79',
    '5B7EB9410499542E8C5724F5',
    '89C6BE57DB24E9ADA2F236DE',
    // Pods group
    'BBD78D7AC51CEA395F1C20DB',
  ];

  // The input minus every line that names one of `uuids`, and minus the body
  // of every multi-line object those lines open.
  function withoutLinesNaming(text, uuids) {
    const kept = [];
    let inRemovedObject = false;
    for (const line of text.split('\n')) {
      if (inRemovedObject) {
        inRemovedObject = line !== '\t\t};';
      } else if (uuids.some(uuid => line.includes(uuid))) {
        inRemovedObject = line.endsWith('= {');
      } else {
        kept.push(line);
      }
    }
    return kept.join('\n');
  }

  let deintegrated;
  beforeAll(() => {
    deintegrated = removeCocoaPodsIntegration(COCOAPODS_PBXPROJ);
  });

  it('removes the CocoaPods build integration', () => {
    expect(deintegrated).not.toContain('[CP]');
    expect(deintegrated).not.toContain('libPods');
    expect(deintegrated).not.toContain('Pods-');
    expect(deintegrated).not.toContain('/* Pods */');
    expect(deintegrated).not.toContain('baseConfigurationReference');
    expect(deintegrated).not.toMatch(/\bPods[-/][^\n]*\.xcconfig\b/);
  });

  it('keeps the other build phases of both targets', () => {
    const phases = targetUuid => {
      const target = findObjectByUuid(deintegrated, targetUuid);
      return findField(deintegrated, target, 'buildPhases').value;
    };
    expect(phases('00E356ED1AD99517003FC87E')).toBe(
      [
        '(',
        '\t\t\t\t00E356EA1AD99517003FC87E /* Sources */,',
        '\t\t\t\t00E356EB1AD99517003FC87E /* Frameworks */,',
        '\t\t\t\t00E356EC1AD99517003FC87E /* Resources */,',
        '\t\t\t)',
      ].join('\n'),
    );
    expect(phases('13B07F861A680F5B00A75B9A')).toBe(
      [
        '(',
        '\t\t\t\t13B07F871A680F5B00A75B9A /* Sources */,',
        '\t\t\t\t13B07F8C1A680F5B00A75B9A /* Frameworks */,',
        '\t\t\t\t13B07F8E1A680F5B00A75B9A /* Resources */,',
        '\t\t\t\t00DD1BFF1BD5951E006B06BC /* Bundle React Native code and images */,',
        '\t\t\t)',
      ].join('\n'),
    );
  });

  it('removes only the CocoaPods objects and the lines that reference them', () => {
    expect(deintegrated).toBe(
      withoutLinesNaming(COCOAPODS_PBXPROJ, COCOAPODS_UUIDS),
    );
  });

  it('is idempotent', () => {
    expect(removeCocoaPodsIntegration(deintegrated)).toBe(deintegrated);
  });

  it('returns a project without CocoaPods unchanged', () => {
    expect(removeCocoaPodsIntegration(PLAIN_PBXPROJ)).toBe(PLAIN_PBXPROJ);
  });

  it('removes [CP-User] phases and the unprefixed phase names of old CocoaPods versions', () => {
    const variant = COCOAPODS_PBXPROJ.replaceAll(
      '[CP] Check Pods Manifest.lock',
      'Check Pods Manifest.lock',
    ).replaceAll(
      '[CP] Embed Pods Frameworks',
      '[CP-User] Embed Pods Frameworks',
    );

    expect(removeCocoaPodsIntegration(variant)).toBe(deintegrated);
  });

  it('removes Pods frameworks linked under use_frameworks!', () => {
    const variant = COCOAPODS_PBXPROJ.replaceAll(
      'libPods-HelloWorld.a',
      'Pods_HelloWorld.framework',
    );

    expect(removeCocoaPodsIntegration(variant)).toBe(deintegrated);
  });

  it('keeps a [CP]-looking name on an object that is not a shell script phase', () => {
    const variant = COCOAPODS_PBXPROJ.replace(
      'name = Libraries;',
      'name = "[CP] Libraries";',
    );

    expect(removeCocoaPodsIntegration(variant)).toContain(
      'name = "[CP] Libraries";',
    );
  });

  it("keeps the app's own xcconfigs", () => {
    const fileRef = (uuid, file) =>
      `\t\t${uuid} /* ${file} */ = {isa = PBXFileReference; lastKnownFileType = text.xcconfig; path = ${file}; sourceTree = "<group>"; };`;
    const configRef = fileRef('CC0000000000000000000001', 'Config.xcconfig');
    const spmRef = fileRef(
      'CC0000000000000000000002',
      'ReactNativeSPM.xcconfig',
    );
    const variant = COCOAPODS_PBXPROJ.replace(
      '/* End PBXFileReference section */',
      `${configRef}\n${spmRef}\n/* End PBXFileReference section */`,
    )
      .replace(
        '5B7EB9410499542E8C5724F5 /* Pods-HelloWorld-HelloWorldTests.debug.xcconfig */;',
        'CC0000000000000000000001 /* Config.xcconfig */;',
      )
      .replace(
        '3B4392A12AC88292D35C810B /* Pods-HelloWorld.debug.xcconfig */;',
        'CC0000000000000000000002 /* ReactNativeSPM.xcconfig */;',
      );

    const result = removeCocoaPodsIntegration(variant);

    expect(result).toContain(configRef);
    expect(result).toContain(spmRef);
    expect(result).toContain(
      'baseConfigurationReference = CC0000000000000000000001 /* Config.xcconfig */;',
    );
    expect(result).toContain(
      'baseConfigurationReference = CC0000000000000000000002 /* ReactNativeSPM.xcconfig */;',
    );
    expect(result).not.toMatch(/\bPods[-/][^\n]*\.xcconfig\b/);
  });
});
