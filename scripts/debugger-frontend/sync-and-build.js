/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict-local
 * @format
 */

const {PACKAGES_DIR, REPO_ROOT} = require('../shared/consts');
const {resolveCommitBackend} = require('./commit-backend');
// $FlowFixMe[untyped-import]: TODO type ansi-styles
const ansiStyles = require('ansi-styles');
const {execSync, spawnSync} = require('node:child_process');
const {promises: fs} = require('node:fs');
const {hostname, tmpdir, userInfo} = require('node:os');
const path = require('node:path');
const {parseArgs, styleText} = require('node:util');
const nullthrows = require('nullthrows');
// $FlowFixMe[untyped-import]: TODO type rimraf
const rimraf = require('rimraf');
// $FlowFixMe[untyped-import]: TODO type signedsource
const SignedSource = require('signedsource');
// $FlowFixMe[untyped-import]: TODO type supports-color
const supportsColor = require('supports-color');

const DEVTOOLS_FRONTEND_REPO_URL =
  'https://github.com/react/react-native-devtools-frontend';

const config = {
  allowPositionals: true,
  options: {
    branch: {type: 'string'},
    'keep-scratch': {type: 'boolean'},
    nohooks: {type: 'boolean'},
    help: {type: 'boolean'},
    'create-diff': {type: 'boolean'},
    'no-build': {type: 'boolean'},
  },
};

/** @typedef {import('./commit-backend').CommitBackend} CommitBackend */

async function main() {
  const {
    positionals,
    values: {
      help,
      branch,
      nohooks,
      'keep-scratch': keepScratch,
      'create-diff': createDiff,
      'no-build': noBuild,
    },
    /* $FlowFixMe[incompatible-type] Natural Inference rollout. See
     * https://fburl.com/workplace/6291gfvu */
  } = parseArgs(config);

  if (help === true) {
    showHelp();
    process.exitCode = 0;
    return;
  }

  const localCheckoutPath = positionals?.[0];

  if (branch == null && !localCheckoutPath?.length) {
    console.error(styleText('red', 'Error: Missing option --branch'));
    showHelp();
    process.exitCode = 1;
    return;
  }

  console.log(
    '\n' +
      styleText(['bold', 'inverse'], 'Syncing debugger-frontend') +
      (noBuild ? ' (--no-build)' : '') +
      '\n',
  );

  const scratchPath = await fs.mkdtemp(
    path.join(tmpdir(), 'debugger-frontend-build-'),
  );
  process.stdout.write(styleText('dim', `Scratch path: ${scratchPath}\n\n`));

  await checkRequiredTools();
  const packagePath = path.join(PACKAGES_DIR, 'debugger-frontend');
  const commitBackend = await resolveCommitBackend({
    createDiff: createDiff === true,
    noBuild,
  });
  await checkCanCommit(packagePath, commitBackend);
  const baseGitRevision = await readGitRevision(packagePath);
  const {checkoutPath} = await buildDebuggerFrontend(
    packagePath,
    scratchPath,
    localCheckoutPath,
    {
      branch: branch ?? '',
      gclientSyncOptions: {nohooks: nohooks === true},
      noBuild,
    },
  );
  await commitSync({
    baseGitRevision,
    checkoutPath,
    commitBackend,
    noBuild,
    packagePath,
    scratchPath,
  });
  await cleanup(scratchPath, keepScratch === true);
  if (!noBuild) {
    process.stdout.write(
      styleText('green', 'Sync done.') +
        ' Committed updated files under packages/debugger-frontend.\n',
    );
  }
}

function showHelp() {
  console.log(`
  Usage: node scripts/debugger-frontend/sync-and-build [OPTIONS] [checkout path]

  Sync and build the debugger frontend into @react-native/debugger-frontend.

  By default, checks out the currently pinned revision of the DevTools frontend.
  If an existing checkout path is provided, builds it instead. The updated files
  are committed on completion.

  Options:
    --branch           The DevTools frontend branch to use. Ignored when
                       providing a local checkout path.
    --create-diff      Submit the commit as a draft diff (Meta-internal).
    --nohooks          Don't run gclient hooks in the devtools checkout (useful
                       for existing checkouts).
    --keep-scratch     Don't clean up temporary files.
    --no-build         Skip actually building and updating the frontend.
`);
}

