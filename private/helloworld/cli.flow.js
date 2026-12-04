/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {run} from './lib/cli';
import {getExistingPath, pauseWatchman} from './lib/filesystem';
import {
  bootSimulator,
  getDependencyManager,
  getSimulatorDetails,
  getXcodeBuildSettings,
  hasPodInstalled,
  launchApp,
  launchSimulator,
} from './lib/ios';
import {
  bootSimulator as bootSimulatorForLaunch,
  formatMarkdown,
  formatTable,
  installApp,
  measureLaunch,
  parseVariant,
} from './lib/launchMetrics';
import {android, app, apple} from '@react-native/core-cli-utils';
import {Command, Option, program} from 'commander';
import {Listr} from 'listr2';
import {appendFileSync, readFileSync, writeFileSync} from 'node:fs';
import path from 'node:path';

program.version(JSON.parse(readFileSync('./package.json', 'utf8')).version);

const bootstrap = program.command('bootstrap');

const cwd = {
  ios: path.join(__dirname, 'ios'),
  android: path.join(__dirname, 'android'),
  root: __dirname,
};

const possibleHermescPaths = [
  // OSS checkout
  'destroot/bin/hermesc',
  // internal
  'build_host_hermesc/bin/hermesc',
];

type BootstrapOptions = {
  arch: 'old' | 'new',
  jsvm: 'hermes' | 'jsc',
  frameworks?: 'static' | 'dynamic',
};

bootstrap
  .command('ios')
  .description('Bootstrap iOS')
  .addOption(
    new Option('--arch <arch>', "Choose React Native's architecture")
      .choices(['new', 'old'])
      .default('new'),
  )
  .addOption(
    new Option(
      '--frameworks <linkage>',
      'Use frameworks instead of static libraries',
    )
      .choices(['static', 'dynamic'])
      .default(undefined),
  )
  .addOption(
    new Option('--jsvm <vm>', 'Choose VM used on device')
      .choices(['jsc', 'hermes'])
      .default('hermes'),
  )
  .action(async ({jsvm, arch, frameworks}: BootstrapOptions) => {
    await run(
      apple.bootstrap({
        cwd: cwd.ios,
        frameworks,
        hermes: jsvm === 'hermes',
        newArchitecture: arch === 'new',
      }),
    );
  });

type BuildOptions = {
  device: string,
  arch: 'old' | 'new',
  prod: boolean,
};

const optionalBool = (value: string | void) => value?.toLowerCase() === 'true';

type BuildSettings = {
  appPath: string,
  bundleId: string,
  bundleBuildDir: string,
  bundleResourceDir: string,
};

const getBuildSettings = (mode: 'Debug' | 'Release'): BuildSettings => {
  const xcode = getXcodeBuildSettings(cwd.ios, mode)[0].buildSettings;
  return {
    appPath: path.join(xcode.TARGET_BUILD_DIR, xcode.EXECUTABLE_FOLDER_PATH),
    bundleId: xcode.PRODUCT_BUNDLE_IDENTIFIER,
    bundleBuildDir: xcode.CONFIGURATION_BUILD_DIR,
    bundleResourceDir: path.join(
      xcode.CONFIGURATION_BUILD_DIR,
      xcode.UNLOCALIZED_RESOURCES_FOLDER_PATH,
    ),
  };
};

const build = program.command('build');

type AndroidBuildOptions = {
  device: string,
  arch: 'old' | 'new',
  jsvm: 'hermes' | 'jsc',
  prod: boolean,
  P: string[],
};

build
  .command('android')
  .addOption(
    new Option('--arch <arch>', "Choose React Native's architecture")
      .choices(['new', 'old'])
      .default('new'),
  )
  .addOption(
    new Option('--jsvm <vm>', 'Choose VM used on device')
      .choices(['jsc', 'hermes'])
      .default('hermes'),
  )
  .option('--prod', 'Production build', () => true, false)
  .addOption(
    new Option('-P <value>', 'Additional Gradle project properties')
      .argParser((value, previous: string[] = []) => previous.concat(value))
      .default([]),
  )
  .action(
    async ({prod, jsvm, arch, P}: AndroidBuildOptions, options: Command) => {
      const mode = prod ? 'Release' : 'Debug';
      const {assemble} = android({
        cwd: cwd.android,
        hermes: jsvm === 'hermes',
        mode,
        name: 'app',
        newArchitecture: arch === 'new',
      });
      await run(assemble(...P.map(prop => `-P${prop}`), ...options.args));
    },
  );

