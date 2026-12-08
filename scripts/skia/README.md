# Skia Fabric surfaces

The default source build uses the platform renderer. To include Skia, run `scripts/skia/bootstrap.sh` from the repository root before configuring CMake or installing pods. It installs the pinned Skia headers and native archives under `packages/react-native/ReactCommon/skia-vendor` after verifying their checksums. On Android, build React Native from source with the Gradle property `reactNativeSkiaEnabled=true`. On iOS, run pod install with `RCT_ENABLE_SKIA=1 RCT_USE_PREBUILT_RNCORE=0`.

For an arm64 Android device, build RNTester from the repository root with the pinned stable Hermes release:

```sh
./gradlew :packages:rn-tester:android:app:assembleRelease \
  -Preact.internal.useHermesStable=true \
  -PreactNativeArchitectures=arm64-v8a \
  -PreactNativeSkiaEnabled=true
```

For the standalone Android regression suite, supply a GoogleTest v1.18.0 source checkout:

```sh
./gradlew ':packages:react-native:ReactAndroid:buildCMakeDebug[arm64-v8a]' \
  -PreactNativeArchitectures=arm64-v8a -PreactNativeSkiaEnabled=true \
  -PreactNativeSkiaTestsEnabled=true -PreactNativeSkiaGoogleTestDir="$GTEST_ROOT"
```

From the build's `obj/arm64-v8a` directory, copy `skia_regression_tests`, `libskia_regression_suite.so`, `libreactnative.so`, `libjsi.so`, `libfbjni.so` and `libc++_shared.so` into a fresh writable directory on the Android device. In that directory run `LD_LIBRARY_PATH=. ./skia_regression_tests "$PWD/report.xml"` to execute the frame, hit-test, paragraph and accessibility suites.

Run `python3 scripts/skia/verify-test-report.py report.xml --platform android` to compare the GoogleTest results with the Android source inventory. Use `--platform ios` for an iOS GoogleTest report. Keep the device and build information alongside the XML.

To run the shared suites and UIKit regressions on iOS, install the opt-in test pods from `packages/rn-tester` and select a simulator or a signed device destination:

```sh
RCT_ENABLE_SKIA=1 RCT_USE_PREBUILT_RNCORE=0 RCT_ENABLE_SKIA_TESTS=1 bundle exec pod install
xcodebuild test -workspace RNTesterPods.xcworkspace -scheme React-SkiaTests-Unit-Regression -configuration Release \
  -destination "$DESTINATION" -parallel-testing-enabled NO -resultBundlePath ../../Test.xcresult
```

CocoaPods generates a separate test host for this scheme. For a physical device, pass `DEVELOPMENT_TEAM="$TEAM_ID"` to xcodebuild. Use a fresh result path and verify its GoogleTest attachment from the repository root.

For an XCTest bundle, run `python3 scripts/skia/verify-xcresult.py Test.xcresult --output-dir attachments` with a new output directory. The command checks the XCTest run status and verifies each exported Skia report against the iOS inventory.

Set the initial surface property `fabricRenderer` to `"skia"` to select the renderer. Omitting the property, or requesting Skia in a native-only build, uses the platform renderer. The selection applies for the lifetime of the surface.

### Drawing a custom Fabric component

A view-like Fabric component can use `skia::CanvasState` as the state data of its `ConcreteViewShadowNode`. Include `react/renderer/components/text/SkiaCanvas.h` from the component implementation. Record drawing commands when the drawing inputs change:

```cpp
return skia::CanvasState::record({96, 20}, [&](skia::Canvas& canvas) {
  canvas.strokePath(path, colorFromRGBA(159, 240, 214, 255), 2);
});
```

The callback runs synchronously during recording. On a Skia surface the component occupies a scene node. The renderer clips the drawing to its content box and maps the recording viewport to that box on each axis. Changes to position or size reuse the recorded commands. A new Fabric state replaces the drawing. Paths accept SVG path data; the recorder also supports filled rectangles, clipping, translation, scaling, and saving and restoring the current transform and clip.

RNTester's counter demonstrates this integration. On a Skia surface, tapping **Press count** changes the path supplied by React. The implementation is in `packages/rn-tester/NativeComponentExample/cpp/CanvasExampleComponentDescriptor.h`. A platform-rendered surface uses the component's registered native view. A build without Skia produces an empty recording.

