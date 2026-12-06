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
 * Adds the Fast Refresh fixture to a project made by init-project-e2e.js,
 * rendered above the template's own App.
 *
 * Usage: node scripts/e2e/fast-refresh/prepare-project.js <project directory>
 */

const fs = require('node:fs');
const path = require('node:path');

const FILES = ['FastRefreshFixture.tsx', 'FastRefreshE2EApp.tsx'];
const APP_IMPORT = "import App from './App';";

function prepareProject(projectDir /*: string */) {
  for (const file of FILES) {
    fs.copyFileSync(path.join(__dirname, file), path.join(projectDir, file));
  }

  const indexPath = path.join(projectDir, 'index.js');
  const index = fs.readFileSync(indexPath, 'utf8');
  if (!index.includes(APP_IMPORT)) {
    throw new Error(`Expected ${indexPath} to contain: ${APP_IMPORT}`);
  }
  fs.writeFileSync(
    indexPath,
    index.replace(APP_IMPORT, "import App from './FastRefreshE2EApp';"),
  );
}

if (require.main === module) {
  const projectDir = process.argv[2];
  if (projectDir == null) {
    throw new Error('Usage: prepare-project.js <project directory>');
  }
  prepareProject(path.resolve(projectDir));
}