build
  .command('ios')
  .description('Builds your app for iOS')
  .option(
    '--device',
    'Any simulator or a specific device (choices: "simulator", "device", other)',
    'simulator',
  )
  .option('--prod', 'Production build', () => true, false)
  .action(async ({device: _device, prod}: BuildOptions) => {
    const mode = prod ? 'Release' : 'Debug';

    let destination = 'simulator';
    switch (_device) {
      case 'simulator':
        break;
      case 'device':
        const device = await getSimulatorDetails(_device);
        destination = `id=${device.udid}`;
        break;
      default:
        destination = _device;
        break;
    }

    const dependencyManager = getDependencyManager(cwd.ios);
    const isWorkspace = dependencyManager === 'cocoapods';

    await pauseWatchman(async () => {
      await run(
        apple.build({
          isWorkspace,
          name: isWorkspace ? 'HelloWorld.xcworkspace' : 'HelloWorld.xcodeproj',
          mode,
          scheme: 'HelloWorld',
          dependencyManager,
          cwd: cwd.ios,
          env: {
            SKIP_BUNDLING: 'true',
          },
          destination,
        }),
      );
    });
  });

const getJSVMConfig = (): {
  jsvm: 'hermes' | 'jsc',
  hermes: {path: string, hermesc: string},
} => {
  if (getDependencyManager(cwd.ios) === 'swiftpm') {
    // A SwiftPM app has no Pods/hermes-engine. Like react-native-xcode.sh, use
    // the hermesc of the hermes-compiler package that react-native depends on.
    return {
      jsvm: 'hermes',
      hermes: {
        path: path.dirname(
          require.resolve('hermes-compiler/package.json', {
            paths: [path.dirname(require.resolve('react-native/package.json'))],
          }),
        ),
        hermesc: 'hermesc/osx-bin/hermesc',
      },
    };
  }

  const isHermesInstalled = hasPodInstalled(cwd.ios, 'hermes-engine');

  // Validate only after initial build, as hermesc may not be prebuilt
  const hermesFolder = path.join(cwd.ios, 'Pods/hermes-engine');
  const hermesc = getExistingPath(hermesFolder, possibleHermescPaths);

  if (hermesc == null && isHermesInstalled) {
    throw new Error(
      `Unable to find hermesc at:\n-${possibleHermescPaths
        .map(line => ' - ' + line)
        .join('\n')}`,
    );
  }

  return {
    jsvm: isHermesInstalled ? 'hermes' : 'jsc',
    hermes: {path: hermesFolder, hermesc: hermesc ?? ''},
  };
};

type BundleOptions = {
  prod: boolean,
  watch: boolean,
};

const bundle = program.command('bundle');

bundle
  .command('ios')
  .option('--watch', 'Watch and update JS changes', optionalBool, false)
  .option('--prod', 'Production build', () => true, false)
  .action(async ({prod, watch}: BundleOptions) => {
    const mode = prod ? 'Release' : 'Debug';

    const settings = await getBuildSettings(mode);
    const {jsvm, hermes} = getJSVMConfig();

    // Metro: src -> js
    const jsBundlePath = path.join(settings.bundleBuildDir, 'main.jsbundle.js');
    // Hermes: js -> Hermes Byte Code
    const binaryBundlePath = path.join(
      settings.bundleResourceDir,
      'main.jsbundle',
    );

    const bundler = watch
      ? app.bundle({
          mode: 'watch',
          cwd: cwd.root,
          entryFile: 'index.js',
          platform: 'ios',
          outputJsBundle: jsBundlePath,
          minify: false,
          optimize: false,
          outputSourceMap: settings.bundleResourceDir,
          outputBundle: binaryBundlePath,
          dev: !prod,
          jsvm,
          hermes,
          callback: metroProcess => {
            const readline = require('node:readline');
            readline.emitKeypressEvents(process.stdin);
            process.stdout.write('Press any key to close Metro...');
            // $FlowFixMe[prop-missing]
            process.stdin.setRawMode(true);
            process.stdin.once('keypress', () => {
              metroProcess.kill('SIGTERM');
            });
          },
        })
      : app.bundle({
          mode: 'bundle',
          cwd: cwd.root,
          entryFile: 'index.js',
          platform: 'ios',
          outputJsBundle: jsBundlePath,
          minify: false,
          optimize: false,
          outputSourceMap: settings.bundleResourceDir,
          outputBundle: binaryBundlePath,
          dev: !prod,
          jsvm,
          hermes,
        });

    // JS Bundle
    await run(bundler);
  });

