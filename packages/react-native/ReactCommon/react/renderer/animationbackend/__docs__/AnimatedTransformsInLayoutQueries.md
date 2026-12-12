# Animated Transforms in Layout Queries

[🏠 Home](../../../../../../../__docs__/README.md)

The layout queries of the renderer (`measure`, `measureInWindow`,
`getBoundingClientRect`, `UIManager::getRelativeLayoutMetrics` and
`UIManager::findNodeAtPoint`) read the `transform` of a view from the committed
ShadowTree. The [Animation Backend](./AnimationBackend.md) applies non-layout
props, including `transform`, to the mounted views without a commit. While such
an animation runs, the queries therefore describe a position that is no longer
on the screen. With the `enableAnimatedTransformsInLayoutQueries` feature flag,
the queries use the animated `transform` instead.

## 🚀 Usage

Nothing changes for application code. The layout APIs return the position of the
mounted view while the Animation Backend moves it. This covers `Animated` with
`useNativeDriver` when `useSharedAnimatedBackend` is enabled, and other
animation libraries that push their updates through the Animation Backend. The
visible effect is that `Pressable` and `Touchable*`, which check a press against
the rectangle they `measure()`, keep firing `onPress` on animated views.

Updates that do not go through the Animation Backend are not covered. Examples
are `Animated` without the shared backend, and libraries that call
`synchronouslyUpdateViewOnUIThread` directly.

## 📐 Design

The Animation Backend writes every update to `AnimatedPropsRegistry` before it
applies it to the views. `AnimationBackendCommitHook` reads the registry to
apply the animated props to each React commit. `UIManager` clears the applied
snapshot of the registry after each successful React commit, and the Animation
Backend clears it after the `AnimationEndSync` commit. Both commits have already
written the registry values into the committed tree, and the pending updates are
kept. So for a view that the Animation Backend animates, either the registry or
the committed tree holds the props that the mounted view shows.

`AnimatedPropsRegistry` implements
`LayoutableShadowNode::TransformOverrideProvider`. For a node, it looks up the
pending and the applied snapshot of the node's tag under the registry lock. It
does not merge the pending updates into the applied ones, which is the job of
the commit hook. It then resolves `transform` and `transformOrigin` with the
same precedence as the commit hook: the newest value wins, and a typed value
wins over a raw one. A prop that is not animated comes from the committed props.
The result is resolved against the layout metrics of the node, like
`ConcreteViewShadowNode::getTransform` resolves committed props.

`computeRelativeLayoutMetrics` and `findNodeAtPoint` ask the provider in
`LayoutInspectingPolicy` for the transform of every node they visit, and fall
back to `getTransform()`. So an animated transform composes with the committed
transforms of other nodes, `transformOrigin` and percentages, like committed
props would. `UIManager::getTransformOverrideProvider()` returns the provider of
the Animation Backend. It returns `nullptr` when the flag is off or there is no
Animation Backend.

Only `transform` is used: layout props always go through a commit, and the other
non-layout props do not change geometry or hit-testing.

## 🔗 Relationship with other systems

### Part of

- [Animation Backend](./AnimationBackend.md) (`AnimatedPropsRegistry`).

### Used by this

- `LayoutableShadowNode` (`TransformOverrideProvider`,
  `LayoutInspectingPolicy`), `BaseViewProps::resolveTransform` and the view prop
  conversions, the feature flags system.

### Uses this

- The DOM layout APIs (`react/renderer/dom`, `NativeDOM`, `UIManagerBinding`),
  `UIManager::getRelativeLayoutMetrics` and `UIManager::findNodeAtPoint`.
