/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

/*:: import type {SyncStats, TreeEntries} from './file-tree'; */

const {syncTree} = require('./file-tree');
const fs = require('node:fs');
const path = require('node:path');

/*::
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
*/

// The include tree React Native's own sources compile against. Order matters:
// several folders flatten onto one namespace and a few collide on a basename,
// and the folder listed first owns the header.
const INTERNAL_HEADER_SOURCES /*: ReadonlyArray<InternalHeaderSource> */ = [
  {source: 'Libraries/WebSocket/', namespace: 'React'},
  {source: 'React/Base', namespace: 'React'},
  {source: 'React/Base/Surface', namespace: 'React'},
  {source: 'React/CxxBridge', namespace: 'React'},
  {source: 'React/CxxModule', namespace: 'React'},
  {source: 'React/CxxUtils', namespace: 'React'},
  {source: 'React/DevSupport', namespace: 'React'},
  {source: 'React/Inspector', namespace: 'React'},
  {source: 'React/I18n', namespace: 'React'},
  {source: 'React/Views', namespace: 'React'},
  {source: 'React/CoreModules', namespace: 'React'},
  {source: 'React/Modules', namespace: 'React'},
  {source: 'React/Fabric', namespace: 'React'},
  {source: 'React/Runtime', namespace: 'React'},
  {source: 'React/Views/ScrollView', namespace: 'React'},
  {source: 'React/Views/RefreshControl', namespace: 'React'},
  {source: 'Libraries/Text', namespace: 'React'},
  {source: 'Libraries/AppDelegate'},
  {
    source: 'ReactApple/Libraries/RCTFoundation/RCTDeprecation/Exported',
    namespace: 'React',
  },
  {
    source: 'ReactApple/Libraries/RCTFoundation/RCTDeprecation/Exported',
    namespace: 'RCTDeprecation',
  },
  {source: 'Libraries/Required', namespace: 'RCTRequired'},
  {source: 'Libraries/TypeSafety', namespace: 'RCTTypeSafety'},
  {source: 'Libraries/Image', namespace: 'React'},
  {source: 'Libraries/Network', namespace: 'React'},
  {source: 'Libraries/Blob', namespace: 'React'},
  {source: 'Libraries/NativeAnimation', namespace: 'React'},
  {source: 'Libraries/LinkingIOS', namespace: 'React'},
  {source: 'Libraries/Settings', namespace: 'React'},
  {source: 'Libraries/PushNotificationIOS', namespace: 'React'},
  {source: 'Libraries/Vibration', namespace: 'React'},
  {source: 'ReactCommon/hermes', namespace: 'reacthermes'},
  {source: 'ReactCommon/hermes', namespace: 'jsireact'},
  {
    source: 'ReactCommon/react/renderer/imagemanager',
    namespace: 'react/renderer/imagemanager',
  },
  {source: 'ReactCommon/react/renderer/imagemanager/React', namespace: 'React'},
  {source: 'ReactCommon/yoga/yoga', namespace: 'ReactCommon/yoga/Yoga'},
  {source: 'ReactCommon/callinvoker', namespace: 'ReactCommon'},
  {source: 'ReactCommon/callinvoker/React', namespace: 'React'},
  {source: 'ReactCommon/react/renderer/componentregistry'},
  {
    source: 'ReactCommon/react/renderer/componentregistry/React',
    namespace: 'React',
  },
  {source: 'ReactCommon/react/renderer/core'},
  {source: 'ReactCommon/react/renderer/core/React', namespace: 'React'},
  {
    source: 'ReactCommon/react/renderer/components/image/React',
    namespace: 'React',
  },
  {source: 'ReactCommon/react/renderer/mapbuffer/React', namespace: 'React'},
  {source: 'ReactCommon/react/bridging'},
  {source: 'ReactCommon/react/bridging/React', namespace: 'React'},
  {source: 'ReactCommon/react/timing'},
  {source: 'ReactCommon/react/timing/React', namespace: 'React'},
  {source: 'ReactCommon/react/utils'},
  {source: 'ReactCommon/react/utils/React', namespace: 'React'},
  {source: 'ReactCommon/react/debug'},
  {source: 'ReactCommon/react/debug/React', namespace: 'React'},
  {source: 'ReactCommon/react/renderer/debug'},
  {source: 'ReactCommon/react/renderer/debug/React', namespace: 'React'},
  {source: 'ReactCommon/react/featureflags'},
  {source: 'ReactCommon/react/renderer/graphics'},
  {
    source: 'ReactCommon/react/renderer/graphics/platform/ios',
    namespace: 'ReactCommon/react/renderer/graphics',
  },
  {
    source: 'ReactCommon/react/renderer/graphics/platform/apple',
    namespace: 'ReactCommon/react/renderer/graphics',
  },
  {source: 'ReactCommon/react/nativemodule/core', namespace: 'ReactCommon'},
  {source: 'ReactCommon/react/nativemodule/core/React', namespace: 'React'},
  {
    source: 'ReactCommon/react/nativemodule/core/platform/ios',
    namespace: 'ReactCommon',
  },
  {
    source: 'ReactCommon/react/utils/platform/ios',
    namespace: 'ReactCommon/react/utils',
  },
  {source: 'ReactCommon/react/runtime'},
  {
    source: 'ReactCommon/react/runtime/platform/ios',
    namespace: 'ReactCommon/react/runtime',
  },
  {
    source: 'ReactCommon/jsitooling/react/runtime',
    namespace: 'ReactCommon/react/runtime',
  },
  {source: 'ReactCommon/react/renderer/components/legacyviewmanagerinterop'},
  {source: 'ReactCommon/react/renderer/components/view'},
  {
    source: 'ReactCommon/react/renderer/components/view/React',
    namespace: 'React',
  },
  {
    source: 'ReactCommon/react/renderer/components/view/platform/cxx',
    namespace: 'ReactCommon/react/renderer/components/view',
  },
  {source: 'ReactCommon/react/renderer/mounting'},
  {source: 'ReactCommon/react/renderer/attributedstring'},
  {source: 'ReactCommon/runtimeexecutor/ReactCommon', namespace: 'ReactCommon'},
  {source: 'ReactCommon/runtimeexecutor/React', namespace: 'React'},
  {source: 'ReactCommon/jsinspector-modern'},
  {source: 'ReactCommon/cxxreact'},
  {source: 'ReactCommon/cxxreact/React', namespace: 'React'},
];