### Filtered content

On a Skia surface, a `View` can apply a sequence of `dropShadow` and `blur` filters to its rendered subtree. The shadow follows the alpha of the composited text, images and shapes. Filters run in declaration order and clip to the view bounds. Allow enough space inside the view for the offset and blur. RNTester’s **Text layout** heading demonstrates a shadow cast by text inside a transparent parent.

Group filtering currently requires the entire subtree to draw in Skia and the filter list to contain only supported functions. Embedded platform views continue to compose in their native layers.

### Nested scrolling

Within a Skia host, nested scroll views consume each drag along the gesture's dominant axis, starting at the innermost enabled scroll view. When a scroll view reaches its edge, the next scrollable ancestor on that axis receives the remaining distance. A fling follows the same chain and retains its release velocity decay across boundaries.

To try this in RNTester, open **Show native controls**, **Show long paragraph**, then **Nested scroll**. Start a swipe inside the inner list and keep dragging past its last row. A quick swipe also lets the outer list continue moving after release.

### Native components on a Skia surface

Fabric keeps the platform component for component types outside the scene renderer's built-in view, paragraph, image and scroll components. A native leaf such as a text input receives platform focus, IME and native events. The surface handles the paint order and chooses whether the touch belongs to an embedded control or an overlapping virtual node. A custom leaf does not need a renderer-specific component name.

A Fabric component that mounts its children in separate native holders or windows can set `ShadowNodeTraits::Trait::HostsChildrenSeparately` in its shadow node's `BaseTraits()`. A component with a generated shadow node can set the same trait in its registered component descriptor's `getTraits()` override, preserving the base descriptor's other traits. Its mounted children are then available to the native container. On Android, a projected React view group hosts the Skia content in that holder. On iOS, a mounted Fabric view or scroll content view can host its own Skia content inside the native container’s view controller or window. The mounted host provides coordinates for painting, hit testing and accessibility. A native scroll view continues to own its content offset and pan gesture. The content host rasterizes its visible region with a scrolling margin on both CPU and Metal. Components that require a particular wrapper to survive Fabric view flattening should also preserve that wrapper, for example with `collapsable={false}`.

When integrating a native component, exercise the boundary it uses:

| Component | Verify |
| --- | --- |
| Text input | Tap the exposed input, type with the keyboard, then tap an overlapping React button. Check focus and which callback fires. |
| Pager or other native child holder | Change pages, scroll inside a page, then return after the holder recycles. Check the selected page, scroll position and touch target. |
| Web view | Tap and scroll web content, cover part of it with a React control, then dismiss and reopen it. Check both the covered and exposed regions. |

A component that presents another window controls that window’s stacking and input. Test overlays inside the window that owns the content.

On Android, static images stay in the scene when their request headers, cache policy, candidate sources or target size change. Both renderers use the same size-based source selection and Fresco request builder. Fresco loads and decodes the selected resource, and Skia draws the bitmap. A cache-only miss reports an image error. Requests with explicit headers or a custom HTTP method or body use a separate Fresco cache key derived from the URI and request metadata. For account-specific images, include the account credential in the image request headers. Changes made only inside a cookie jar or host network interceptor are invisible to source selection and cache lookup. Updating a request retires its subscription before a late completion can replace the current image.

When Fresco delivers the same Android bitmap to multiple mounted nodes, they share one immutable Skia image. A new bitmap generation gets a fresh pixel copy. The scene releases the shared image when its last node releases it. On the GPU backend this gives Ganesh a stable image identity within its context; texture residency depends on its resource cache. The Perfetto slice `Fabric Skia copy decoded bitmap` counts deliveries that enter the pixel-copy path.

### Rendering backends

On iOS, set the initial property `fabricSkiaBackend` to `"gpu"` on a Skia surface to request Metal. The renderer groups consecutive Skia content between embedded UIKit views and presents those groups in the same Core Animation transaction as the native views. A single Skia layer with stable geometry can present directly from the Metal command buffer when the frame contains no native views. If a frame cannot be presented with Metal, the surface draws it with the CPU backend. The `Present frame` signpost in the `org.reactnative.fabric` subsystem reports the backend used for each frame. In RNTester, pass `-fabricRenderer skia -fabricSkiaBackend gpu` to exercise this path.

