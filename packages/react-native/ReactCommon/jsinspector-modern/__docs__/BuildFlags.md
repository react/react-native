# Debugger Build Flags

[🏠 Home](../../../../../__docs__/README.md)

C++ and Objective-C++ code in React Native uses two compile-time preprocessor
macros to strip debugger-only code from production builds.

## Flags

| Flag                                    | Compiled in                | Purpose                                                                                                                                                                                                |
| --------------------------------------- | -------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `REACT_NATIVE_DEBUGGER_ENABLED`         | Debug and profiling builds | Enables core React Native DevTools support and instrumentation shared with profiling builds (e.g. CDP Network and Performance tracing). Profiling is a release-like flavor used internally at Meta.    |
| `REACT_NATIVE_DEBUGGER_ENABLED_DEVONLY` | Debug builds only          | Strict subset of `REACT_NATIVE_DEBUGGER_ENABLED` for features that are strictly development-only and never needed in profiling builds (e.g. DevTools runtime settings, WebSocket CDP event reporting). |

### Invariant

`REACT_NATIVE_DEBUGGER_ENABLED_DEVONLY` is always a strict subset of
`REACT_NATIVE_DEBUGGER_ENABLED`. Code gated on
`REACT_NATIVE_DEBUGGER_ENABLED_DEVONLY` can rely on
`REACT_NATIVE_DEBUGGER_ENABLED` being defined as well.

In open-source builds (where there is no separate profiling flavor), Debug
builds define both flags and Release builds define neither.

## Build system registration

Native targets that check either flag must register them across the native build
systems that compile them:

- **CocoaPods:** `set_gcc_preprocessor_definition_for_debugger` in
  `packages/react-native/scripts/cocoapods/utils.rb`
- **SwiftPM:** `defines:` on the corresponding `RNTarget` in
  `packages/react-native/Package.swift`
- **Android / CMake:** `target_compile_options` under
  `if(${CMAKE_BUILD_TYPE} MATCHES Debug OR REACT_NATIVE_DEBUG_OPTIMIZED)` in the
  target's `CMakeLists.txt`
- **Internal (Buck 2):** Meta's internal target definitions (separating Debug vs
  profiling flavors)

For Apple platform DevSupport flags (`RCT_DEV`, `RCT_DEV_MENU`,
`RCT_REMOTE_PROFILE`, `RCT_ENABLE_INSPECTOR`), see
[Build Modes](../../../React/DevSupport/__docs__/BuildModes.md).
