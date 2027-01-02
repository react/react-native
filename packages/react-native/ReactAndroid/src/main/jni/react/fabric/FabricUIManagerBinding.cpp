/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "FabricUIManagerBinding.h"
#include "AndroidScrollPreDiff.h"

#include "AndroidAnimationChoreographer.h"
#include "AndroidEventBeat.h"
#include "ComponentFactory.h"
#include "EventBeatManager.h"
#include "FabricMountingManager.h"
#include "FocusOrderingHelper.h"

#include <cxxreact/TraceSection.h>
#include <fbjni/fbjni.h>
#include <glog/logging.h>
#include <jsi/JSIDynamic.h>
#include <jsi/jsi.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/animations/LayoutAnimationDriver.h>
#include <react/renderer/componentregistry/ComponentDescriptorFactory.h>
#include <react/renderer/core/EventBeat.h>
#include <react/renderer/core/EventEmitter.h>
#include <react/renderer/core/conversions.h>
#include <react/renderer/imagemanager/ImageFetcher.h>
#include <react/renderer/scheduler/Scheduler.h>
#include <react/renderer/scheduler/SchedulerDelegate.h>
#include <react/renderer/scheduler/SchedulerToolbox.h>
#include <react/renderer/uimanager/primitives.h>
#include <react/utils/ContextContainer.h>

#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <thread>

namespace facebook::react {

namespace {

constexpr int64_t kAndroidScrollActiveWindowMs = 450;

struct SurfaceScrollSlot {
  std::atomic<SurfaceId> surfaceId{-1};
  std::atomic<int64_t> deadlineMs{0};
};

// Lock-free per-surface active scroll table so concurrent surfaces do not
// trigger background pre-diff on non-scrolling surfaces.
std::array<SurfaceScrollSlot, 8> gAndroidScrollSlots{};
std::atomic<uint32_t> gAndroidScrollSlotCursor{0};

int64_t androidMonotonicNowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

bool isAndroidSurfaceScrollActive(SurfaceId surfaceId) {
  if (surfaceId <= 0) {
    return false;
  }
  const auto now = androidMonotonicNowMs();
  for (const auto& slot : gAndroidScrollSlots) {
    if (slot.surfaceId.load(std::memory_order_relaxed) == surfaceId) {
      const auto deadline = slot.deadlineMs.load(std::memory_order_relaxed);
      if (deadline != 0 && now < deadline) {
        return true;
      }
    }
  }
  return false;
}

class AndroidScrollPreDiffWorker {
 public:
  static AndroidScrollPreDiffWorker& instance() {
    static auto* worker = new AndroidScrollPreDiffWorker();
    return *worker;
  }

  void enqueue(
      std::shared_ptr<const MountingCoordinator> coordinator,
      std::weak_ptr<FabricMountingManager> mountingManager) {
    if (!coordinator) {
      return;
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);
      for (const auto& pending : queue_) {
        if (pending.coordinator.get() == coordinator.get()) {
          return;
        }
      }
      queue_.push_back(
          PreDiffTask{std::move(coordinator), std::move(mountingManager)});
    }
    cv_.notify_one();
  }

 private:
  struct PreDiffTask {
    std::shared_ptr<const MountingCoordinator> coordinator;
    std::weak_ptr<FabricMountingManager> mountingManager;
  };

  AndroidScrollPreDiffWorker() {
    worker_ = std::thread([this]() {
      // Linux/Bionic TASK_COMM_LEN is 16 bytes including NUL (max 15 chars).
      pthread_setname_np(pthread_self(), "rn-pre-diff");
      // Match android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY (-8).
      setpriority(PRIO_PROCESS, 0, -8);
      jni::ThreadScope::WithClassLoader([this]() { run(); });
    });
    worker_.detach();
  }

  void run() {
    for (;;) {
      PreDiffTask task;
      {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this]() { return !queue_.empty(); });
        task = std::move(queue_.front());
        queue_.pop_front();
      }
      if (task.coordinator) {
        auto mm = task.mountingManager.lock();
        if (mm) {
          task.coordinator->precomputeMutations(
              /* enableCancellation = */ true,
              [mm = std::move(mm)](
                  SurfaceId surfaceId,
                  int revisionNumber,
                  const ShadowViewMutation::List& mutations,
                  const std::atomic<bool>* cancelToken) {
                AndroidScrollPreDiffAccess::prepackMountBatch(
                    *mm, surfaceId, revisionNumber, mutations, cancelToken);
              });
        } else {
          task.coordinator->precomputeMutations(
              /* enableCancellation = */ true);
        }
      }
    }
  }

  std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<PreDiffTask> queue_;
  std::thread worker_;
};

