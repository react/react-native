# JavaScript source layout

Add new JavaScript module files for the `react-native` package under
`src/private`, not under the legacy `Libraries` tree. This applies even if most
of the subsystem still lives in `Libraries`. You can update existing modules in
`Libraries` in place and have them import new modules from `src/private`; there
is no need to move existing files.

## Choosing a directory

Group modules by what they do. Reuse the closest existing directory, or create a
focused directory if none fits. For example:

- [`webapis/`](../webapis/) contains implementations of Web APIs, grouped by API
  or family, such as [`webapis/errors/`](../webapis/errors/) and
  [`webapis/dom/`](../webapis/dom/).
- [`setup/`](../setup/) contains code that installs globals and initializes the
  React Native environment. Keep the implementation in its owning directory.
- [`components/`](../components/) contains React Native components;
  [`devsupport/`](../devsupport/) contains developer tooling.

Colocate new native module and native component specs with their owning
implementation. Do not add specs to
[`specs_DEPRECATED/`](../specs_DEPRECATED/__docs__/README.md).

The implementation of a public API also belongs in `src/private`. Expose the API
explicitly through the package entry point, [`index.js`](../../../index.js), not
through a deep import into `src/private`.

## Where tests belong

Extend an existing test suite when it covers the behavior, even if that suite is
still under `Libraries`. Do not create a second suite in `src/private` just
because a new implementation module lives there. If a suite moves, move its
related tests together rather than splitting them across both trees.