async function checkRequiredTools() {
  process.stdout.write('Checking that required tools are available' + '\n');
  await spawnSafe('git', ['--version'], {stdio: 'ignore'});
  try {
    await spawnSafe('gclient', ['--version'], {stdio: 'ignore'});
    await spawnSafe('which', ['gn'], {stdio: 'ignore'});
    await spawnSafe('which', ['autoninja'], {stdio: 'ignore'});
  } catch (e) {
    process.stderr.write(
      'Install depot_tools first: ' +
        'https://commondatastorage.googleapis.com/chrome-infra-docs/flat/depot_tools/docs/html/depot_tools_tutorial.html#_setting_up' +
        '\n',
    );
    throw e;
  }
  process.stdout.write('\n');
}

/** @type {(
 *   packagePath: string,
 *   scratchPath: string,
 *   localCheckoutPath: string | null | undefined,
 *   options: Readonly<{
 *     branch: string,
 *     gclientSyncOptions: Readonly<{nohooks: boolean}>,
 *     noBuild: boolean,
 *   }>,
 * ) => Promise<{checkoutPath: string}>} */
async function buildDebuggerFrontend(
  packagePath,
  scratchPath,
  localCheckoutPath,
  {branch, gclientSyncOptions, noBuild},
) {
  let checkoutPath;
  if (localCheckoutPath == null) {
    const scratchCheckoutPath = path.join(scratchPath, 'devtools-frontend');

    await fs.mkdir(scratchPath, {recursive: true});

    await checkoutDevToolsFrontend(scratchCheckoutPath, branch);
    checkoutPath = scratchCheckoutPath;
  } else {
    checkoutPath = localCheckoutPath;
  }

  let gnArgsSummary = '<not built>';
  if (!noBuild) {
    await setupGclientWorkspace(scratchPath, checkoutPath, gclientSyncOptions);

    let buildPath;
    ({buildPath, gnArgsSummary} = await performReleaseBuild(checkoutPath));

    const destPathInPackage = path.join(packagePath, 'dist', 'third-party');
    await cleanPackageFiles(destPathInPackage);

    await copyFrontendFilesToPackage(buildPath, destPathInPackage);
    await copyLicenseToPackage(checkoutPath, destPathInPackage);
  }
  await generateBuildInfo({
    checkoutPath,
    packagePath,
    branch,
    isLocalCheckout: localCheckoutPath != null,
    gclientSyncOptions,
    gnArgsSummary,
    noBuild,
  });
  return {
    checkoutPath,
  };
}

async function checkoutDevToolsFrontend(
  /** @type {string} */ checkoutPath,
  /** @type {string} */ branch,
) {
  process.stdout.write('Checking out devtools-frontend\n');
  await fs.mkdir(checkoutPath, {recursive: true});
  await spawnSafe('git', [
    'clone',
    DEVTOOLS_FRONTEND_REPO_URL,
    '--branch',
    branch,
    '--single-branch',
    '--depth',
    '1',
    checkoutPath,
  ]);
  // Fetch the full history for changelog purposes
  await spawnSafe(
    'git',
    [
      'fetch',
      '--all',
      '--unshallow',
      // Just the history, not file contents
      '--filter=blob:none',
    ],
    {
      cwd: checkoutPath,
    },
  );
  process.stdout.write('\n');
}

async function setupGclientWorkspace(
  /** @type {string} */ scratchPath,
  /** @type {string} */ checkoutPath,
  /** @type {Readonly<{nohooks: boolean}>} */ {nohooks},
) {
  process.stdout.write('Setting up gclient workspace' + '\n');
  await spawnSafe(
    'gclient',
    ['config', '--unmanaged', checkoutPath, '--name', 'devtools-frontend'],
    {
      cwd: scratchPath,
    },
  );
  await spawnSafe(
    'gclient',
    ['sync', '--no-history', ...(nohooks ? ['--nohooks'] : [])],
    {
      env: {
        ...process.env,
        DEPOT_TOOLS_UPDATE: '0',
      },
      cwd: scratchPath,
    },
  );
  process.stdout.write('\n');
}