void maybeScheduleAndroidPreDiff(
    const std::shared_ptr<const MountingCoordinator>& mountingCoordinator,
    std::weak_ptr<FabricMountingManager> mountingManager) {
  if (!mountingCoordinator ||
      !ReactNativeFeatureFlags::enableFabricScrollPreDiff()) {
    return;
  }
  // On Android/Bionic, `gettid() == getpid()` identifies the main UI thread.
  // `FabricUIManager.onTransactionAvailable` drains UI-thread commits inline,
  // so scheduling a background worker from the UI thread would always lose.
  if (gettid() == getpid()) {
    return;
  }
  if (isAndroidSurfaceScrollActive(mountingCoordinator->getSurfaceId())) {
    mountingCoordinator->noteScrollActivity();
  }
  if (mountingCoordinator->shouldPreDiff(
          MountingCoordinator::PreDiffGate::LayoutDirty) &&
      mountingCoordinator->trySchedulePreDiff()) {
    AndroidScrollPreDiffWorker::instance().enqueue(
        mountingCoordinator, std::move(mountingManager));
  }
}

} // namespace

void noteAndroidSurfaceScrollActivity(SurfaceId surfaceId) {
  if (surfaceId <= 0) {
    return;
  }
  const auto now = androidMonotonicNowMs();
  const auto deadline = now + kAndroidScrollActiveWindowMs;
  for (auto& slot : gAndroidScrollSlots) {
    if (slot.surfaceId.load(std::memory_order_relaxed) == surfaceId) {
      slot.deadlineMs.store(deadline, std::memory_order_relaxed);
      return;
    }
  }
  for (auto& slot : gAndroidScrollSlots) {
    const auto existingId = slot.surfaceId.load(std::memory_order_relaxed);
    const auto existingDeadline =
        slot.deadlineMs.load(std::memory_order_relaxed);
    if (existingId <= 0 || existingDeadline <= now) {
      slot.surfaceId.store(surfaceId, std::memory_order_relaxed);
      slot.deadlineMs.store(deadline, std::memory_order_relaxed);
      return;
    }
  }
  const auto idx =
      gAndroidScrollSlotCursor.fetch_add(1, std::memory_order_relaxed) %
      gAndroidScrollSlots.size();
  gAndroidScrollSlots[idx].surfaceId.store(
      surfaceId, std::memory_order_relaxed);
  gAndroidScrollSlots[idx].deadlineMs.store(
      deadline, std::memory_order_relaxed);
}

void FabricUIManagerBinding::initHybrid(jni::alias_ref<jhybridobject> jobj) {
  setCxxInstance(jobj);
}

// Thread-safe getter
std::shared_ptr<Scheduler> FabricUIManagerBinding::getScheduler() {
  std::shared_lock lock(installMutex_);
  // Need to return a copy of the shared_ptr to make sure this is safe if called
  // concurrently with uninstallFabricUIManager
  return scheduler_;
}

void FabricUIManagerBinding::setPixelDensity(float pointScaleFactor) {
  pointScaleFactor_ = pointScaleFactor;
}

void FabricUIManagerBinding::driveCxxAnimations() {
  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR)
        << "FabricUIManagerBinding::driveCxxAnimations: scheduler disappeared";
    return;
  }
  scheduler->animationTick();
}

void FabricUIManagerBinding::driveAnimationBackend(jlong frameTimeNanos) {
  if (!animationChoreographer_) {
    LOG(ERROR)
        << "FabricUIManagerBinding::driveAnimationBackend: animation choreographer disappeared";
    return;
  }
  auto frameTimeMs = static_cast<double>(frameTimeNanos) / 1000000.0;
  animationChoreographer_->onAnimationFrameIfActive(
      AnimationTimestamp{frameTimeMs});
}

void FabricUIManagerBinding::drainPreallocateViewsQueue() {
  auto mountingManager = getMountingManager("drainPreallocateViewsQueue");
  if (!mountingManager) {
    return;
  }
  mountingManager->drainPreallocateViewsQueue();
}

void FabricUIManagerBinding::reportMount(SurfaceId surfaceId) {
  {
    // This is a fix for `MountingCoordinator::hasPendingTransactions` on
    // Android, which otherwise would report no pending transactions
    // incorrectly. This is due to the push model used on Android and can be
    // removed when we migrate to a pull model.
    std::shared_lock lock(surfaceHandlerRegistryMutex_);
    auto iterator = surfaceHandlerRegistry_.find(surfaceId);
    if (iterator != surfaceHandlerRegistry_.end()) {
      const auto* surfaceHandler =
          std::get_if<SurfaceHandler>(&iterator->second);
      if (surfaceHandler == nullptr) {
        auto javaSurfaceHandler =
            std::get<jni::weak_ref<SurfaceHandlerBinding::jhybridobject>>(
                iterator->second)
                .lockLocal();
        if (javaSurfaceHandler) {
          surfaceHandler = &javaSurfaceHandler->cthis()->getSurfaceHandler();
        }
      }
      if (surfaceHandler != nullptr) {
        auto mountingCoordinator = surfaceHandler->getMountingCoordinator();
        if (mountingCoordinator != nullptr) {
          mountingCoordinator->didPerformAsyncTransactions();
        }
      }
    } else {
      LOG(ERROR) << "FabricUIManagerBinding::reportMount: Surface with id "
                 << surfaceId << " is not found";
    }
  }

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR) << "FabricUIManagerBinding::reportMount: scheduler disappeared";
    return;
  }
  scheduler->reportMount(surfaceId);
}

