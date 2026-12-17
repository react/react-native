/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

'use strict';

/**
 * Serves the source edits that scripts/e2e/.maestro/fast-refresh.yml makes to
 * the Fast Refresh fixture while the app is running. Maestro flows can't
 * write files themselves, but their scripts can make HTTP requests from the
 * host.
 *
 * `POST /<edit>` writes the fixture's original source with the named edit
 * from EDITS applied.
 *
 * Usage: node scripts/e2e/fast-refresh/edit-server.js <project directory>
 */

const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

// Keep in sync with scripts/e2e/.maestro/helpers/fast-refresh-edit.js.
const PORT = 8095;
const FIXTURE = 'FastRefreshFixture.tsx';

// Changes only the render output of the component that isn't exported.
const CHILD /*: ReadonlyArray<[string, string]> */ = [
  ['`Child A: ', '`Child B: '],
];
// Changes the exported component's hooks, which should remount it.
const PARENT /*: ReadonlyArray<[string, string]> */ = [
  [
    'const [parentCount, setParentCount] = useState(0);',
    'const [parentCount, setParentCount] = useState(10);',
  ],
  ['`Parent A: ', '`Parent B: '],
];

const EDITS /*: {[edit: string]: ReadonlyArray<[string, string]>} */ = {
  reset: [],
  child: CHILD,
  parent: [...CHILD, ...PARENT],
};

// Give Metro's watcher time to see a reset before the flow relaunches the app.
const RESET_SETTLE_MS = 2000;

function applyEdit(
  source /*: string */,
  replacements /*: ReadonlyArray<[string, string]> */,
) /*: string */ {
  let result = source;
  for (const [from, to] of replacements) {
    if (result.split(from).length !== 2) {
      throw new Error(`Expected exactly one occurrence of: ${from}`);
    }
    result = result.replace(from, to);
  }
  return result;
}

function startServer(projectDir /*: string */) {
  const fixturePath = path.join(projectDir, FIXTURE);
  const original = fs.readFileSync(path.join(__dirname, FIXTURE), 'utf8');

  const server = http.createServer((req, res) => {
    const edit = (req.url ?? '').slice(1);
    const respond = (status /*: number */, message /*: string */) => {
      console.log(`${req.url ?? ''} -> ${status} ${message}`);
      res.writeHead(status, {'Content-Type': 'text/plain'});
      res.end(message);
    };

    if (!Object.hasOwn(EDITS, edit)) {
      respond(404, `Unknown edit: ${edit}`);
      return;
    }
    try {
      fs.writeFileSync(fixturePath, applyEdit(original, EDITS[edit]));
    } catch (error) {
      respond(500, error instanceof Error ? error.message : String(error));
      return;
    }
    if (edit === 'reset') {
      setTimeout(() => respond(200, 'Applied reset'), RESET_SETTLE_MS);
    } else {
      respond(200, `Applied ${edit}`);
    }
  });

  server.listen(PORT, 'localhost', () => {
    console.log(`Fast Refresh edit server listening on port ${PORT}`);
  });
}

if (require.main === module) {
  const projectDir = process.argv[2];
  if (projectDir == null) {
    throw new Error('Usage: edit-server.js <project directory>');
  }
  startServer(path.resolve(projectDir));
}
