/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

/**
 * Captures every visual flow in one Maestro invocation, so the JVM and
 * driver startup (around two minutes on an iOS simulator) is paid once per
 * job rather than once per flow. Flows that fail are rerun, and only those,
 * on later attempts. Screenshots that then differ from the baseline, or
 * have none, are retaken once (see retake.js).
 *
 * Maestro only writes `takeScreenshot` files inside each run's own output
 * folder, as `<run>/<timestamp>/<flow>/takeScreenshot/<path>.png`. Flows write
 * to `${VISUAL_OUTPUT_DIR}/<test ID>`, so with `VISUAL_OUTPUT_DIR` set to a
 * relative folder name, each run's screenshots are copied from there into the
 * output directory.
 */

const {readAndroidEnvironment, readIosEnvironment} = require('./manifest');
const {retakeScreenshots, screenshotIds} = require('./retake');
const {storageLocation} = require('./storage');
const childProcess = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const MAESTRO = path.join(process.env.HOME ?? '', '.maestro/bin/maestro');
// Where the workflow uploads Maestro's logs from, so each run's logs are kept.
const RUNS_DIR = path.join(process.env.HOME ?? '', '.maestro/tests');
const SCREENSHOT_FOLDER = 'visual';
const DEFAULT_ATTEMPTS = 3;
const ATTEMPT_TIMEOUT_MS = 30 * 60 * 1000;

const usage = `
node capture.js <platform> <app_path> <app_id> <flows_dir> <output_dir> [ios_udid]

Installs the app, then runs every flow in <flows_dir> in one Maestro
invocation, writing screenshots under <output_dir>. Failed flows are retried
up to ${DEFAULT_ATTEMPTS} attempts in total (VISUAL_CAPTURE_ATTEMPTS). With
VISUAL_CONFIG set to the visual config, screenshots that differ from the
baseline in the bucket it names, or have none, are retaken once, and the IDs
of new screenshots whose two captures differ are written as a JSON array to
VISUAL_UNSTABLE_PATH.
`;

/** The flows directly inside `flowsDir`, sorted. Helpers live elsewhere. */
function collectFlows(flowsDir) {
  const flows = fs
    .readdirSync(flowsDir, {withFileTypes: true})
    .filter(entry => entry.isFile() && /\.ya?ml$/.test(entry.name))
    .map(entry => path.join(flowsDir, entry.name))
    .sort();
  flowsByReportName(flows);
  return flows;
}

/**
 * Maps Maestro's report names to flow paths. Maestro reports a flow under its
 * file name without the extension, so names must be unique.
 */
function flowsByReportName(flows) {
  const byName = new Map();
  for (const flow of flows) {
    const name = path.basename(flow).replace(/\.ya?ml$/, '');
    const existing = byName.get(name);
    if (existing != null) {
      throw new Error(
        `${existing} and ${flow} would both report as '${name}'. Rename one.`,
      );
    }
    byName.set(name, flow);
  }
  return byName;
}

/**
 * The flows a Maestro JUnit report marks as anything but SUCCESS, in report
 * order, matched by the report's file path or, failing that, its name. Throws
 * on a report entry that matches none of `flows`.
 */
function failedFlowsFromJUnit(report, flows) {
  const byName = flowsByReportName(flows);
  const failed = [];
  for (const [, attributes] of report.matchAll(/<testcase\b([^>]*)>/g)) {
    const name = /\bname="([^"]*)"/.exec(attributes)?.[1];
    const file = /\bfile="([^"]*)"/.exec(attributes)?.[1];
    const status = /\bstatus="([^"]*)"/.exec(attributes)?.[1];
    if (name == null || status === 'SUCCESS') {
      continue;
    }
    const flow =
      flows.find(candidate => path.resolve(candidate) === file) ??
      byName.get(name);
    if (flow == null) {
      throw new Error(`The Maestro report has an unknown flow '${name}'`);
    }
    failed.push(flow);
  }
  return failed;
}

function maestroArgs({flows, appId, runDir, reportPath, udid, attempt}) {
  return [
    ...(udid != null ? [`--udid=${udid}`] : []),
    'test',
    ...flows,
    '--format=junit',
    `--output=${reportPath}`,
    `--test-output-dir=${runDir}`,
    '-e',
    `APP_ID=${appId}`,
    '-e',
    `VISUAL_OUTPUT_DIR=${SCREENSHOT_FOLDER}`,
    // The first attempt installs the driver. Retries reuse it.
    ...(attempt > 1 ? ['--no-reinstall-driver'] : []),
  ];
}

/**
 * Copies the screenshots a Maestro run wrote under `runDir` into `outputDir`,
 * replacing any from an earlier run.
 */
function collectScreenshots(runDir, outputDir) {
  if (!fs.existsSync(runDir)) {
    return;
  }
  for (const run of fs.readdirSync(runDir, {withFileTypes: true})) {
    if (!run.isDirectory()) {
      continue;
    }
    const runPath = path.join(runDir, run.name);
    for (const flow of fs.readdirSync(runPath, {withFileTypes: true})) {
      const screenshots = path.join(
        runPath,
        flow.name,
        'takeScreenshot',
        SCREENSHOT_FOLDER,
      );
      if (flow.isDirectory() && fs.existsSync(screenshots)) {
        fs.cpSync(screenshots, outputDir, {recursive: true});
      }
    }
  }
}

/**
 * The `flows` that take screenshots but have none in `outputDir`. A flow can
 * pass without its screenshots reaching `outputDir`, for example if Maestro
 * changes where it writes them, so these count as failed.
 */
function flowsMissingScreenshots(flows, outputDir) {
  return flows.filter(flow => {
    const ids = screenshotIds(fs.readFileSync(flow, 'utf8'));
    return (
      ids.length > 0 &&
      !ids.some(id => fs.existsSync(path.join(outputDir, `${id}.png`)))
    );
  });
}