void FabricUIManagerBinding::pullAndExecuteTransaction(SurfaceId surfaceId) {
  TraceSection section("FabricUIManagerBinding::pullAndExecuteTransaction");

  std::shared_ptr<const MountingCoordinator> mountingCoordinator;
  {
    std::scoped_lock lock(pullableMountingCoordinatorsMutex_);
    auto pullable = pullableMountingCoordinators_.extract(surfaceId);
    if (pullable.empty()) {
      return;
    }
    mountingCoordinator = std::move(pullable.mapped());
  }

  auto mountingManager = getMountingManager("pullAndExecuteTransaction");
  if (!mountingManager) {
    return;
  }

  // The UI thread pulls the transaction itself (it may accumulate several
  // revisions committed since the notification was enqueued, and may be empty
  // if a previous pull already consumed them). willPerformAsynchronously =
  // false: the transaction is applied synchronously right here, so no
  // `didPerformAsyncTransactions` bookkeeping is needed.
  auto mountingTransaction =
      mountingCoordinator->pullTransaction(/* willPerformAsynchronously = */
                                           false);
  if (mountingTransaction.has_value()) {
    mountingManager->executeMount(
        *mountingTransaction, /* synchronous = */ true);
  }
}

#pragma mark - Surface management

// Used by bridgeless
void FabricUIManagerBinding::startSurfaceWithSurfaceHandler(
    jint surfaceId,
    jni::alias_ref<SurfaceHandlerBinding::jhybridobject> surfaceHandlerBinding,
    jboolean isMountable) {
  TraceSection s("FabricUIManagerBinding::startSurfaceWithSurfaceHandler");
  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::startSurfaceWithSurfaceHandler() was called (address: "
        << this << ", surfaceId: " << surfaceId << ").";
  }

  const auto& surfaceHandler =
      surfaceHandlerBinding->cthis()->getSurfaceHandler();
  surfaceHandler.setSurfaceId(surfaceId);
  surfaceHandler.setDisplayMode(
      isMountable != 0 ? DisplayMode::Visible : DisplayMode::Suspended);

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR)
        << "FabricUIManagerBinding::startSurfaceWithSurfaceHandler: scheduler disappeared";
    return;
  }
  scheduler->registerSurface(surfaceHandler);

  auto mountingManager = getMountingManager("startSurfaceWithSurfaceHandler");
  if (mountingManager != nullptr) {
    mountingManager->onSurfaceStart(surfaceId);
  }

  surfaceHandler.start();

  if (ReactNativeFeatureFlags::enableLayoutAnimationsOnAndroid()) {
    surfaceHandler.getMountingCoordinator()->setMountingOverrideDelegate(
        animationDriver_);
  }

  {
    std::unique_lock lock(surfaceHandlerRegistryMutex_);
    surfaceHandlerRegistry_.emplace(
        surfaceId, jni::make_weak(surfaceHandlerBinding));
  }
}

// Used by non-bridgeless+Fabric
void FabricUIManagerBinding::startSurface(
    jint surfaceId,
    jni::alias_ref<jstring> moduleName,
    NativeMap* initialProps) {
  TraceSection s("FabricUIManagerBinding::startSurface");

  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::startSurface() was called (address: "
        << this << ", surfaceId: " << surfaceId << ").";
  }

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR) << "FabricUIManagerBinding::startSurface: scheduler disappeared";
    return;
  }

  SurfaceHandler* surfaceHandler = nullptr;
  {
    std::unique_lock lock(surfaceHandlerRegistryMutex_);
    auto [it, _] = surfaceHandlerRegistry_.try_emplace(
        surfaceId,
        std::in_place_index<0>,
        moduleName->toStdString(),
        surfaceId);
    surfaceHandler = &std::get<SurfaceHandler>(it->second);
  }

  surfaceHandler->setContextContainer(scheduler->getContextContainer());
  if (initialProps != nullptr) {
    surfaceHandler->setProps(initialProps->consume());
  }

  auto layoutContext = LayoutContext{};
  layoutContext.pointScaleFactor = pointScaleFactor_;
  surfaceHandler->constraintLayout({}, layoutContext);

  scheduler->registerSurface(*surfaceHandler);

  auto mountingManager = getMountingManager("startSurface");
  if (mountingManager != nullptr) {
    mountingManager->onSurfaceStart(surfaceId);
  }

  surfaceHandler->start();

  if (ReactNativeFeatureFlags::enableLayoutAnimationsOnAndroid()) {
    surfaceHandler->getMountingCoordinator()->setMountingOverrideDelegate(
        animationDriver_);
  }
}

