# Feature Flags

[🏠 Home](../../../../../../__docs__/README.md)

Feature flags are values that determine the behavior of specific parts of React
Native. This directory contains the configuration for those values, and scripts
to generate files for different languages to access and customize them.

There are 2 types of feature flags:

- Common: can be accessed from any language and they provide consistent values
  everywhere.
- JS-only: they can only be accessed from JavaScript. Native code never reads
  them, but it can provide their values.

Feature flags are defined, read and cleaned up only by the React Native team,
which includes members of the companies in the React Foundation. Apps and
frameworks cannot define their own.

## 🚀 Usage

### Defining feature flags

The source of truth for the definition of the flags is the file
`ReactNativeFeatureFlags.config.js` in this directory.

Example contents:

```javascript
module.exports = {
  common: {
    enableNativeBehavior: {
      description: 'Enable some behavior both in native and in JS.',
      defaultValue: false,
    },
  },
  jsOnly: {
    enableJSBehavior: {
      description: 'Enables some behavior in the JS layer.',
      defaultValue: false,
    },
  },
};
```

**After any change to these definitions**, the code that provides access to them
must be regenerated running this from the `react-native` repository:

```shell
yarn featureflags --update
```

### Accessing feature flags

You can access the common feature flags from anywhere in your application using
the `ReactNativeFeatureFlags` interface (available in C++/Objective-C++,
Kotlin/Java and JavaScript). JS-only feature flags can only be accessed from
JavaScript.

**Accessing feature flags should be considered fast for all use cases**. Feature
flags are cached at every layer, which prevents having to go through JNI when
accessing the values from Kotlin and through JSI when accessing the values from
JavaScript.

#### C++ / Objective-C

```c++
#include <react/featureflags/ReactNativeFeatureFlags.h>

if (ReactNativeFeatureFlags::enableNativeBehavior()) {
  // do something
}
```

#### Kotlin

```kotlin
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags

fun someMethod() {
  if (ReactNativeFeatureFlags.enableNativeBehavior()) {
    // do something
  }
}
```

#### JavaScript

```javascript
import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';

if (ReactNativeFeatureFlags.enableNativeBehavior()) {
  // Native flag
}

if (ReactNativeFeatureFlags.enableJSBehavior()) {
  // JS-only flag
}
```

### Setting feature flag overrides

Feature flags provide the default values defined in the configuration unless
overrides are applied at the application level. Overrides for common feature
flags can only be defined in native. Overrides for JS-only flags can be defined
in JavaScript, or in native through the `jsOnlyFlagOverrides` method of the
provider, which JavaScript reads once. An override defined in JavaScript takes
precedence.

The providers for each release level use that method for the JS-only flags of
their `ossReleaseStage`, so a release level applies to both types of flag.

Overrides must be applied before any of the available feature flags has been
accessed. This prevents having inconsistent behavior during the lifecycle of the
application.

#### C++/Objective-C

```c++
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>

class CustomReactNativeFeatureFlags : public ReactNativeFeatureFlagsDefaults {
 public:
  CustomReactNativeFeatureFlags();

  bool enableNativeBehavior() override {
    return true;
  }
}

ReactNativeFeatureFlags::override(std::make_unique<CustomReactNativeFeatureFlags>());
```

#### Kotlin

```kotlin
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults

fun overrideFeatureFlags() {
  ReactNativeFeatureFlags.override(object : ReactNativeFeatureFlagsDefaults() {
    override fun useMicrotasks(): Boolean = true
  })
}
```

#### JavaScript

```javascript
import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';

ReactNativeFeatureFlags.override({
  enableJSBehavior: () => true,
});
```

#### Framework overrides

A framework is the layer that starts React Native on behalf of an app, such as
Expo. A framework can choose the values of the flags React Native defines, to
run an experiment or prove a feature ahead of the release levels. It cannot
define flags of its own.

The framework owns a single provider, which React Native sets as the flags of
the app. The provider is typed: removing or renaming a flag in React Native
breaks the build of a framework that still overrides it. To keep the values of
the release level the app developer chose, the provider extends the provider for
that level. A value the framework overrides then takes precedence at every
release level.

The same provider sets JS-only flags, through `jsOnlyFlagOverrides`, so a
framework has one place for flags of either type.

These APIs are for frameworks only and are excluded from the public API.

On iOS, pass the provider to `RCTReactNativeFactory`:

```objc
#if __has_include(<React_RCTAppDelegate/RCTReactNativeFactory+Internal.h>)
#import <React_RCTAppDelegate/RCTReactNativeFactory+Internal.h>
#elif __has_include(<React/RCTReactNativeFactory+Internal.h>)
#import <React/RCTReactNativeFactory+Internal.h>
#else
#import <React-RCTAppDelegate/RCTReactNativeFactory+Internal.h>
#endif
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSCanary.h>
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSExperimental.h>
#import <react/featureflags/ReactNativeFeatureFlagsOverridesOSSStable.h>

template <typename ReleaseLevelFeatureFlags>
class FrameworkFeatureFlags : public ReleaseLevelFeatureFlags {
 public:
  bool enableNativeBehavior() override {
    return true;
  }

  ReactNativeFeatureFlagsJsOnlyOverrides jsOnlyFlagOverrides() override {
    auto overrides = ReleaseLevelFeatureFlags::jsOnlyFlagOverrides();
    overrides.enableJSBehavior = true;
    return overrides;
  }
};

static std::unique_ptr<ReactNativeFeatureFlagsProvider> featureFlagsProvider(RCTReleaseLevel releaseLevel) {
  switch (releaseLevel) {
    case Canary:
      return std::make_unique<FrameworkFeatureFlags<ReactNativeFeatureFlagsOverridesOSSCanary>>();
    case Experimental:
      return std::make_unique<FrameworkFeatureFlags<ReactNativeFeatureFlagsOverridesOSSExperimental>>();
    case Stable:
      return std::make_unique<FrameworkFeatureFlags<ReactNativeFeatureFlagsOverridesOSSStable>>();
  }
}

RCTReactNativeFactory *factory =
    [[RCTReactNativeFactory alloc] initWithDelegate:delegate
                               featureFlagsProvider:featureFlagsProvider(releaseLevel)];
```

