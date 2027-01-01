# Debugger Build Flags

[🏠 Home](../../../../../__docs__/README.md)

## Flags

| Flag                                    | Compiled in                | Purpose                                                                                                                                                                                 |
| --------------------------------------- | -------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `REACT_NATIVE_DEBUGGER_ENABLED`         | Debug and profiling builds | Enables core React Native DevTools support and instrumentation shared with profiling builds (e.g. CDP performance tracing). Profiling is a release-like flavor used internally at Meta. |
| `REACT_NATIVE_DEBUGGER_ENABLED_DEVONLY` | Debug builds only          | Enables additional features that are development-only and not needed in profiling builds (e.g. React DevTools runtime settings).                                                        |

### Invariant

Any build that defines `REACT_NATIVE_DEBUGGER_ENABLED_DEVONLY` also defines
`REACT_NATIVE_DEBUGGER_ENABLED`, so `_DEVONLY` code can assume both are set.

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
