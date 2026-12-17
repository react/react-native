# React Native

A framework for building native applications using React.

## Repo structure

React Native is a monorepo: the `react-native` package, the packages published alongside it, and the apps and tooling used to develop them.

| Path | Contents |
| --- | --- |
| `packages/react-native/Libraries` | Legacy JavaScript source (Flow); existing modules can be updated in place |
| `packages/react-native/src/private` | JavaScript source (Flow) — add new module files here, even when most of the subsystem still lives in `Libraries` |
| `packages/react-native/ReactCommon` | Shared C++ — Fabric renderer, TurboModules, JSI, Yoga, `jsinspector-modern` |
| `packages/react-native/ReactAndroid` | Android runtime (Kotlin, Java, JNI) |
| `packages/react-native/{React,ReactApple}` | Apple runtime (Objective-C++, Swift) |
| `packages/rn-tester` | RNTester — test app showcasing each core component and API, plus a `Playground` scratch surface |
| `packages/*` | Other published packages — Metro config, Codegen, ESLint config, dev-middleware, React Native DevTools frontend |
| `private/*` | Unpublished — the `helloworld` sample app, the `react-native-fantom` test runner |
| `scripts/*` | Repository tooling — build, test, release, and CI scripts |

See the [JavaScript source layout guide](packages/react-native/src/private/__docs__/README.md)
for how to choose a directory for a new module. Extend an existing test suite
when it covers the behavior, even if it's still under `Libraries`; don't split
it just because a new module lives in `src/private`.

Architecture notes live in `__docs__` directories beside the code they describe, indexed by [`__docs__/README.md`](__docs__/README.md). Treat them as reference for the subsystem you are working in, not as required reading.

## Environment

