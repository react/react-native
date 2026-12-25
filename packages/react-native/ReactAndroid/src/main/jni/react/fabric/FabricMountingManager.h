/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <React/RendererCore.h>
#include <fbjni/fbjni.h>
#include <react/fabric/JFabricUIManager.h>
#include <react/renderer/mounting/ShadowView.h>
#include <react/renderer/mounting/ShadowViewMutation.h>

namespace facebook::react {

struct AnimatedProps;

class MountingTransaction;

class FabricMountingManager final {
 public:
  FabricMountingManager(jni::global_ref<JFabricUIManager::javaobject> &javaUIManager);
  FabricMountingManager(const FabricMountingManager &) = delete;
  ~FabricMountingManager();

  void onSurfaceStart(SurfaceId surfaceId);

  void onSurfaceStop(SurfaceId surfaceId);

  /*
   * Can be called from any thread.
   */
  void maybePreallocateShadowNode(const ShadowNode &shadowNode);

  /*
   * Can be called from any thread.
   */
  void destroyUnmountedShadowNode(const ShadowNodeFamily &family);

  /*
   * Drains preallocatedViewsQueue_: preallocates each queued view on the Java
   * side and registers its tag in allocatedViewRegistry_ so that executeMount
   * skips the redundant Create mount item for this tag. In the pull model, it
   * skips the views whose family was destroyed. Must be called on the UI
   * thread.
   */
  void drainPreallocateViewsQueue();

  /*
   * Returns true if the given tag is registered in allocatedViewRegistry_
   * for the given surface. A registered tag means executeMount will skip
   * the Create mount item (the view was already preallocated).
   */
  bool isViewAllocated(SurfaceId surfaceId, Tag tag);

  /*
   * Converts the transaction's mutations into an IntBufferBatchMountItem and
   * hands it to Java.
   *
   * In the push model (`synchronous` = false), the batch is
   * scheduled onto the UI thread asynchronously.
   *
   * In the pull model (`synchronous` = true) the batch is
   * applied immediately on the calling (UI) thread.
   *
   * The mount items built here reference the ShadowViews in `transaction`'s
   * mutations instead of copying them. The caller must keep `transaction`
   * alive and unmodified until the IntBufferBatchMountItem is created, which
   * today happens before this call returns.
   */
  void executeMount(const MountingTransaction &transaction, bool synchronous = false);

  /*
   * Pull model: notify Java that a transaction is available for `surfaceId` so
   * the UI thread pulls it at its next mount dispatch.
   */
  void onTransactionAvailable(SurfaceId surfaceId);

  void dispatchCommand(const ShadowView &shadowView, const std::string &commandName, const folly::dynamic &args);

  void sendAccessibilityEvent(const ShadowView &shadowView, const std::string &eventType);

  void setIsJSResponder(const ShadowView &shadowView, bool isJSResponder, bool blockNativeResponder);

  void onAnimationStarted();

  void onAllAnimationsComplete();

  void synchronouslyUpdateViewOnUIThread(Tag viewTag, const folly::dynamic &props);

  void synchronouslyUpdateAnimatedProps(const std::unordered_map<Tag, AnimatedProps> &updates);

  void captureViewSnapshot(Tag tag, SurfaceId surfaceId);

  void setViewSnapshot(Tag sourceTag, Tag targetTag, SurfaceId surfaceId);

  void clearPendingSnapshots();

  void scheduleReactRevisionMerge(SurfaceId surfaceId);

 private:
  friend struct AndroidScrollPreDiffAccess;

  void prepackMountBatch(
      SurfaceId surfaceId,
      int revisionNumber,
      const ShadowViewMutation::List &mutations,
      const std::atomic<bool> *cancelToken);

  bool isOnMainThread();

  void preallocateRegisteredView(const ShadowView &shadowView);

  jint getPlatformComponentNameId(const ShadowView &shadowView);

  enum class AllocatedViewState { Preallocated, Mounted };

  struct AllocatedView {
    /*
     * With enablePreallocatedPropsDiffOnInsertAndroid, the props the view was
     * preallocated with, until its first Insert. nullptr otherwise.
     */
    Props::Shared preallocatedProps;
    AllocatedViewState state;
  };

  struct PreparedMountBatch {
    int revisionNumber{0};
    size_t mutationsSize{0};
    const ShadowViewMutation *mutationsData{nullptr};
    uint64_t allocatedViewsVersion{0};
    jni::global_ref<jobject> batch;
    std::unordered_map<Tag, std::optional<AllocatedView>> overlay;
  };

  jni::local_ref<jobject> buildIntBufferBatch(
      SurfaceId surfaceId,
      int revisionNumber,
      const ShadowViewMutation::List &mutations,
      std::unordered_map<Tag, std::optional<AllocatedView>> *speculativeOverlay,
      uint64_t *snapshotVersion,
      const std::atomic<bool> *cancelToken,
      bool &cancelled);

  jni::global_ref<JFabricUIManager::javaobject> javaUIManager_;

  std::vector<std::string> componentNames_{};
  std::mutex componentNamesMutex_;

  std::recursive_mutex commitMutex_;

  /*
   * Protects preallocatedViewsQueue_.
   */
  std::mutex preallocateMutex_;

  struct QueuedView {
    ShadowView shadowView;
    std::weak_ptr<const ShadowNodeFamily> family;
  };

  /*
   * A queue of views to be preallocated on the Java side.
   */
  std::vector<QueuedView> preallocatedViewsQueue_{};

  std::unordered_map<SurfaceId, std::unordered_map<Tag, AllocatedView>> allocatedViewRegistry_{};
  uint64_t allocatedViewsVersion_{0};
  std::unordered_map<SurfaceId, PreparedMountBatch> preparedBatches_{};
  std::recursive_mutex allocatedViewsMutex_;
};

} // namespace facebook::react