jint FabricUIManagerBinding::findNextFocusableElement(
    jint parentTag,
    jint focusedTag,
    jint direction) {
  std::shared_ptr<const ShadowNode> nextNode;

  std::optional<FocusDirection> focusDirection =
      FocusOrderingHelper::resolveFocusDirection(direction);

  if (!focusDirection.has_value()) {
    return -1;
  }

  std::shared_ptr<UIManager> uimanager = getScheduler()->getUIManager();

  std::shared_ptr<const ShadowNode> parentShadowNode =
      uimanager->findShadowNodeByTag_DEPRECATED(parentTag);

  if (parentShadowNode == nullptr) {
    return -1;
  }

  std::shared_ptr<const ShadowNode> focusedShadowNode =
      FocusOrderingHelper::findShadowNodeByTagRecursively(
          parentShadowNode, focusedTag);

  if (focusedShadowNode == nullptr) {
    return -1;
  }

  LayoutMetrics childLayoutMetrics = uimanager->getRelativeLayoutMetrics(
      *focusedShadowNode, parentShadowNode.get(), {.includeTransform = true});

  Rect sourceRect = childLayoutMetrics.frame;

  /*
   * Traverse the tree recursively to find the next focusable element in the
   * given direction
   */
  std::optional<Rect> nextRect = std::nullopt;
  FocusOrderingHelper::traverseAndUpdateNextFocusableElement(
      parentShadowNode,
      focusedShadowNode,
      parentShadowNode,
      focusDirection.value(),
      *uimanager,
      sourceRect,
      nextRect,
      nextNode);

  if (nextNode == nullptr) {
    return -1;
  }

  return nextNode->getTag();
}

jintArray FabricUIManagerBinding::getRelativeAncestorList(
    jint rootTag,
    jint childTag) {
  JNIEnv* env = jni::Environment::current();

  std::shared_ptr<UIManager> uimanager = getScheduler()->getUIManager();

  std::shared_ptr<const ShadowNode> childShadowNode =
      uimanager->findShadowNodeByTag_DEPRECATED(childTag);
  std::shared_ptr<const ShadowNode> rootShadowNode =
      uimanager->findShadowNodeByTag_DEPRECATED(rootTag);

  if (childShadowNode == nullptr || rootShadowNode == nullptr) {
    return nullptr;
  }

  ShadowNode::AncestorList ancestorList =
      childShadowNode->getFamily().getAncestors(*rootShadowNode);

  if (ancestorList.empty() || ancestorList.size() < 2) {
    return nullptr;
  }

  // ignore the first ancestor as it is the rootShadowNode itself
  std::vector<int> ancestorTags;
  for (auto it = std::next(ancestorList.begin()); it != ancestorList.end();
       ++it) {
    auto& ancestor = *it;
    ancestorTags.push_back(ancestor.first.get().getTag());
  }

  jintArray result = env->NewIntArray(static_cast<jint>(ancestorTags.size()));

  env->SetIntArrayRegion(
      result, 0, static_cast<jint>(ancestorTags.size()), ancestorTags.data());

  return result;
}

// Used by non-bridgeless+Fabric
void FabricUIManagerBinding::startSurfaceWithConstraints(
    jint surfaceId,
    jni::alias_ref<jstring> moduleName,
    NativeMap* initialProps,
    jfloat minWidth,
    jfloat maxWidth,
    jfloat minHeight,
    jfloat maxHeight,
    jfloat offsetX,
    jfloat offsetY,
    jboolean isRTL,
    jboolean doLeftAndRightSwapInRTL) {
  TraceSection s("FabricUIManagerBinding::startSurfaceWithConstraints");

  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::startSurfaceWithConstraints() was called (address: "
        << this << ", surfaceId: " << surfaceId << ").";
  }

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR)
        << "FabricUIManagerBinding::startSurfaceWithConstraints: scheduler disappeared";
    return;
  }

  auto minimumSize = Size{
      .width = minWidth / pointScaleFactor_,
      .height = minHeight / pointScaleFactor_};
  auto maximumSize = Size{
      .width = maxWidth / pointScaleFactor_,
      .height = maxHeight / pointScaleFactor_};

  LayoutContext context;
  context.viewportOffset =
      Point{.x = offsetX / pointScaleFactor_, .y = offsetY / pointScaleFactor_};
  context.pointScaleFactor = {pointScaleFactor_};
  context.swapLeftAndRightInRTL = doLeftAndRightSwapInRTL != 0;
  LayoutConstraints constraints = {};
  constraints.minimumSize = minimumSize;
  constraints.maximumSize = maximumSize;
  constraints.layoutDirection =
      isRTL != 0 ? LayoutDirection::RightToLeft : LayoutDirection::LeftToRight;

  SurfaceHandler* surfaceHandler = nullptr;
  {
    std::unique_lock lock(surfaceHandlerRegistryMutex_);
    auto [it, _] = surfaceHandlerRegistry_.try_emplace(
        surfaceId,
        std::in_place_index<0>,
        moduleName->toStdString(),
        surfaceId);
    surfaceHandler = &std::get<SurfaceHandler>(it->second);
  }

  surfaceHandler->setContextContainer(scheduler->getContextContainer());
  if (initialProps != nullptr) {
    surfaceHandler->setProps(initialProps->consume());
  }
  surfaceHandler->constraintLayout(constraints, context);

  scheduler->registerSurface(*surfaceHandler);

  auto mountingManager = getMountingManager("startSurfaceWithConstraints");
  if (mountingManager != nullptr) {
    mountingManager->onSurfaceStart(surfaceId);
  }

  surfaceHandler->start();

  if (ReactNativeFeatureFlags::enableLayoutAnimationsOnAndroid()) {
    surfaceHandler->getMountingCoordinator()->setMountingOverrideDelegate(
        animationDriver_);
  }
}