/** @type {(
 *   checkoutPath: string,
 * ) => Promise<{buildPath: string, gnArgsSummary: string}>} */
async function performReleaseBuild(checkoutPath) {
  process.stdout.write('Performing release build of devtools-frontend' + '\n');
  const buildPath = path.join(checkoutPath, 'out/Release');
  await fs.mkdir(buildPath, {recursive: true});
  await fs.writeFile(
    path.join(buildPath, 'args.gn'),
    // NOTE: Per the DevTools repo's documentation, is_official_build has nothing
    // to do with branding and only controls certain release build optimisations.
    'is_official_build=true\n',
  );
  await spawnSafe('gn', ['gen', 'out/Release'], {
    cwd: checkoutPath,
  });
  const {stdout: gnArgsStdout} = await spawnSafe(
    'gn',
    ['args', 'out/Release', '--list', '--short', '--overrides-only'],
    {
      cwd: checkoutPath,
      stdio: ['ignore', 'pipe', 'inherit'],
    },
  );
  const gnArgsSummary = gnArgsStdout.toString().trim();
  process.stdout.write(styleText('dim', gnArgsSummary) + '\n');
  await spawnSafe('autoninja', ['-C', 'out/Release'], {cwd: checkoutPath});
  process.stdout.write('\n');
  return {gnArgsSummary, buildPath};
}

async function cleanPackageFiles(/** @type {string} */ destPathInPackage) {
  process.stdout.write(
    'Cleaning stale generated files in debugger-frontend' + '\n',
  );
  rimraf.sync(destPathInPackage);
  process.stdout.write('\n');
}

async function copyFrontendFilesToPackage(
  /** @type {string} */ buildPath,
  /** @type {string} */ destPathInPackage,
) {
  process.stdout.write(
    'Copying built devtools-frontend files to debugger-frontend' + '\n\n',
  );
  // The DevTools build generates a manifest of all files meant for packaging
  // into Chrome. These are exactly the files we need to ship.
  const files = JSON.parse(
    await fs.readFile(
      path.join(buildPath, 'gen', 'input_grd_files.json'),
      'utf8',
    ),
  );
  await Promise.all(
    files.map(async file => {
      const destPath = path.join(destPathInPackage, file);
      const destDir = path.dirname(destPath);
      await fs.mkdir(destDir, {recursive: true});
      await fs.copyFile(path.join(buildPath, 'gen', file), destPath);
    }),
  );
}

async function copyLicenseToPackage(
  /** @type {string} */ checkoutPath,
  /** @type {string} */ destPathInPackage,
) {
  process.stdout.write(
    'Copying LICENSE from devtools-frontend to debugger-frontend package\n\n',
  );
  await fs.copyFile(
    path.join(checkoutPath, 'LICENSE'),
    path.join(destPathInPackage, 'LICENSE'),
  );
}