On Android 10 and later, the same `fabricSkiaBackend` setting requests OpenGL ES for retained content such as paragraphs. Skia draws each changed tile into a hardware buffer. Android's hardware canvas composites the bitmap alongside native controls. The renderer waits for each new GPU tile to finish before sharing it with Android and reuses it across frames. After a hardware tile leaves the cache or its frame, its allocation stays charged while the renderer can observe an exported buffer handle. Software canvases and buffers whose handles cannot be observed use CPU rasterization. In RNTester, add `--es fabricSkiaBackend gpu` to the Android command below. In a Perfetto trace with app tracing enabled, `Fabric Skia GPU raster pixels` counts generated GPU pixels and `Fabric Skia raster pixels` counts generated CPU pixels.

On Android 15 (API 35) and later, hardware-accelerated surfaces use presentation fences to select the geometry visible when a touch began. If a pending frame could change the target, the host briefly queues the gesture in event order. When an earlier frame owns the touch, the host sends events to the embedded control in that frame's local coordinates. Older Android versions and software rendering use the last drawn geometry. The input queue also falls back to the geometry recorded at touch-down when it reaches its size or time limit.

On iOS, Metal surfaces use drawable presentation times to select geometry at touch-down. A frame containing multiple drawables needs a common presentation time. When timing is unavailable, the scene falls back to recorded geometry. UIKit continues tracking an embedded control across layout updates. On both platforms, touching a recorded target that Fabric has already removed consumes the press, including when a replacement has the same React tag.

The RNTester headings show the requested renderers. Install a Skia-enabled RNTester build to compare both backends on a simulator or a connected Android device:

```sh
xcrun simctl launch --terminate-running-process booted com.meta.RNTester.localDevelopment -fabricRenderer both
adb shell am start -S -n com.facebook.react.uiapp/.RNTesterActivity --es fabricRenderer both
```

For cross-platform comparisons, launch one `skia` surface on each platform with the same RNTester state and backend request. Compare positions and sample pixels in logical units, using each device's display scale. For the counter shadow, sample the center column 2, 4, 8 and 12 logical units below the colored edge, then repeat with the parent clip enabled. For paragraphs, fix the content width, font, font scale and locale before comparing line breaks, baselines and inline attachment bounds. The current builds use platform font managers and different Unicode libraries, which can affect fallback glyphs and wrapping.

Use `skia` or `native` to exercise one surface at a time. Tap **Resize** inside the paragraph twice. The reported line count should change and then return to its original value, with the mixed-script text preserved. Press the counter to check that each surface handles its own touches. Long press either counter to fade the orange strip on its own surface. Long press again to restore it. Tap just outside either horizontal edge of the counter, within its 8-point hit area, and verify that its count increases.

On Android and iOS Skia surfaces, the counter casts a shadow using the same rounded outline, offset, blur and opacity in logical units. For a virtual view with an opaque background, an explicit shadow takes precedence over the Android elevation shadow. Elevation still controls Android stacking order. Tapping the shadow below the button should leave the count unchanged. Pressing the button once clips its shadow at the parent boundary. Pressing it again restores the shadow.

Under **Show native controls**, tap the orange background exposed at the top-left corner of the input. On the Skia surface, **Background presses** should increase and the keyboard should stay closed. Tap the blue overlay on the right side of the input. Its count should increase and the keyboard should stay closed. Tap the uncovered center of the input to type, then toggle the switch to exercise the transformed controls. On Android, drag upward starting on the switch to reveal **End of scroll area**. The drag should scroll the list and preserve the switch value. On iOS, start an upward swipe on the exposed multiline editor. Its internal scrolling is disabled, so the surrounding list should reveal **End of scroll area**. Reopen the demo and tap the same editor to check keyboard focus.

Select **Show scrollable native modal** to open a scroll view in a native modal. **Jump to last row** should reveal row 40. **Return to first row** should restore the initial position. In the iOS view hierarchy, the Skia modal should contain its native scroll and content views with no paragraph UIViews. Its rows and buttons should still appear in the accessibility hierarchy.

Under **Show native controls**, select **Show long paragraph** and **Scroll to 120**. Use **Redraw paragraph** to remount the mixed-script text at the same offset. The visible lines and emoji should stay in place. **Scroll to top** should restore the initial lines. With a screen reader enabled, activate **Focus paragraph** to move accessibility focus to the visible paragraph.
