# Host Platform Color Contract

[Home](../../../../../../../__docs__/README.md)

Each platform provides its own `HostPlatformColor.h`, and the shared code in
[`Color.cpp`](../Color.cpp) assumes they all behave the same way.
[`tests/HostPlatformColorContract.h`](../tests/HostPlatformColorContract.h)
spells out that behavior as a check you can run against any host, including one
that lives in another repository. No iOS or Android app is needed.

## Usage

### The contract

These rules apply to colors created from RGBA bytes or from components. Semantic
and dynamic platform colors are out of scope.

| Function                                    | Returns                                               |
| ------------------------------------------- | ----------------------------------------------------- |
| `red/green/blue/alphaFromHostPlatformColor` | Each channel in the range 0 to 255                    |
| `colorComponentsFromHostPlatformColor`      | Each channel in the range 0 to 1                      |
| `hostPlatformColorFromRGBA`                 | A color whose channels read back as the given bytes   |
| `hostPlatformColorFromComponents`           | A color whose channels read back as the nearest bytes |
| `hostPlatformColorIsColorMeaningful`        | `true` if and only if alpha is not 0                  |

`alphaFromColor`, `redFromColor`, `greenFromColor` and `blueFromColor` round the
channel getters to a byte, so a host that returns values in the range 0 to 1
makes them return 0 or 1 for every color.

### Running the check

The check runs with the rest of the ReactCommon C++ tests. They need a C++20
compiler and the Android SDK, which provides CMake. From the repository root:

```sh
yarn install
./gradlew :private:react-native-fantom:testReactCommon
```

To rerun just this check afterwards, use the SDK's `ctest`:

```sh
ctest --test-dir private/react-native-fantom/build/tester/react-common-tests \
  -R HostPlatformColorContractTest --output-on-failure
```

Without the Android SDK, any C++20 compiler and GoogleTest can build the color
tests directly:

```sh
RC=packages/react-native/ReactCommon
G=$RC/react/renderer/graphics
c++ -std=c++20 -I $RC -I $G/platform/cxx -I <googletest>/include \
  $G/Color.cpp $G/ColorComponents.cpp $G/tests/ColorTest.cpp \
  $G/tests/HostPlatformColorContractTest.cpp \
  <googletest>/lib/libgtest.a <googletest>/lib/libgtest_main.a -o color_tests
./color_tests
```

[`HostPlatformColorContractTest.cpp`](../tests/HostPlatformColorContractTest.cpp)
runs the check against three providers. A provider is a struct with a `Color`
type and a set of static functions that the check calls.

- `HostPlatformColorFunctions` wraps the `HostPlatformColor.h` the build
  compiles. It must pass.
- `FloatHostProvider` stores four floats instead of a packed integer. It must
  pass too, which shows the contract does not depend on how a host stores
  colors.
- `FractionChannelHostProvider` is the same host with channel getters that
  return values in the range 0 to 1. The test expects the check to reject it.

### Checking another host

Build the check with your platform's `HostPlatformColor.h` on the include path
and `ColorComponents.cpp` linked, then call it without a provider:

```cpp
#include <gtest/gtest.h>
#include <react/renderer/graphics/tests/HostPlatformColorContract.h>

TEST(MyHostColorTest, meetsContract) {
  EXPECT_EQ(
      facebook::react::test::hostPlatformColorContractViolations(),
      std::vector<std::string>{});
}
```

Each violation names the function, the input and the expected value. To model a
host without building it, write a provider like `FloatHostProvider` and pass it
as the template argument.

### Seeing a failure

To see what a failing host reports, point `floatHostMeetsContract` at the broken
provider:

```diff
   EXPECT_EQ(
-      hostPlatformColorContractViolations<FloatHostProvider>(),
+      hostPlatformColorContractViolations<FractionChannelHostProvider>(),
       std::vector<std::string>{});
```

The test then fails with 27 violations, including:

```text
red(fromRGBA(255, 255, 255, 255)) is 1, expected 255
red(fromRGBA(170, 187, 204, 255)) is 0.666667, expected 170
```

Revert the change before opening a pull request.

### Reporting issues

- If your host fails the check, report it to the repository that maintains that
  host and include the violations.
- If a host in this repository fails, `buildHostMeetsContract` fails on that
  platform's build. Open a bug report here with the violations.
- If you think the contract itself is wrong, open an issue or a pull request
  here that updates the check and names the host that needs the change.

An example report to a host's repository:

> **Description:** `redFromHostPlatformColor` returns a value in the range 0 to
> 1, so `redFromColor(colorFromRGBA(170, 187, 204, 255))` returns 1.
>
> **Expected:** 170.
>
> **Actual:** 1. Every channel reads as 0 or 1, so a color packed from these
> getters is `0x01010101` for opaque white and `0x00000000` for `0x44112233`.
>
> **Steps to reproduce:** Add a test to the host's C++ tests that expects
> `hostPlatformColorContractViolations()` to return no violations. It fails with
> `red(fromRGBA(170, 187, 204, 255)) is 0.666667, expected 170` and 26 more.
> `FractionChannelHostProvider` in React Native's
> `HostPlatformColorContractTest.cpp` models the same behavior.

## Design

The check only calls a host through a provider, so the same code runs against
the host the build compiles and against a model of any other host. It compares
rounded bytes, so hosts that store floats and hosts that store packed integers
both pass. Its inputs never fall halfway between two bytes, so every host rounds
them the same way.

## Related code

- [`ColorComponents.h`](../ColorComponents.h) and the `HostPlatformColor.h` in
  each `platform/` folder, which provide the functions and types the check
  calls.
