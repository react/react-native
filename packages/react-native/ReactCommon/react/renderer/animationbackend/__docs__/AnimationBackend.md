# Shared Animation Backend

[🏠 Home](../../../../../../../__docs__/README.md)

Shared Animation Backend is a part of the React Native renderer that enables
animation frameworks to update props of React components without going through
React's JavaScript rendering pipeline.

Animation Backend allows for updates of both layout and non-layout props. The
decision is made per view: views whose updates include layout props go through a
Fabric commit, and the remaining views go through the `synchronouslyUpdateProps`
path. To synchronize the changes with React, we use the
`AnimationBackendCommitHook`.

## 🚀 Usage

The backend is not meant to be used directly. Its main purpose is to serve as a
layer over the Fabric renderer that animation frameworks (like Animated or
Reanimated) can use. A framework that wants to make use of the backend has to
register a callback with the `start` method. The callback will be executed on
each animation frame (supported by native mechanisms like
DisplayLink/Choreographer) and should return a list of prop updates that should
be applied for the given timestamp. To stop receiving callbacks the framework
should call `stop` with the appropriate callbackID. For updates that need to be
applied synchronously (e.g. gesture events), one can use the `trigger` method.

## 📐 Design

![Animation Backend](./AnimationBackend.svg)

The main purpose of the Animation Backend is to bring long-term stability to
animation solutions. The New Architecture was designed to maintain React props
in check with the `ShadowTree`. This poses a problem for any scenario when we
want to apply updates to the `ShadowTree` without going through the React
rendering pipeline, which is exactly what animations want to do. Any commit that
happens outside of React on a different thread will be overwritten by following
React updates, as the new `ShadowTree` revision created by React is based on the
revision that is currently held by React. To mitigate that issue, we use the
`AnimationBackendCommitHook` that runs on every React commit and fixes
overridden props. In this section, we give a more detailed description of the
components that make up the Shared Animation Backend.

### AnimationBackend

This is the heart of the backend. This component is responsible for managing
user-provided callbacks, segregating props, and applying them per view: through
a Fabric commit performed on the main thread for views with layout updates, and
through the `synchronouslyUpdateProps` path for the rest. Views with layout
updates also have their non-layout props written synchronously, and their typed
layout props are left to the commit. This component is exposed through
`UIManager` with the `UIManagerAnimationBackend` interface.

### AnimatedProps

This is the structure that should be returned by the callback registered with
the `start` method. It represents updates that are to be applied for a single
component identified by `ShadowNodeFamily` in `AnimationMutation`. You shouldn't
interact with this class directly, it's better to use it through the
`PropsBuilder`. `AnimatedProps` support the `RawProps` format, but they also can
hold a vector of `AnimatedProp` (a new C++ structure) for a select subset of the
usual `ViewProps`. These can be applied to the cloned props in a more efficient
way.

`AnimatedProps` can also hold `text`, which replaces the string of the first
`RawText` child of a `Text` or `Paragraph` node. Text is always applied with a
commit. React replaces a `RawText` whenever the string it renders changes, and
the replacement no longer has the animated text once the registry has been
cleared, so a frontend should keep rendering the same string after the first
render.

### AnimationBackendCommitHook

This component is responsible for keeping animation updates synchronized with
React updates. In Fabric, when React performs a commit, it disregards the
currently mounted revision of the `ShadowTree`. Instead, it bases the new
revision on the `ShadowNodes` it holds. These nodes do not represent any prop
updates that happened when the Animation Backend made a commit on the main
thread (or applied non-layout props through the fast-path). This would create an
issue where a rerender that happens during the animation would display a wrong
state for a split second. To fix this, we also write animation updates to
`AnimatedPropsRegistry`. When React performs a commit, the
`AnimationBackendCommitHook` is able to overwrite any stale props by using the
value from the registry. Since the commit hook runs on React commits, it is safe
for it to use RSNRU to propagate these updates to React. After the commit hook
runs, we clear the registry. If the prop is not explicitly changed by the user
in a render, it will remain unchanged by React on subsequent rerenders.

Layout reads from JS (`measure`, `getBoundingClientRect`, etc.) have the same
issue: they use the revision that React last committed, so they don't see the
props that the backend only applied to views. A `Pressable` that is moved by a
native-driven transform would be measured at its old position and cancel the
press on the first move. With the `enableAnimatedPropsInLayoutReads` feature
flag, the revision that JS reads also gets the values from the registry applied,
in the same way as the commit hook does. These nodes are only used for reading
and are never committed. They are created when JS reads the shadow tree (layout
reads, but also DOM traversal like `parentNode`) rather than when React commits,
so commits that are not followed by a read don't pay for them.

Additionally, in the callback registered in `start`, one can return a list of
surfaces that should perform a commit on the JS thread, to have the RSNRU
propagate the updates to React. This was used by Animated before the backend was
created.

### AnimationChoreographer

This is an abstraction layer that wraps the native frame callback mechanisms. On
iOS, it has a corresponding `RCTDisplayLink`, and on Android, it uses the
`Choreographer`. For any new platform that wants to adopt the Animation Backend,
this is the part that needs to be implemented.