type ShipOptions = {
  prod: boolean,
  device: string,
};

const installAndRun = program.command('install-and-run');

installAndRun
  .command('ios')
  .option('--prod', 'Production build')
  .option('--device', 'Any simulator or a specific device', 'simulator')
  .action(async ({device: _device, prod}: ShipOptions) => {
    const [device, settings] = await Promise.all([
      getSimulatorDetails(_device),
      getBuildSettings(prod ? 'Release' : 'Debug'),
    ]);

    const {install} = apple.ios.install({
      cwd: cwd.ios,
      device: device.udid,
      appPath: settings.appPath,
      bundleId: settings.bundleId,
    });

    await new Listr([
      {
        title: 'Booting simulator',
        task: (_: unknown, task) => {
          if (device.state === 'Booted') {
            task.skip('Simulator currently Booted');
          } else {
            return bootSimulator(device);
          }
        },
      },
      {
        title: 'Launching simulator',
        task: () => launchSimulator(device),
      },
      {
        title: 'Installing app on simulator',
        task: () => install.action(),
      },
      {
        title: 'Launching app on simulator',
        task: () => launchApp(device.udid, settings.bundleId),
      },
    ]).run();
  });

type MeasureLaunchOptions = {
  device: string,
  runs: string,
  warmup: string,
  duration: string,
  variant: Array<string>,
  marks: string,
  install: boolean,
  json?: string,
  markdown?: string,
};

const collect = (value: string, previous: Array<string>) => [
  ...previous,
  value,
];

const measureLaunchCommand = program.command('measure-launch');

measureLaunchCommand
  .command('ios')
  .description(
    'Launches the Release build on a simulator several times, and prints how long it takes to show React content',
  )
  .option(
    '--device <nameOrUDID>',
    'Simulator. "simulator" uses the booted iPhone, or boots one.',
    'simulator',
  )
  .option('--runs <n>', 'Measured launches for each variant', '10')
  .option('--warmup <n>', 'Launches before them that do not count', '1')
  .option('--duration <ms>', 'How long the app records each launch', '3000')
  .option(
    '--variant <spec>',
    'Compare variants: "name" or "name=-Arg1 YES -Arg2 NO". The arguments go to the app. Repeat for each variant.',
    collect,
    [],
  )
  .option(
    '--marks <names>',
    'Comma-separated notification names to record as marks',
    '',
  )
  .option('--no-install', 'Use the app that is already installed')
  .option('--json <path>', 'Also write the summaries and all launches here')
  .option(
    '--markdown <path>',
    'Also append a Markdown table here, such as $GITHUB_STEP_SUMMARY',
  )
  .action(async (options: MeasureLaunchOptions) => {
    const runs = Number(options.runs);
    const warmup = Number(options.warmup);
    const durationMs = Number(options.duration);
    if (!(runs > 0) || !(warmup >= 0) || !(durationMs > 0)) {
      throw new Error('--runs, --warmup and --duration must be numbers.');
    }
    // Debug builds load the bundle from Metro, so only Release is measured.
    const settings = getBuildSettings('Release');
    const udid = bootSimulatorForLaunch(options.device);
    if (options.install) {
      installApp(udid, settings.appPath);
    }
    const variants = options.variant.map(parseVariant);
    if (variants.length === 0) {
      variants.push({name: 'default', launchArgs: []});
    }

    const {summaries, launches, missing} = await measureLaunch({
      udid,
      bundleId: settings.bundleId,
      runs,
      warmup,
      durationMs,
      variants,
      marks: options.marks.split(',').filter(name => name !== ''),
      onLaunch: (launch, total, variant) => {
        process.stdout.write(`\rLaunch ${launch}/${total} ${variant}    `);
      },
    });
    process.stdout.write('\n');

    console.log(formatTable(summaries));
    if (options.json != null) {
      writeFileSync(
        options.json,
        JSON.stringify({summaries, launches}, null, 2) + '\n',
      );
    }
    if (options.markdown != null) {
      appendFileSync(options.markdown, formatMarkdown(summaries) + '\n');
    }
    if (missing > 0) {
      throw new Error(
        `${missing} launches did not write a result. Is the app a Release build with ios/HelloWorld/LaunchMetrics.m?`,
      );
    }
    const blank = Object.values(launches)
      .flat()
      .filter(launch => launch.firstContentFrameMs == null).length;
    if (blank > 0) {
      throw new Error(`${blank} launches showed no React content.`);
    }
  });

if (require.main === module) {
  program.parse();
}

export default program;