function installApp(platform, appPath, udid) {
  if (platform === 'android') {
    childProcess.execFileSync('adb', ['install', '-r', appPath], {
      stdio: 'inherit',
    });
  } else {
    childProcess.execFileSync('xcrun', ['simctl', 'install', udid, appPath], {
      stdio: 'inherit',
    });
  }
}

function runAttempt(args) {
  const result = childProcess.spawnSync(MAESTRO, args, {
    stdio: 'inherit',
    timeout: ATTEMPT_TIMEOUT_MS,
    env: {
      ...process.env,
      MAESTRO_CLI_NO_ANALYTICS: '1',
      MAESTRO_CLI_ANALYSIS_NOTIFICATION_DISABLED: 'true',
      MAESTRO_DRIVER_STARTUP_TIMEOUT: '180000',
    },
  });
  if (result.error != null) {
    throw result.error;
  }
  return result.status;
}

/**
 * Runs `flows` in one Maestro invocation and copies their screenshots into
 * `outputDir`. Returns Maestro's exit status.
 */
function runMaestro({
  flows,
  appId,
  udid,
  attempt,
  reportPath,
  runName,
  outputDir,
}) {
  const runDir = path.join(RUNS_DIR, runName);
  fs.rmSync(runDir, {recursive: true, force: true});
  const status = runAttempt(
    maestroArgs({flows, appId, runDir, reportPath, udid, attempt}),
  );
  collectScreenshots(runDir, outputDir);
  return status;
}

function writeSummary(lines) {
  const text = `${lines.join('\n')}\n`;
  console.info(text);
  if (process.env.GITHUB_STEP_SUMMARY) {
    fs.appendFileSync(process.env.GITHUB_STEP_SUMMARY, text);
  }
}

async function main(args = process.argv.slice(2)) {
  const [platform, appPath, appId, flowsDir, outputDir, udid] = args;
  if (
    !['android', 'ios'].includes(platform) ||
    outputDir == null ||
    (platform === 'ios' && udid == null)
  ) {
    throw new Error(usage);
  }
  const attempts = Number(
    process.env.VISUAL_CAPTURE_ATTEMPTS ?? DEFAULT_ATTEMPTS,
  );
  const allFlows = collectFlows(flowsDir);
  fs.mkdirSync(outputDir, {recursive: true});
  installApp(platform, appPath, udid);

  const summary = [`### Visual capture (${platform})`, ''];
  let pending = allFlows;
  for (let attempt = 1; attempt <= attempts && pending.length > 0; attempt++) {
    const reportPath = path.resolve(`visual-capture-report-${attempt}.xml`);
    const started = Date.now();
    console.info(
      `Attempt ${attempt}/${attempts}: ${pending.length} flow(s) in one Maestro run`,
    );
    const status = runMaestro({
      flows: pending,
      appId,
      udid,
      attempt,
      reportPath,
      runName: `visual-attempt-${attempt}`,
      outputDir,
    });
    const report = fs.existsSync(reportPath)
      ? fs.readFileSync(reportPath, 'utf8')
      : '';
    const failed = failedFlowsFromJUnit(report, pending);
    if (status !== 0 && failed.length === 0) {
      // Maestro failed without attributing it to a flow, for example because
      // it could not reach the device. Retrying won't help.
      throw new Error(`Maestro exited with ${status} without a failed flow`);
    }
    for (const flow of flowsMissingScreenshots(
      pending.filter(candidate => !failed.includes(candidate)),
      outputDir,
    )) {
      console.error(`${flow} passed, but none of its screenshots were found`);
      failed.push(flow);
    }
    summary.push(
      `Attempt ${attempt}: ${pending.length - failed.length} of ${pending.length} flow(s) passed in ${Math.round((Date.now() - started) / 1000)} s`,
    );
    pending = failed;
  }

  if (pending.length > 0) {
    summary.push('', `Failed after ${attempts} attempt(s):`);
    summary.push(...pending.map(flow => `- \`${flow}\``));
  }

  const configPath = process.env.VISUAL_CONFIG;
  if (configPath != null && configPath !== '') {
    try {
      const {publicBaseUrl} = storageLocation(
        JSON.parse(fs.readFileSync(configPath, 'utf8')),
      );
      const {unstable, lines} = await retakeScreenshots({
        platform,
        environment:
          platform === 'android'
            ? readAndroidEnvironment()
            : readIosEnvironment(udid),
        flows: allFlows,
        outputDir,
        publicBaseUrl,
        runFlows: (flows, retakeDir) =>
          runMaestro({
            flows,
            appId,
            udid,
            attempt: attempts + 1,
            reportPath: path.resolve('visual-capture-report-retake.xml'),
            runName: 'visual-retake',
            outputDir: retakeDir,
          }),
      });
      if (lines.length > 0) {
        summary.push('', ...lines);
      }
      if (process.env.VISUAL_UNSTABLE_PATH) {
        fs.writeFileSync(
          process.env.VISUAL_UNSTABLE_PATH,
          `${JSON.stringify(unstable)}\n`,
        );
      }
    } catch (error) {
      // The original screenshots are still valid, so compare goes ahead
      // with them.
      console.warn('Retaking screenshots failed:', error);
    }
  }
  writeSummary(summary);
  if (pending.length > 0) {
    process.exitCode = 1;
  }
}

if (require.main === module) {
  main().catch(error => {
    console.error(error);
    process.exitCode = 1;
  });
}

module.exports = {
  collectFlows,
  collectScreenshots,
  failedFlowsFromJUnit,
  flowsMissingScreenshots,
  maestroArgs,
};