// Used by non-bridgeless+Fabric
void FabricUIManagerBinding::stopSurface(jint surfaceId) {
  TraceSection s("FabricUIManagerBinding::stopSurface");
  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::stopSurface() was called (address: " << this
        << ", surfaceId: " << surfaceId << ").";
  }

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR) << "FabricUIManagerBinding::stopSurface: scheduler disappeared";
    return;
  }

  {
    std::unique_lock lock(surfaceHandlerRegistryMutex_);
    auto iterator = surfaceHandlerRegistry_.find(surfaceId);
    if (iterator == surfaceHandlerRegistry_.end()) {
      LOG(ERROR)
          << "FabricUIManagerBinding::stopSurface: Surface with given id is not found";
      return;
    }

    auto* surfaceHandler = std::get_if<SurfaceHandler>(&iterator->second);
    if (surfaceHandler != nullptr) {
      surfaceHandler->stop();
      scheduler->unregisterSurface(*surfaceHandler);
    } else {
      LOG(ERROR) << "Java-owned SurfaceHandler found in stopSurface";
    }
    surfaceHandlerRegistry_.erase(iterator);
  }

  auto mountingManager = getMountingManager("stopSurface");
  if (!mountingManager) {
    return;
  }
  mountingManager->onSurfaceStop(surfaceId);
}

// Used by bridgeless
void FabricUIManagerBinding::stopSurfaceWithSurfaceHandler(
    jni::alias_ref<SurfaceHandlerBinding::jhybridobject>
        surfaceHandlerBinding) {
  TraceSection s("FabricUIManagerBinding::stopSurfaceWithSurfaceHandler");
  const auto& surfaceHandler =
      surfaceHandlerBinding->cthis()->getSurfaceHandler();
  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::stopSurfaceWithSurfaceHandler() was called (address: "
        << this << ", surfaceId: " << surfaceHandler.getSurfaceId() << ").";
  }

  // This is necessary to make sure we remove the surface handler from the
  // registry before invalidating it. Otherwise, we can access an invalid
  // reference in `reportMount`.
  {
    std::unique_lock lock(surfaceHandlerRegistryMutex_);
    surfaceHandlerRegistry_.erase(surfaceHandler.getSurfaceId());
  }

  surfaceHandler.stop();

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR)
        << "FabricUIManagerBinding::unregisterSurface: scheduler disappeared";
    return;
  }
  scheduler->unregisterSurface(surfaceHandler);

  auto mountingManager = getMountingManager("unregisterSurface");
  if (!mountingManager) {
    return;
  }
  mountingManager->onSurfaceStop(surfaceHandler.getSurfaceId());
}

void FabricUIManagerBinding::setConstraints(
    jint surfaceId,
    jfloat minWidth,
    jfloat maxWidth,
    jfloat minHeight,
    jfloat maxHeight,
    jfloat offsetX,
    jfloat offsetY,
    jboolean isRTL,
    jboolean doLeftAndRightSwapInRTL) {
  TraceSection s("FabricUIManagerBinding::setConstraints");

  auto scheduler = getScheduler();
  if (!scheduler) {
    LOG(ERROR)
        << "FabricUIManagerBinding::setConstraints: scheduler disappeared";
    return;
  }

  auto minimumSize = Size{
      .width = minWidth / pointScaleFactor_,
      .height = minHeight / pointScaleFactor_};
  auto maximumSize = Size{
      .width = maxWidth / pointScaleFactor_,
      .height = maxHeight / pointScaleFactor_};

  LayoutContext context;
  context.viewportOffset =
      Point{.x = offsetX / pointScaleFactor_, .y = offsetY / pointScaleFactor_};
  context.pointScaleFactor = {pointScaleFactor_};
  context.swapLeftAndRightInRTL = doLeftAndRightSwapInRTL != 0;
  LayoutConstraints constraints = {};
  constraints.minimumSize = minimumSize;
  constraints.maximumSize = maximumSize;
  constraints.layoutDirection = (isRTL != 0u) ? LayoutDirection::RightToLeft
                                              : LayoutDirection::LeftToRight;

  {
    std::shared_lock lock(surfaceHandlerRegistryMutex_);
    auto iterator = surfaceHandlerRegistry_.find(surfaceId);
    if (iterator == surfaceHandlerRegistry_.end()) {
      LOG(ERROR)
          << "FabricUIManagerBinding::setConstraints: Surface with given id is not found";
      return;
    }
    auto* surfaceHandler = std::get_if<SurfaceHandler>(&iterator->second);
    if (surfaceHandler != nullptr) {
      surfaceHandler->constraintLayout(constraints, context);
    }
  }
}

#pragma mark - Install/uninstall java binding