async function generateBuildInfo(
  /** @type {Readonly<{
   *   checkoutPath: string,
   *   isLocalCheckout: boolean,
   *   branch: string,
   *   packagePath: string,
   *   gclientSyncOptions: Readonly<{nohooks: boolean}>,
   *   gnArgsSummary: string,
   *   noBuild: boolean,
   * }>} */
  info,
) {
  process.stdout.write('Generating BUILD_INFO for debugger-frontend\n\n');
  const gitStatusLines = execSync('git status --porcelain', {
    cwd: info.checkoutPath,
    encoding: 'utf-8',
  })
    .trim()
    .split('\n')
    .map(line => line.trim())
    .filter(line => line.length > 0)
    .map(line => '  ' + line);
  if (!gitStatusLines.length) {
    gitStatusLines.push('  <no changes>');
  }
  const gnSummaryLines = info.gnArgsSummary
    .split('\n')
    .map(line => '  ' + line.trim());
  if (!gnSummaryLines.length) {
    gnSummaryLines.push('  <none>');
  }
  const contents = [
    SignedSource.getSigningToken(),
    'Git revision: ' +
      execSync('git rev-parse HEAD', {
        cwd: info.checkoutPath,
        encoding: 'utf-8',
      }).trim(),
    'Built with --nohooks: ' + String(info.gclientSyncOptions.nohooks),
    'Is local checkout: ' + String(info.isLocalCheckout),
    ...(!info.isLocalCheckout
      ? [
          'Remote URL: ' + DEVTOOLS_FRONTEND_REPO_URL,
          'Remote branch: ' + info.branch,
        ]
      : ['Hostname: ' + hostname(), 'User: ' + userInfo().username]),
    'GN build args (overrides only): ',
    ...gnSummaryLines,
    'Git status in checkout:',
    ...gitStatusLines,
    '',
    info.noBuild ? '--no-build @' + 'nocommit' : null,
  ]
    .filter(x => x != null)
    .join('\n');
  await fs.writeFile(
    path.join(info.packagePath, 'BUILD_INFO'),
    SignedSource.signFile(contents),
  );
}
async function cleanup(
  /** @type {string} */ scratchPath,
  /** @type {boolean} */ keepScratch,
) {
  if (!keepScratch) {
    process.stdout.write('Cleaning up temporary files\n\n');
    await rimraf.sync(scratchPath);
  } else {
    process.stdout.write(
      'Not cleaning up temporary files because of --keep-scratch\n\n',
    );
  }
}
/** @type {(
 *   cmd: string,
 *   args?: Array<string>,
 *   opts?: child_process$spawnSyncOpts,
 * ) => Promise<{
 *   stdout: string | Buffer,
 *   stderr: string | Buffer,
 * }>} */
async function spawnSafe(cmd, args = [], opts = {}) {
  process.stdout.write(` > ${cmd} ${args.join(' ')}\n`);
  if (supportsColor.stdout) {
    process.stdout.write(ansiStyles.dim.open);
  }
  if (supportsColor.stderr) {
    process.stderr.write(ansiStyles.dim.open);
  }
  try {
    const {error, status, signal, stdout, stderr} = spawnSync(cmd, args, {
      stdio: ['ignore', 'inherit', 'inherit'],
      ...opts,
    });
    if (error) {
      throw error;
    }
    if (status != null && status !== 0) {
      throw new Error(`Command failed with exit code ${status}`);
    }
    if (signal != null) {
      throw new Error(`Command terminated by signal ${signal}`);
    }
    return {stdout, stderr};
  } finally {
    if (supportsColor.stdout) {
      process.stdout.write(ansiStyles.dim.close);
    }
    if (supportsColor.stderr) {
      process.stderr.write(ansiStyles.dim.close);
    }
  }
}

/** @type {(packagePath: string, commitBackend: CommitBackend) => Promise<void>} */
async function checkCanCommit(packagePath, commitBackend) {
  process.stdout.write('Checking that we can commit' + '\n');
  const [statusCmd, statusArgs] = commitBackend.status;
  const {stdout} = await spawnSafe(statusCmd, statusArgs, {
    cwd: packagePath,
    stdio: ['ignore', 'pipe', 'inherit'],
  });
  const pendingChanges = stdout.toString().trim();
  if (pendingChanges !== '') {
    throw new Error(
      `Must have a clean working copy under ${path.relative(REPO_ROOT, packagePath)} to commit:\n${pendingChanges}`,
    );
  }
}

/** @type {(packagePath: string) => Promise<string>} */
async function readGitRevision(packagePath) {
  const buildInfo = await fs.readFile(
    path.join(packagePath, 'BUILD_INFO'),
    'utf8',
  );
  const GIT_REV_RE = /^Git revision: ([0-9a-f]{40})/m;
  return nullthrows(
    GIT_REV_RE.exec(buildInfo),
    'Could not extract git revision from BUILD_INFO',
  )[1];
}

/** @type {(
 *   checkoutPath: string,
 *   baseRevision: string,
 *   newRevision: string,
 * ) => string} */