On Android, set `featureFlagsProviderFactory` before the app loads React Native.
It receives the provider for the release level:

```kotlin
class FrameworkFeatureFlags(
    private val releaseLevelProvider: ReactNativeFeatureFlagsProvider
) : ReactNativeFeatureFlagsProvider by releaseLevelProvider {
  override fun enableNativeBehavior(): Boolean = true

  override fun jsOnlyFlagOverrides(): ReactNativeFeatureFlagsJsOnlyOverrides =
      releaseLevelProvider.jsOnlyFlagOverrides().apply { enableJSBehavior = true }
}

@OptIn(FrameworkAPI::class)
DefaultNewArchitectureEntryPoint.featureFlagsProviderFactory = ::FrameworkFeatureFlags
```

### Reviewing feature flags

You can find the list of feature flags with their configuration in
[`ReactNativeFeatureFlags.config.js`](../../../../scripts/featureflags/ReactNativeFeatureFlags.config.js),
but you can also use the CLI to list them:

```shell
yarn featureflags --print
```

Which would print something like:

```text
┌────────────────────────────────────────────────────────────┬───────────────────────────────────────────────────────────────────────────────────────────────────────────┬─────────┬──────────────┐
│ (index)                                                    │ Description                                                                                               │ Purpose │ Date added   │
├────────────────────────────────────────────────────────────┼───────────────────────────────────────────────────────────────────────────────────────────────────────────┼─────────┼──────────────┤
│ enableFabricLogs                                           │ 'This feature flag enables logs for Fabric.'                                                              │ '🔨'    │ undefined    │
│ jsOnlyTestFlag                                             │ 'JS-only flag for testing. Do NOT modify.'                                                                │ '🔨'    │ undefined    │
│ enableBridgelessArchitecture                               │ 'Feature flag to enable the new bridgeless architecture. Note: Enabling this will force enable the fo...' │ '🚀'    │ undefined    │
│ useTurboModules                                            │ 'When enabled, NativeModules will be executed by using the TurboModule system'                            │ '🚀'    │ undefined    │
│ animatedShouldDebounceQueueFlush                           │ 'Enables an experimental flush-queue debouncing in Animated.js.'                                          │ '🧪'    │ '2024-02-05' │
│ useTurboModuleInterop                                      │ 'In Bridgeless mode, should legacy NativeModules use the TurboModule system?'                             │ '🧪'    │ '2024-07-28' │
└────────────────────────────────────────────────────────────┴───────────────────────────────────────────────────────────────────────────────────────────────────────────┴─────────┴──────────────┘
Summary
┌─────────────────┬────────┐
│ (index)         │ Values │
├─────────────────┼────────┤
│ Total           │ 55     │
│ Common          │ 43     │
│ JS Only         │ 12     │
│ Operational     │ 5      │
│ Release         │ 16     │
│ Experimentation │ 34     │
└─────────────────┴────────┘
```

If you need to consume this as structured data, you can print it as JSON using:

```shell
yarn featureflags --print --json
```

## 📐 Design

The architecture of this feature flags system can be described as follows:

- A shared C++ core, where we provide access to the flags and allow
  customizations.
- A Kotlin/Java interface that allows accessing and customizing the values in
  the C++ core (via JNI).
- A JavaScript interface that allows accessing the common values (via a native
  module) and accessing and customizing the JS-only values.

![Diagram of the architecture of feature flags in React Native](./architecture.excalidraw.svg)

Most of the code for this system is automatically generated from
[`ReactNativeFeatureFlags.config.js`](../../../../scripts/featureflags/ReactNativeFeatureFlags.config.js).
The entrypoint for the codegen can be found
[here](../../../../scripts/featureflags/index.js).

The codegen uses a simple templating system based on JavaScript template strings
to generate the files (see files ending with `-template.js` in the
[`templates`](../../../../scripts/featureflags/templates/) directory),

## 🔗 Relationship with other systems

### Part of this

- [C++ TurboModule](../../../../ReactCommon/react/nativemodule/featureflags/__docs__/README.md)
- [C++ implementation](../../../../ReactCommon/react/featureflags/__docs__/README.md)
- [Android implementation](../../../../ReactAndroid/src/main/java/com/facebook/react/internal/featureflags/__docs__/README.md)
- [Configuration and codegen](../../../../scripts/featureflags/__docs__/README.md)

### Used by this

- The only dependency is the C++ TurboModule infrastructure (including codegen),
  as the JavaScript API uses it to access the feature flag values from native.

### Uses this

This system is used extensively throughout the codebase and it evolves over time
as feature flags are added or cleaned up.
