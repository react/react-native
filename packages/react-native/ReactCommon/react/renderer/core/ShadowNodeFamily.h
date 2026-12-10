/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <atomic>
#include <memory>
#include <mutex>

#include <react/renderer/core/EventEmitter.h>
#include <react/renderer/core/InstanceHandle.h>
#include <react/renderer/core/ReactPrimitives.h>

namespace facebook::react {

class ComponentDescriptor;
class Props;
class ShadowNode;
class State;

/*
 * This is a collection of fields serving as a specification to create new
 * `ShadowNodeFamily` instances.
 *
 * Do not use this class as a general purpose container to share information
 * about a `ShadowNodeFamily`. Please define specific purpose containers in
 * those cases.
 *
 */
struct ShadowNodeFamilyFragment {
  const Tag tag;
  const SurfaceId surfaceId;
  const std::shared_ptr<const InstanceHandle> instanceHandle;
};

/*
 * Represents all things that shadow nodes from the same family have in common.
 * To be used inside `ShadowNode` class *only*.
 */
class ShadowNodeFamily final : public jsi::NativeState {
 public:
  using Shared = std::shared_ptr<ShadowNodeFamily>;
  using Weak = std::weak_ptr<ShadowNodeFamily>;

  using AncestorList =
      std::vector<std::pair<std::reference_wrapper<const ShadowNode> /* parentNode */, int /* childIndex */>>;

  ShadowNodeFamily(
      const ShadowNodeFamilyFragment &fragment,
      SharedEventEmitter eventEmitter,
      EventDispatcher::Weak eventDispatcher,
      const ComponentDescriptor &componentDescriptor);

  /*
   * Sets the parent.
   * This is not technically thread-safe, but practically it mutates the object
   * only once (and the model enforces that this first call is not concurrent).
   */
  void setParent(const ShadowNodeFamily::Shared &parent);

  /*
   * Returns a handle (or name) associated with the component.
   */
  ComponentHandle getComponentHandle() const;
  ComponentName getComponentName() const;

  /*
   * Returns a concrete `ComponentDescriptor` that manages nodes of this type.
   */
  const ComponentDescriptor &getComponentDescriptor() const;

  /*
   * Returns a list of all ancestors of the node relative to the given ancestor.
   * The list starts from the given ancestor node and ends with the parent node
   * of `this` node. The elements of the list have a reference to some parent
   * node and an index of the child of the parent node.
   * Returns an empty array if there is no ancestor-descendant relationship.
   * Can be called from any thread.
   * The theoretical complexity of the algorithm is `O(ln(n))`. Use it wisely.
   */
  AncestorList getAncestors(const ShadowNode &ancestorShadowNode) const;

  SurfaceId getSurfaceId() const;

  SharedEventEmitter getEventEmitter() const;

  /**
   * @param callback will be executed when this ShadowNodeFamily is destroyed.
   */
  void onFamilyDestroyed(std::function<void(const ShadowNodeFamily &family)> callback);

  /**
   * @param callback will be executed when an unmounted instance of
   * ShadowNodeFamily is destroyed.
   */
  [[deprecated("Use onFamilyDestroyed and check hasBeenMounted() instead")]]
  void onUnmountedFamilyDestroyed(std::function<void(const ShadowNodeFamily &family)> callback);

  /*
   * Sets and gets the most recent state.
   */
  std::shared_ptr<const State> getMostRecentState() const;
  void setMostRecentState(const std::shared_ptr<const State> &state);

  /**
   * Mark this ShadowNodeFamily as part of a committed shadow tree.
   */
  void setMounted();

  /**
   * Whether this ShadowNodeFamily was ever part of a committed shadow tree.
   * Its view may not have been mounted on the platform yet.
   */
  bool hasBeenMounted() const;

  /*
   * Dispatches a state update with given priority.
   */
  void dispatchRawState(StateUpdate &&stateUpdate, EventQueue::UpdateMode updateMode);

  struct NativeProps_DEPRECATED {
    explicit NativeProps_DEPRECATED(folly::dynamic props) : props(std::move(props)) {}

    folly::dynamic props;

    /*
     * The props of a shadow node that already include `props`, so that
     * cloning that node doesn't apply them again.
     */
    std::shared_ptr<const Props> appliedProps = nullptr;
  };

  /**
   * @return tag for the ShadowNodeFamily.
   */
  Tag getTag() const;

  jsi::Value getInstanceHandle(jsi::Runtime &runtime) const;
  InstanceHandle::Shared getInstanceHandle() const;
  void setInstanceHandle(InstanceHandle::Shared &instanceHandle);

  /**
   * Calls the callback set by onFamilyDestroyed.
   */
  ~ShadowNodeFamily();

 private:
  friend ShadowNode;
  friend State;
  friend class UIManager;

  /*
   * Holds the props set with `setNativeProps`, which is backported from the
   * old architecture and will be removed in the future. The first
   * `setNativeProps` call on the family creates the holder, and the holder
   * lives until the family is destroyed: clones use it through a raw pointer,
   * so nothing may free or replace it earlier. `nativeProps` is guarded by
   * `mutex`.
   */
  struct NativePropsHolder {
    std::mutex mutex;
    std::unique_ptr<NativeProps_DEPRECATED> nativeProps;
  };

  NativePropsHolder *getNativePropsHolder() const noexcept;
  NativePropsHolder &getOrCreateNativePropsHolder() const;
  mutable std::atomic<NativePropsHolder *> nativePropsHolder_{nullptr};

  /*
   * Returns the most recent state if the given `state` is obsolete,
   * otherwise returns `nullptr`.
   * To be used by `State` only.
   */
  std::shared_ptr<const State> getMostRecentStateIfObsolete(const State &state) const;

  EventDispatcher::Weak eventDispatcher_;
  std::shared_ptr<const State> mostRecentState_;
  mutable std::mutex mutex_;

  std::function<void(ShadowNodeFamily &family)> onFamilyDestroyedCallback_ = nullptr;

  /*
   * Deprecated.
   */
  const Tag tag_;

  /*
   * Identifier of a running Surface instance.
   */
  const SurfaceId surfaceId_;

  /*
   * Weak reference to the React instance handle
   */
  InstanceHandle::Shared instanceHandle_;

  /*
   * `EventEmitter` associated with all nodes of the family.
   */
  const SharedEventEmitter eventEmitter_;

  /*
   * Reference to a concrete `ComponentDescriptor` that manages nodes of this
   * type.
   */
  const ComponentDescriptor &componentDescriptor_;

  /*
   * ComponentHandle and ComponentName must be stored (cached) inside the object
   * to allow retrieving these values without accessing a `ComponentDescriptor`
   * object (because it can be already deallocated).
   */
  ComponentHandle componentHandle_;
  ComponentName componentName_;

  /*
   * Points to a family of all parent nodes of all nodes of the family.
   */
  ShadowNodeFamily::Weak parent_{};

  /*
   * Represents a case where `parent_` is `nullptr`.
   * For optimization purposes only.
   */
  bool hasParent_{false};

  /*
   * Determines if the ShadowNodeFamily was ever part of a committed shadow tree.
   */
  bool hasBeenMounted_{false};
};

} // namespace facebook::react