// The app-wide codegen the standalone prebuild generates into .build/codegen.
// Source builds take their codegen from the app instead.
const PREBUILD_CODEGEN_HEADER_SOURCE /*: InternalHeaderSource */ = {
  source: '.build/codegen/build/generated/ios',
  namespace: 'ReactCodegen',
};

const HEADER_RE = /\.(h|hpp)$/;
const SKIPPED_FOLDERS = new Set(['__tests__', 'tests', 'platform']);

/**
 * Visits `fromPath` and its subfolders, minus test and platform folders, in
 * directory order, reporting each folder's headers and the tree folder they
 * stage into. A missing source folder is skipped with a warning.
 */
function walkHeaderFolders(
  root /*: string */,
  fromPath /*: string */,
  namespace /*: ?string */,
  visit /*: (folder: HeaderFolder) => void */,
) /*: void */ {
  const source = path.resolve(root, fromPath);
  let entries;
  try {
    entries = fs.readdirSync(source, {withFileTypes: true});
  } catch (e) {
    if (e.code === 'ENOENT') {
      // Warn instead of crashing the whole prebuild (and OSS builds with it).
      console.warn(
        `Skipping missing source folder ${path.relative(root, source)} ` +
          '— remove its entry from INTERNAL_HEADER_SOURCES in ' +
          'internal-headers.js if the deletion was intentional.',
      );
      return;
    }
    throw e;
  }

  visit({
    source,
    target: namespace ?? fromPath,
    headers: entries
      .filter(dirent => dirent.isFile() && HEADER_RE.test(String(dirent.name)))
      .map(dirent => String(dirent.name)),
  });

  entries
    .filter(
      dirent =>
        dirent.isDirectory() && !SKIPPED_FOLDERS.has(String(dirent.name)),
    )
    .forEach(dirent => {
      walkHeaderFolders(
        root,
        path.join(fromPath, String(dirent.name)),
        namespace,
        visit,
      );
    });
}

/** One symlink per header the internal tree holds; the first source wins. */
function internalHeaderEntries(
  rnRoot /*: string */,
  sources /*: ReadonlyArray<InternalHeaderSource> */,
) /*: TreeEntries */ {
  const root = path.resolve(rnRoot);
  const entries /*: TreeEntries */ = new Map();
  for (const {source, namespace} of sources) {
    walkHeaderFolders(root, source, namespace, folder => {
      const target = path.normalize(folder.target);
      for (const header of folder.headers) {
        const relPath = path.join(target, header);
        if (!entries.has(relPath)) {
          entries.set(relPath, {
            kind: 'symlink',
            target: path.join(folder.source, header),
          });
        }
      }
    });
  }
  return entries;
}

/**
 * Stages the internal header tree of the react-native package at `rnRoot`
 * into `outDir` as symlinks to the sources. `outDir` is owned by this call:
 * links to removed sources and anything else in it are deleted.
 */
function stageInternalHeaders(
  rnRoot /*: string */,
  outDir /*: string */,
  sources /*: ReadonlyArray<InternalHeaderSource> */ = INTERNAL_HEADER_SOURCES,
) /*: SyncStats */ {
  return syncTree(outDir, internalHeaderEntries(rnRoot, sources), {
    sourceRoots: [rnRoot],
  });
}

module.exports = {
  INTERNAL_HEADER_SOURCES,
  PREBUILD_CODEGEN_HEADER_SOURCE,
  stageInternalHeaders,
  walkHeaderFolders,
};