void FabricUIManagerBinding::installFabricUIManager(
    jni::alias_ref<JRuntimeExecutor::javaobject> runtimeExecutorHolder,
    jni::alias_ref<JRuntimeScheduler::javaobject> runtimeSchedulerHolder,
    jni::alias_ref<JFabricUIManager::javaobject> javaUIManager,
    EventBeatManager* eventBeatManager,
    ComponentFactory* componentsRegistry) {
  TraceSection s("FabricUIManagerBinding::installFabricUIManager");

  enableFabricLogs_ = ReactNativeFeatureFlags::enableFabricLogs();

  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::installFabricUIManager() was called (address: "
        << this << ").";
  }

  std::unique_lock lock(installMutex_);

  auto globalJavaUiManager = make_global(javaUIManager);
  mountingManager_ =
      std::make_shared<FabricMountingManager>(globalJavaUiManager);

  std::shared_ptr<const ContextContainer> contextContainer =
      std::make_shared<ContextContainer>();

  auto runtimeExecutor = runtimeExecutorHolder->cthis()->get();

  auto runtimeScheduler = runtimeSchedulerHolder->cthis()->get().lock();
  if (runtimeScheduler) {
    runtimeExecutor =
        [runtimeScheduler](
            std::function<void(jsi::Runtime & runtime)>&& callback) {
          runtimeScheduler->scheduleWork(std::move(callback));
        };
    contextContainer->insert(
        RuntimeSchedulerKey, std::weak_ptr<RuntimeScheduler>(runtimeScheduler));
  }

  EventBeat::Factory eventBeatFactory =
      [eventBeatManager, &runtimeScheduler, globalJavaUiManager](
          std::shared_ptr<EventBeat::OwnerBox> ownerBox)
      -> std::unique_ptr<EventBeat> {
    return std::make_unique<AndroidEventBeat>(
        std::move(ownerBox),
        eventBeatManager,
        *runtimeScheduler,
        globalJavaUiManager);
  };

  auto fabricUIManagerOwner =
      std::make_shared<jni::global_ref<jobject>>(globalJavaUiManager);
  // The alias and its owner must stay registered for the container's lifetime.
  contextContainer->insert("FabricUIManagerOwner", fabricUIManagerOwner);
  contextContainer->insert(
      "FabricUIManager", jni::alias_ref<jobject>(*fabricUIManagerOwner));

  animationChoreographer_ = std::make_shared<AndroidAnimationChoreographer>();

  auto toolbox = SchedulerToolbox{};
  toolbox.contextContainer = contextContainer;
  toolbox.componentRegistryFactory = componentsRegistry->buildRegistryFunction;

  // TODO: (T132338609) runtimeExecutor should execute lambdas after
  // main bundle eval, and bindingsInstallExecutor should execute before.
  toolbox.bridgelessBindingsExecutor = std::nullopt;
  toolbox.runtimeExecutor = runtimeExecutor;

  toolbox.eventBeatFactory = eventBeatFactory;

  toolbox.animationChoreographer = animationChoreographer_;

  animationDriver_ = std::make_shared<LayoutAnimationDriver>(
      runtimeExecutor, contextContainer, this);
  scheduler_ =
      std::make_shared<Scheduler>(toolbox, animationDriver_.get(), this);
}

void FabricUIManagerBinding::uninstallFabricUIManager() {
  if (enableFabricLogs_) {
    LOG(WARNING)
        << "FabricUIManagerBinding::uninstallFabricUIManager() was called (address: "
        << this << ").";
  }

  std::unique_lock lock(installMutex_);
  animationDriver_ = nullptr;
  scheduler_ = nullptr;
  animationChoreographer_ = nullptr;
  mountingManager_ = nullptr;
}

std::shared_ptr<FabricMountingManager>
FabricUIManagerBinding::getMountingManager(const char* locationHint) {
  std::shared_lock lock(installMutex_);
  if (!mountingManager_) {
    LOG(ERROR) << "FabricMountingManager::" << locationHint
               << " mounting manager disappeared";
  }
  // Need to return a copy of the shared_ptr to make sure this is safe if called
  // concurrently with uninstallFabricUIManager
  return mountingManager_;
}

void FabricUIManagerBinding::schedulerDidFinishTransaction(
    const std::shared_ptr<const MountingCoordinator>& mountingCoordinator) {
  if (ReactNativeFeatureFlags::enableAccumulatedUpdatesInRawPropsAndroid()) {
    // We don't do anything here. We will pull the transaction in
    // `schedulerShouldRenderTransactions`.
    if (ReactNativeFeatureFlags::enableFabricScrollPreDiff() &&
        ReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid()) {
      maybeScheduleAndroidPreDiff(
          mountingCoordinator,
          getMountingManager("schedulerDidFinishTransaction"));
    }
  } else {
    // We shouldn't be pulling the transaction here (which triggers diffing of
    // the trees to determine the mutations to run on the host platform),
    // but we have to due to current limitations in the Android implementation.
    auto mountingTransaction = mountingCoordinator->pullTransaction(
        /* willPerformAsynchronously = */ true);
    if (!mountingTransaction.has_value()) {
      return;
    }

    std::unique_lock<std::mutex> lock(pendingTransactionsMutex_);
    auto pendingTransaction = std::find_if(
        pendingTransactions_.begin(),
        pendingTransactions_.end(),
        [&](const auto& transaction) {
          return transaction.getSurfaceId() ==
              mountingTransaction->getSurfaceId();
        });

    if (pendingTransaction != pendingTransactions_.end()) {
      pendingTransaction->mergeWith(std::move(*mountingTransaction));
    } else {
      pendingTransactions_.push_back(std::move(*mountingTransaction));
    }
  }
}

