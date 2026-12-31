# host-platform-check

An advisory, manually run check for **new direct host dependencies in shared
renderer code** (`packages/react-native/ReactCommon/react/renderer`).

Shared renderer code is meant to be the same on every host (Android, iOS,
macOS, Windows and others). Host-specific behavior belongs in a
`platform/<host>/` implementation that the build picks. Direct host checks
still arrive in shared code, usually through feature work that is not about
platforms at all. This check lists the ones a change adds, so
the author and reviewers can decide whether each belongs in a platform folder.

It only reports. Nothing runs it automatically, and it is not meant to be a
merge gate: a finding is a question for the author and reviewers, not a failure.

## Usage

```sh
# A local change
git diff main | yarn host-platform-check

# A saved diff
yarn host-platform-check --patch change.patch

# Everything that changed between two revisions
git diff <old> <new> -- packages/react-native/ReactCommon/react/renderer | yarn host-platform-check
```

It reads git diffs (with default, mnemonic or no path prefixes), Sapling diffs
and plain unified diffs taken from the repository root or from
`packages/react-native` (`git diff --relative`). Options: `--json` prints the full result; `--exceptions <file>` and
`--as-of <YYYY-MM-DD>` control exceptions (below). `--help` lists everything.

| Exit code | Verdict | Meaning |
| --- | --- | --- |
| 0 | `CLEAN` | Shared renderer files changed; no new host dependency |
| 0 | `NOT_APPLICABLE` | No shared renderer file changed |
| 1 | `NEW_HOST_DEPENDENCIES` | New host dependencies are listed |
| 2 | `UNKNOWN` | The diff could not be fully checked (empty, truncated, binary, an unreadable file header, a file renamed or copied into shared code, or paths relative to a folder below `packages/react-native`) |

`UNKNOWN` is never reported as clean: an incomplete diff proves nothing.

## What it looks for

In shared renderer code, outside `platform/` folders and test or benchmark
folders, on lines the change adds:

- `host-macro`: preprocessor checks for a host (`ANDROID`, `__ANDROID__`,
  `__APPLE__`, `__OBJC__`, `TARGET_OS_*`, `_WIN32`, `_WIN64`, `__linux__`,
  `__EMSCRIPTEN__`, `RN_SERIALIZABLE_STATE`...), including `#define`s and
  conditions split across continuation lines.
- `host-include`: includes of a host SDK (`UIKit/`, `AppKit/`, `jni.h`,
  `fbjni/`, `windows.h`...) or of a `platform/<host>/` folder.
- `native-file`: a new Objective-C, Java, Kotlin or Swift file.
- `build-selector`: per-host sources or settings in renderer build files: the
  CMake `react_native_android_selector` function, CMake `if(ANDROID)`,
  `if(APPLE)` and `if(WIN32)` conditions, and podspec `s.ios.`/`s.osx.`
  attributes.

Two kinds of lines are shown as info and never change the verdict: compiler
checks (`_MSC_VER`, `__clang__`, `__GNUC__`), and build files naming a
`platform/<host>` folder, which is how host implementations are wired up.

Within each run of changed lines (between unchanged lines), old and new lines
are aligned the way a diff aligns them, comparing each line with comments and
whitespace removed. A check on an aligned pair is the same check, reformatted,
re-commented or moved past added or removed lines, and adds nothing. Every
other added check is reported, so removing a host check in one place does not
cancel a new one elsewhere, even when the totals stay the same. Renaming a file
within shared code adds nothing.

## Exceptions

A legitimate host check in shared code (for example a symbol export attribute)
can be listed in `exceptions.json`:

```json
{
  "exceptions": [
    {
      "id": "export-attribute",
      "rule": "host-macro",
      "path": "packages/react-native/ReactCommon/react/renderer/core/Export.h",
      "match": "_WIN32",
      "rationale": "Symbol export attribute; compiler portability, no behavior",
      "owner": "<team or person>",
      "reviewBy": "2027-06-30"
    }
  ]
}
```

Every field is required. On and after `reviewBy` the exception stops applying,
so its sites are reported again. Malformed entries are ignored and reported.

## Limits

The check reads the diff, not the build graph. It does not follow macros
defined in other files, generated sources, files a build includes by path, or
Buck files. It sees only as much of a block comment or a multi-line condition
as the diff's context shows, and it treats text inside a multi-line C++ raw
string as code.

Treat a clean result as "no new direct dependency in this diff", not as proof
that shared code is host-free.

## Ownership

Maintained by the React Native team. Changes to its rules or scope go through
the same review as the renderer code it reads.