- Yarn v1, pinned via `packageManager`. Run commands from the repository root.
- JavaScript work — lint, type checks, Jest, Metro — needs only Node and Yarn, on any platform.
- Native builds need a platform toolchain: Xcode with CocoaPods or Swift Package Manager for iOS (macOS only), and the Android SDK and NDK with Gradle for Android. See [Building from source](https://reactnative.dev/contributing/how-to-build-from-source).

## Common commands

| Command | Purpose |
| --- | --- |
| `yarn test <path>` | Jest tests, found in `__tests__` directories and named `*-test.js` |
| `yarn fantom <path>` | [Fantom](private/react-native-fantom/__docs__/README.md) integration tests, named `*-itest.js`, `*-itest.ts` or `*-itest.tsx` — builds a native tester on first run |
| `yarn lint` | ESLint (`--max-warnings 0`) |
| `yarn flow-check` | Flow |
| `yarn format` | Format JavaScript/TypeScript, C/C++/Objective-C/protobuf, Kotlin, Java, Python, and Swift sources |
| `yarn format-check` | Check all repository formatting without changing files |
| `yarn format-<language>` | Format one language: `javascript`, `cpp`, `kotlin`, `java`, `python`, or `swift` |
| `yarn format-check-<language>` | Check one language without changing files |

JavaScript CI is the `lint`, `test_js`, and `build_js_types` jobs in [`.github/workflows/test-all.yml`](.github/workflows/test-all.yml); Fantom and the native platforms have their own jobs.

Before adding or extending a JavaScript test, read [Fantom or Jest?](private/react-native-fantom/__docs__/README.md#fantom-or-jest) to choose the test runner.
For Fantom tests, follow [Test structure](private/react-native-fantom/__docs__/README.md#test-structure), including the [React component pattern](private/react-native-fantom/__docs__/README.md#react-components), and [Test setup and cleanup](private/react-native-fantom/__docs__/README.md#test-setup-and-cleanup) to scope hooks to the smallest `describe` that needs them.

The formatting command uses pinned npm packages for Kotlin and Java and installs pinned Ruff through Python. To format every language, install a JDK with Java 17 or newer, Python 3 with pip, and a Swift 6.3 or newer toolchain in addition to Node and Yarn. Each language wrapper checks its own requirements and prints installation guidance when something is missing; `yarn format` then skips that language and continues formatting the others. Swift formatting accepts either `swift-format` or `swift format` from the installed toolchain.

## Gotchas

- `yarn install` dirties the working tree: a `preinstall` hook (`scripts/try-set-hermes-compiler-prebuilt.js`) resolves the `hermes-compiler` placeholder in `packages/react-native/package.json` (`0.0.0` → a real version) and touches `yarn.lock`. Expected — do not commit it.
- Metro cannot bundle until codegen is built once — `yarn --cwd packages/react-native-codegen build`. Without it, bundling fails with `Cannot find module '@react-native/codegen/lib/parsers/flow/parser'`. Every other package runs from source — `yarn build` is not needed for development (see [`scripts/build/README.md`](scripts/build/README.md)).

## Android networking compatibility

- Keep shared Android Java and Kotlin sources, including devsupport code, source-compatible with OkHttp 3.14.9 and OkHttp 5. Downstream consumers build React Native from source with OkHttp 3 even when the OSS build and tests select a newer version, and apps that depend on OkHttp 5 run React Native with it.
- Use APIs available in OkHttp 3, OkHttp 5 and the version configured in this repository. Avoid APIs and Kotlin extensions introduced after OkHttp 3, such as `okhttp3.HttpUrl.Companion.toHttpUrlOrNull`; use compatible APIs such as `Request.Builder().url(...)` for URL validation. The `okhttp3` package name is also used by newer major versions and does not establish compatibility.
- `Response.body()` is declared nullable before OkHttp 5 and non-null from OkHttp 5 on. Before comparing it with null or calling it with `?.`, assign it to an explicitly nullable value, such as `val body: ResponseBody? = response.body()`, so the code compiles without warnings on every version.
- Don't use `okhttp-urlconnection` (`okhttp3.JavaNetCookieJar`, `okhttp3.JavaNetAuthenticator`) in main sources. Each `JavaNetCookieJar` release calls internals of its own OkHttp major version, and 4.9.2's crashes apps that depend on OkHttp 5 (#52945). To store cookies in a `CookieHandler`, use `CookieHandlerCookieJar`. ReactAndroid still declares `okhttp-urlconnection` as an `api` dependency for code that uses it through React Native, and `CookieHandlerCookieJarTest` uses it as its reference implementation.
- When introducing or changing OkHttp usage, compile the affected sources and run the relevant tests with each OkHttp version in the `test_android_okhttp` matrix in `.github/workflows/test-all.yml`, and with the repository's configured version. `./gradlew --init-script .github/workflow-scripts/okhttp-compat.gradle -PokhttpCompatVersion=3.14.9 -PenableWarningsAsErrors=true :packages:react-native:ReactAndroid:verifyOkHttpCompatibility` compiles ReactAndroid and runs its JVM tests with the given version. Passing tests with a newer OkHttp version does not verify OkHttp 3 source compatibility. Report the selected versions, exact commands and results in the PR test plan, and state any compatibility check you could not run.

## Verification: Running RNTester

Needed only for changes that have to be seen running, such as user interface behavior.

`yarn start` serves [RNTester](packages/rn-tester/README.md) over Metro at `http://localhost:8081`; `yarn android` builds and installs it on Android. Check the bundler with `curl "http://localhost:8081/js/RNTesterApp.bundle?platform=ios&dev=true"`.

## Generated code

Never hand-edit generated output — change the source and regenerate. CI validates the committed snapshots.

- Native modules and components are declared by JavaScript specs (`Native*.js`, `*NativeComponent.js`); their native counterparts are generated at build time.
- Feature flags are declared in `packages/react-native/scripts/featureflags/ReactNativeFeatureFlags.config.js`; `yarn featureflags` regenerates the JavaScript, Java, and C++ accessors.
- JavaScript sources are typed with Flow, and the public API is exported from `packages/react-native/index.js`. TypeScript types are generated from those sources, and `packages/react-native/ReactNativeApi.d.ts` is a committed snapshot of that API — run `yarn build-types` to regenerate both whenever the public API changes, then `yarn test-generated-typescript` to type-check the result.
- The public native API is snapshotted as well: C++ under `scripts/cxx-api` (`yarn cxx-api-build`), and Android in `packages/react-native/ReactAndroid/api/ReactAndroid.api` (`yarn android-api-build`).
- `CHANGELOG.md` is compiled at release time from pull request descriptions.

## Flow types for npm packages

`node_modules` is a `[declarations]` path in `.flowconfig`: Flow reads a package's own Flow types when it ships them (`metro` does), and otherwise the import is untyped, which `@flow strict` and `strict-local` files reject with `untyped-import`. A package used from Flow source for the first time needs a libdef in `flow-typed/npm/`, which overrides anything in `node_modules`:

- Name it `<package>_v<major>.x.x.js` for the major in `package.json`, under `@<scope>/` for a scoped package.
- Copy the shape of a neighbor: the license header, `@flow strict`, and `declare module '<package>' { … }` with `declare module.exports` or `declare export`. Declare only the surface the repo calls, typed as the package documents it, never `any`.
- Check with `yarn flow-check`, and drop the libdef with the last use of the package.

## Contributing guidelines

- Keep each change focused — no unrelated refactors, formatting, or dependency updates.
- When creating a commit, use `git commit -s` to add your own `Signed-off-by` trailer and comply with the Developer Certificate of Origin (DCO).
- Complete the pull request template — the motivation and the user-visible effect, and a [changelog entry](https://reactnative.dev/contributing/changelogs-in-pull-requests) with its category and type tags.
- In the test plan, give the exact commands you ran and their results, plus screenshots or a video for user-interface changes. Say which checks you could not run.

The full process is on [reactnative.dev](https://reactnative.dev/contributing/overview).