void FabricUIManagerBinding::schedulerShouldRenderTransactions(
    const std::shared_ptr<const MountingCoordinator>& mountingCoordinator) {
  auto mountingManager =
      getMountingManager("schedulerShouldRenderTransactions");
  if (!mountingManager) {
    return;
  }

  if (ReactNativeFeatureFlags::enableImagePrefetchingAndroid()) {
    auto weakImageFetcher =
        scheduler_->getContextContainer()->find<std::weak_ptr<ImageFetcher>>(
            ImageFetcherKey);
    auto imageFetcher = weakImageFetcher.has_value()
        ? weakImageFetcher.value().lock()
        : nullptr;
    if (imageFetcher != nullptr) {
      imageFetcher->flushImageRequests();
    }
  }

  if (ReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid()) {
    // Pull model: do NOT pull the transaction or build the batch here (on the
    // commit thread). Just notify Java that a transaction is available; the UI
    // thread calls back into `pullAndExecuteTransaction` at its next mount
    // dispatch.
    auto surfaceId = mountingCoordinator->getSurfaceId();
    {
      std::scoped_lock lock(pullableMountingCoordinatorsMutex_);
      auto& pullable = pullableMountingCoordinators_[surfaceId];
      if (pullable != nullptr && pullable != mountingCoordinator) {
        LOG(WARNING)
            << "FabricUIManagerBinding::schedulerShouldRenderTransactions: "
            << "surface " << surfaceId
            << " was restarted while the previous surface's commit waits to be pulled";
      }
      pullable = mountingCoordinator;
    }
    maybeScheduleAndroidPreDiff(mountingCoordinator, mountingManager);
    mountingManager->onTransactionAvailable(surfaceId);
  } else if (ReactNativeFeatureFlags::
                 enableAccumulatedUpdatesInRawPropsAndroid()) {
    auto mountingTransaction = mountingCoordinator->pullTransaction(
        /* willPerformAsynchronously = */ true);
    if (mountingTransaction.has_value()) {
      auto transaction = std::move(*mountingTransaction);
      mountingManager->executeMount(transaction);
    }
  } else {
    std::vector<MountingTransaction> pendingTransactions;

    {
      // Retain the lock to access the pending transactions but not to execute
      // the mount operations because that method can call into this method
      // again.
      //
      // This can be re-entrant when mounting manager triggers state updates
      // synchronously (this can happen when committing from the UI thread).
      // This is safe because we're already combining all the transactions for
      // the same surface ID in a single transaction in the pending transactions
      // list, so operations won't run out of order.
      std::unique_lock<std::mutex> lock(pendingTransactionsMutex_);
      pendingTransactions_.swap(pendingTransactions);
    }

    for (auto& transaction : pendingTransactions) {
      mountingManager->executeMount(transaction);
    }
  }
}

void FabricUIManagerBinding::schedulerShouldMergeReactRevision(
    SurfaceId surfaceId) {
  if (ReactNativeFeatureFlags::enableFabricCommitBranchingMergeOnMainThread()) {
    auto mountingManager =
        getMountingManager("schedulerShouldMergeReactRevision");
    if (mountingManager) {
      mountingManager->scheduleReactRevisionMerge(surfaceId);
    }
  } else {
    mergeReactRevision(surfaceId);
  }
}

void FabricUIManagerBinding::mergeReactRevision(SurfaceId surfaceId) {
  auto scheduler = getScheduler();
  if (!scheduler) {
    return;
  }

  scheduler->getUIManager()->getShadowTreeRegistry().visit(
      surfaceId,
      [](const ShadowTree& shadowTree) { shadowTree.mergeReactRevision(); });
}

void FabricUIManagerBinding::schedulerDidRequestPreliminaryViewAllocation(
    const ShadowNode& shadowNode) {
  auto mountingManager = getMountingManager("preallocateView");
  if (!mountingManager) {
    return;
  }
  mountingManager->maybePreallocateShadowNode(shadowNode);
  // Only the Views of ShadowNode that were pre-allocated (forms views) need
  // to be destroyed if the ShadowNode is destroyed and no mount created its
  // View.
  if (shadowNode.getTraits().check(ShadowNodeTraits::Trait::FormsView)) {
    shadowNode.getFamilyShared()->onFamilyDestroyed(
        [weakMountingManager =
             std::weak_ptr(mountingManager)](const ShadowNodeFamily& family) {
          if (auto mountingManager = weakMountingManager.lock()) {
            mountingManager->destroyUnmountedShadowNode(family);
          }
        });
  }
}

void FabricUIManagerBinding::schedulerDidDispatchCommand(
    const ShadowView& shadowView,
    const std::string& commandName,
    const folly::dynamic& args) {
  auto mountingManager = getMountingManager("schedulerDidDispatchCommand");
  if (!mountingManager) {
    return;
  }
  mountingManager->dispatchCommand(shadowView, commandName, args);
}

