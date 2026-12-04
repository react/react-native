# Measuring HelloWorld launch on iOS

`yarn measure-launch ios` launches the Release build of HelloWorld on an iOS simulator several times. It prints how long the app takes to show its first frame and its React content. CI runs it after the Release build in the `test_ios_helloworld` job, adds the table to the job summary, and uploads all launches as the `helloworld-launch-metrics` artifact.

## How it works

HelloWorld includes a small probe, [`ios/HelloWorld/LaunchMetrics.m`](../ios/HelloWorld/LaunchMetrics.m). It does nothing unless the app is launched with `-LaunchMetrics YES`. When it is on:

- It starts just before `main()`, from a constructor function. The app's Swift code does not call it.
- After each Core Animation commit on the main thread, it looks at the React views (under `RCTRootComponentView`) that are on the screen. It records each commit that changes the number of views in the windows, the number of React views on the screen, or the position or size of a React view on the screen.
- There are two kinds of commits, and the probe records both. On iOS 18 and later, UIKit lays out and commits its views in UI updates. The probe sees these commits with a passive `UIUpdateLink` (in the `afterCATransactionCommit` phase), which does not request more updates. Changes made outside a UI update are committed by Core Animation's run loop observer, and the probe runs right after it.
- It records the time of some startup events (see the table below).
- After 3 seconds, it writes one JSON line to `Documents/LaunchMetrics.jsonl` in the app's container.

The command reads that file and prints the median and the 25th and 75th percentiles of each value. It fails when a launch writes no result, or shows no React content.

## Run it

```sh
cd private/helloworld
yarn bootstrap ios
yarn build ios --prod
yarn bundle ios --prod
yarn measure-launch ios
```

Options:

| Option                  | Meaning                                                                                                                                                                                                                  |
| ----------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `--device <nameOrUDID>` | The simulator. The default, `simulator`, uses the booted iPhone simulator, or boots the iPhone with the newest iOS.                                                                                                      |
| `--runs <n>`            | Measured launches for each variant. Default: 10.                                                                                                                                                                         |
| `--warmup <n>`          | Launches before them that do not count. Default: 1.                                                                                                                                                                      |
| `--variant <spec>`      | `name` or `name=-Arg1 YES -Arg2 NO`. The arguments go to the app, where `NSUserDefaults` reads them. Repeat the option to compare variants. Their launches are interleaved, so that they share the state of the machine. |
| `--marks <names>`       | Comma-separated notification names. The probe records the time of the first one of each, under its name.                                                                                                                 |
| `--no-install`          | Do not install the app before the launches.                                                                                                                                                                              |
| `--json <path>`         | Also write the summaries and every launch, with each commit that the probe recorded.                                                                                                                                     |
| `--markdown <path>`     | Also append a Markdown table, such as `$GITHUB_STEP_SUMMARY`.                                                                                                                                                            |

## Values

Times are in milliseconds after the probe started, just before `main()`. The time before it is mostly the system loading the app. It is slow and changes a lot on a simulator, and React Native does not control it. A "frame" is a main-thread Core Animation commit, not the moment the display shows it.

| Value                 | Meaning                                                                                                                                                                                                       |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `contentInFirstFrame` | The number of launches in which the first frame already had React content.                                                                                                                                    |
| `firstFrame`          | The first commit with a visible window.                                                                                                                                                                       |
| `firstContentFrame`   | The first commit with at least one React view on the screen.                                                                                                                                                  |
| `contentStable`       | The last commit that changed the React views on the screen (their number, positions or sizes). HelloWorld renders again when it gets the safe area insets, so this is usually later than `firstContentFrame`. |
| `didFinishLaunching`  | `UIApplicationDidFinishLaunchingNotification`.                                                                                                                                                                |
| `sceneWillConnect`    | `UISceneWillConnectNotification`. HelloWorld starts React Native in its scene delegate.                                                                                                                       |
| `bundleLoaded`        | The JavaScript bundle has run (`RCTInstanceDidLoadBundle`).                                                                                                                                                   |
| `contentDidAppear`    | `RCTContentDidAppearNotification`, posted after the first React views are mounted.                                                                                                                            |
| `beforeStart`         | The time from process start to the probe start.                                                                                                                                                               |

## Limits

- Simulator times change from machine to machine and from run to run. Compare only results from the same machine, measured close in time. To compare two builds, measure them one after the other with the same options.
- CI machines are shared, so one CI result is not a precise number. Use it to see large changes, and to check that the app starts.
- The probe counts views after every commit. This adds a small cost to the main thread.