function generateChangelogTable(checkoutPath, baseRevision, newRevision) {
  process.stdout.write('Generating changelog table\n');
  let changelogTable = '';
  // Get commits between base and new revision, excluding commits brought in by merges
  // Use NUL character as field separator to avoid issues with pipe characters in commit messages
  const gitLogCmd = `git log --first-parent --pretty=format:"%h%x00%an%x00%ae%x00%aI%x00%s" ${baseRevision}..${newRevision}`;

  const gitLog = execSync(gitLogCmd, {
    cwd: checkoutPath,
    encoding: 'utf-8',
    maxBuffer: 10 * 1024 * 1024, // 10MB buffer to handle large outputs
  }).trim();

  if (gitLog) {
    const commits = gitLog.split('\n');
    const maxCommits = 50;
    const limitedCommits = commits.slice(0, maxCommits);

    const tableRows = [
      '### Changelog',
      '',
      '| Commit | Author | Date/Time | Subject |',
      '| ------ | ------ | --------- | ------- |',
    ];

    limitedCommits.forEach(commit => {
      const [hash, author, email, timestamp, subject] = commit.split('\0');
      // Escape pipe characters in the subject to avoid breaking the markdown table
      const escapedSubject = subject.replace(/\|/g, '\\|');
      // Create links for commit hash and description
      const commitUrl = `${DEVTOOLS_FRONTEND_REPO_URL}/commit/${hash}`;
      const hashLink = `[${hash}](${commitUrl})`;
      const subjectLink = `[${escapedSubject}](${commitUrl})`;
      const authorUnixname = email.endsWith('@meta.com')
        ? email.slice(0, -'@meta.com'.length)
        : undefined;
      const authorText =
        authorUnixname != null
          ? `${author} (@${authorUnixname})`
          : `${author} (${email})`;
      tableRows.push(
        `| ${hashLink} | ${authorText} | ${timestamp} | ${subjectLink} |`,
      );
    });

    if (commits.length > maxCommits) {
      tableRows.push(
        `| ... | ... | ... | ... | ${commits.length - maxCommits} more commit${
          commits.length - maxCommits > 1 ? 's' : ''
        } not shown |`,
      );
    }

    changelogTable = tableRows.join('\n');
  }
  return changelogTable;
}

/**
 * @type {(options: Readonly<{
 *   baseGitRevision: string,
 *   checkoutPath: string,
 *   commitBackend: CommitBackend,
 *   noBuild: boolean,
 *   packagePath: string,
 *   scratchPath: string,
 * }>) => Promise<void>}
 */
async function commitSync({
  baseGitRevision,
  checkoutPath,
  commitBackend,
  noBuild,
  packagePath,
  scratchPath,
}) {
  process.stdout.write('Committing updated files\n');
  const baseGitRevisionShort = baseGitRevision.slice(0, 7);
  const newGitRevision = await readGitRevision(packagePath);
  const newGitRevisionShort = newGitRevision.slice(0, 7);

  // Generate the changelog table
  const changelogTable = await generateChangelogTable(
    checkoutPath,
    baseGitRevision,
    newGitRevision,
  );

  const revisionRange = `${baseGitRevisionShort}...${newGitRevisionShort}`;
  const title =
    (noBuild ? 'DO NOT LAND ' : '') +
    `[RN] Update debugger-frontend from ${revisionRange}`;
  const changelogEntry = `[Internal] - Update \`@react-native/debugger-frontend\` from ${revisionRange}`;
  const compareUrl = `${DEVTOOLS_FRONTEND_REPO_URL}/compare/${baseGitRevision}...${newGitRevision}`;
  const summary =
    'Resyncs `@react-native/debugger-frontend` from GitHub - see ' +
    '`rn-chrome-devtools-frontend` ' +
    `[changelog](${compareUrl}).`;

  const commitMessage =
    commitBackend
      .messageBlocks({title, summary, changelogTable, changelogEntry})
      .filter(block => block !== '')
      .join('\n\n') + '\n';

  const commitMessageFile = path.join(scratchPath, 'commit-msg');
  await fs.writeFile(commitMessageFile, commitMessage);
  for (const [cmd, args] of commitBackend.commit(
    packagePath,
    commitMessageFile,
  )) {
    await spawnSafe(cmd, args, {cwd: packagePath});
  }
}

if (require.main === module) {
  void main();
}