void FabricUIManagerBinding::schedulerDidSendAccessibilityEvent(
    const ShadowView& shadowView,
    const std::string& eventType) {
  auto mountingManager =
      getMountingManager("schedulerDidSendAccessibilityEvent");
  if (!mountingManager) {
    return;
  }
  mountingManager->sendAccessibilityEvent(shadowView, eventType);
}

void FabricUIManagerBinding::schedulerDidSetIsJSResponder(
    const ShadowView& shadowView,
    bool isJSResponder,
    bool blockNativeResponder) {
  auto mountingManager = getMountingManager("schedulerDidSetIsJSResponder");
  if (!mountingManager) {
    return;
  }
  mountingManager->setIsJSResponder(
      shadowView, isJSResponder, blockNativeResponder);
}

void FabricUIManagerBinding::schedulerShouldSynchronouslyUpdateViewOnUIThread(
    Tag tag,
    const folly::dynamic& props) {
  auto mountingManager =
      getMountingManager("schedulerShouldSynchronouslyUpdateViewOnUIThread");
  if (mountingManager) {
    mountingManager->synchronouslyUpdateViewOnUIThread(tag, props);
  }
}

void FabricUIManagerBinding::schedulerShouldSynchronouslyUpdateAnimatedProps(
    const std::unordered_map<Tag, AnimatedProps>& updates) {
  auto mountingManager =
      getMountingManager("schedulerShouldSynchronouslyUpdateAnimatedProps");
  if (mountingManager) {
    mountingManager->synchronouslyUpdateAnimatedProps(updates);
  }
}

void FabricUIManagerBinding::schedulerDidUpdateShadowTree(
    const std::unordered_map<Tag, folly::dynamic>& /*tagToProps*/) {
  // no-op
}

void FabricUIManagerBinding::schedulerDidCaptureViewSnapshot(
    Tag tag,
    SurfaceId surfaceId) {
  if (mountingManager_) {
    mountingManager_->captureViewSnapshot(tag, surfaceId);
  }
}

void FabricUIManagerBinding::schedulerDidSetViewSnapshot(
    Tag sourceTag,
    Tag targetTag,
    SurfaceId surfaceId) {
  if (mountingManager_) {
    mountingManager_->setViewSnapshot(sourceTag, targetTag, surfaceId);
  }
}

void FabricUIManagerBinding::schedulerDidClearPendingSnapshots() {
  if (mountingManager_) {
    mountingManager_->clearPendingSnapshots();
  }
}

void FabricUIManagerBinding::onAnimationStarted() {
  auto mountingManager = getMountingManager("onAnimationStarted");
  if (!mountingManager) {
    return;
  }
  mountingManager->onAnimationStarted();
}

void FabricUIManagerBinding::onAllAnimationsComplete() {
  auto mountingManager = getMountingManager("onAnimationComplete");
  if (!mountingManager) {
    return;
  }
  mountingManager->onAllAnimationsComplete();
}

void FabricUIManagerBinding::registerNatives() {
  registerHybrid({
      makeNativeMethod("initHybrid", FabricUIManagerBinding::initHybrid),
      makeNativeMethod(
          "installFabricUIManager",
          FabricUIManagerBinding::installFabricUIManager),
      makeNativeMethod("startSurface", FabricUIManagerBinding::startSurface),
      makeNativeMethod(
          "startSurfaceWithConstraints",
          FabricUIManagerBinding::startSurfaceWithConstraints),
      makeNativeMethod("stopSurface", FabricUIManagerBinding::stopSurface),
      makeNativeMethod(
          "setConstraints", FabricUIManagerBinding::setConstraints),
      makeNativeMethod(
          "setPixelDensity", FabricUIManagerBinding::setPixelDensity),
      makeNativeMethod(
          "driveCxxAnimations", FabricUIManagerBinding::driveCxxAnimations),
      makeNativeMethod(
          "driveAnimationBackend",
          FabricUIManagerBinding::driveAnimationBackend),
      makeNativeMethod(
          "drainPreallocateViewsQueue",
          FabricUIManagerBinding::drainPreallocateViewsQueue),
      makeNativeMethod("reportMount", FabricUIManagerBinding::reportMount),
      makeNativeMethod(
          "pullAndExecuteTransaction",
          FabricUIManagerBinding::pullAndExecuteTransaction),
      makeNativeMethod(
          "uninstallFabricUIManager",
          FabricUIManagerBinding::uninstallFabricUIManager),
      makeNativeMethod(
          "startSurfaceWithSurfaceHandler",
          FabricUIManagerBinding::startSurfaceWithSurfaceHandler),
      makeNativeMethod(
          "stopSurfaceWithSurfaceHandler",
          FabricUIManagerBinding::stopSurfaceWithSurfaceHandler),
      makeNativeMethod(
          "findNextFocusableElement",
          FabricUIManagerBinding::findNextFocusableElement),
      makeNativeMethod(
          "getRelativeAncestorList",
          FabricUIManagerBinding::getRelativeAncestorList),
      makeNativeMethod(
          "mergeReactRevision", FabricUIManagerBinding::mergeReactRevision),
  });
}

} // namespace facebook::react
