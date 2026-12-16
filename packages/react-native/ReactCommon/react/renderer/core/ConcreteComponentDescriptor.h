/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <memory>
#include <vector>

#include <React/Debug.h>
#include <React/Graphics.h>
#include <react/featureflags/ReactNativePublicFeatureFlags.h>
#include <react/renderer/core/ComponentDescriptor.h>
#include <react/renderer/core/ConditionalProps.h>
#include <react/renderer/core/EventDispatcher.h>
#include <react/renderer/core/Props.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/ShadowNode.h>
#include <react/renderer/core/ShadowNodeFragment.h>
#include <react/renderer/core/State.h>

namespace facebook::react {

/*
 * Default template-based implementation of ComponentDescriptor.
 * Use your `ShadowNode` type as a template argument and override any methods
 * if necessary.
 */
template <typename ShadowNodeT>
class ConcreteComponentDescriptor : public ComponentDescriptor {
  static_assert(std::is_base_of<ShadowNode, ShadowNodeT>::value, "ShadowNodeT must be a descendant of ShadowNode");

  using SharedShadowNodeT = std::shared_ptr<const ShadowNodeT>;

 public:
  using ConcreteShadowNode = ShadowNodeT;
  using ConcreteProps = typename ShadowNodeT::ConcreteProps;
  using SharedConcreteProps = typename ShadowNodeT::SharedConcreteProps;
  using ConcreteEventEmitter = typename ShadowNodeT::ConcreteEventEmitter;
  using SharedConcreteEventEmitter = typename ShadowNodeT::SharedConcreteEventEmitter;
  using ConcreteState = typename ShadowNodeT::ConcreteState;
  using ConcreteStateData = typename ShadowNodeT::ConcreteState::Data;

  explicit ConcreteComponentDescriptor(
      const ComponentDescriptorParameters &parameters,
      RawPropsParser &&rawPropsParser = {})
      : ComponentDescriptor(parameters, std::move(rawPropsParser))
  {
    // The parser's `keys_` / `nameToIndex_` are only consumed by
    // `RawProps::at()`, which is reached exclusively through the classic
    // per-field `convertRawProp` path. When `ConcreteProps` opts into the
    // iterator-setter path and the runtime flag is on, `parse()` is never
    // called, so the O(n²) preparation here is wasted. Skip it.
    if constexpr (HasIteratorSetterCtor<ConcreteProps>) {
      if (!ReactNativeFeatureFlags_DO_NOT_USE::enableCppPropsIteratorSetter()) {
        rawPropsParser_.prepare<ConcreteProps>();
      }
    } else {
      rawPropsParser_.prepare<ConcreteProps>();
    }
  }

  ComponentHandle getComponentHandle() const override
  {
    return ShadowNodeT::Handle();
  }

  ComponentName getComponentName() const override
  {
    return ShadowNodeT::Name();
  }

  ShadowNodeTraits getTraits() const override
  {
    return ShadowNodeT::BaseTraits();
  }

  std::shared_ptr<ShadowNode> createShadowNode(
      const ShadowNodeFragment &fragment,
      const ShadowNodeFamily::Shared &family) const override
  {
    auto shadowNode = std::make_shared<ShadowNodeT>(fragment, family, getTraits());

    adopt(*shadowNode);

    return shadowNode;
  }

  std::shared_ptr<ShadowNode> cloneShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment)
      const override
  {
    auto shadowNode = std::make_shared<ShadowNodeT>(sourceShadowNode, fragment);
    shadowNode->completeClone(sourceShadowNode, fragment);
    sourceShadowNode.transferRuntimeShadowNodeReference(shadowNode, fragment);

    adopt(*shadowNode);
    return shadowNode;
  }

  void appendChild(
      const std::shared_ptr<const ShadowNode> &parentShadowNode,
      const std::shared_ptr<const ShadowNode> &childShadowNode) const override
  {
    auto &concreteParentShadowNode = static_cast<const ShadowNodeT &>(*parentShadowNode);
    const_cast<ShadowNodeT &>(concreteParentShadowNode).appendChild(childShadowNode);
  }

  virtual Props::Shared cloneProps(const PropsParserContext &context, const Props::Shared &props, RawProps rawProps)
      const override
  {
    // Optimization:
    // Quite often nodes are constructed with default/empty props: the base
    // `props` object is `null` (there no base because it's not cloning) and the
    // `rawProps` is empty. In this case, we can return the default props object
    // of a concrete type entirely bypassing parsing.
    if (!props && rawProps.isEmpty()) {
      return ShadowNodeT::defaultSharedProps();
    }

    if constexpr (RawPropsFilterable<ShadowNodeT>) {
      ShadowNodeT::filterRawProps(rawProps);
    }

    // Two construction paths:
    //  - Iterator-setter (only available when `ConcreteProps` satisfies
    //    `HasIteratorSetterCtor` AND the runtime flag is on): copy-construct
    //    from sourceProps, then walk rawProps in-place via `forEachItem` and
    //    route each entry through `setProp`. Skips both
    //    `RawProps::parse(parser)` and the `folly::dynamic` materialization
    //    that the legacy path needed.
    //  - Classic (the fallback for any `ConcreteProps` that doesn't opt in,
    //    and the only path when the flag is off): parse + per-field
    //    `convertRawProp` via the 3-arg ctor.
    constexpr bool kSupportsIteratorSetter = HasIteratorSetterCtor<ConcreteProps>;
    const bool useIteratorSetter =
        kSupportsIteratorSetter && ReactNativeFeatureFlags_DO_NOT_USE::enableCppPropsIteratorSetter();

    std::shared_ptr<ConcreteProps> shadowNodeProps;
    if constexpr (kSupportsIteratorSetter) {
      if (useIteratorSetter) {
        shadowNodeProps = ShadowNodeT::Props(props);
      }
    }
    if (!useIteratorSetter) {
      rawProps.parse(rawPropsParser_);
      shadowNodeProps = ShadowNodeT::Props(context, rawProps, props);
    }

#ifdef RN_SERIALIZABLE_STATE
    bool fallbackToDynamicRawPropsAccumulation = true;
    if (ReactNativeFeatureFlags_DO_NOT_USE::enableExclusivePropsUpdateAndroid() &&
        ReactNativeFeatureFlags_DO_NOT_USE::enableAccumulatedUpdatesInRawPropsAndroid()) {
      // When exclusive props update is enabled, we only apply Props 1.5 processing
      // (raw props merging) when Props 2.0 is not available.
      if (ReactNativeFeatureFlags_DO_NOT_USE::enablePropsUpdateReconciliationAndroid()) {
        // Cast to base Props reference to safely call virtual method
        const auto &baseProps = static_cast<const Props &>(*shadowNodeProps);
        if (strcmp(ShadowNodeT::Name(), baseProps.getDiffPropsImplementationTarget()) == 0) {
          // Props 2.0 supported for this component, Props 1.5 processing can be skipped
          fallbackToDynamicRawPropsAccumulation = false;
        }
      }
    }
    if (fallbackToDynamicRawPropsAccumulation) {
      ShadowNodeT::initializeDynamicProps(shadowNodeProps, rawProps, props);
    }
#endif

    if constexpr (kSupportsIteratorSetter) {
      if (useIteratorSetter) {
        auto setProp = [&](std::string_view name, const RawValue &value) {
          shadowNodeProps->setProp(context, RAW_PROPS_KEY_HASH(name), name.data(), value);
        };

        if (isConditionalStyleValuesEnabled() && context.conditionalValuesRefresh != nullptr) {
          // The payload has only the new values of the conditional props.
          rawProps.forEachItem(setProp);
          attachResolvedConditionalValues(*shadowNodeProps, context.conditionalValuesRefresh);
        } else if (isConditionalStyleValuesEnabled()) {
          ConditionalPropsCollector collector(props.get());
          rawProps.forEachItem([&](std::string_view name, const RawValue &value) {
            if (!collector.visitProp(name, value)) {
              setProp(name, value);
            }
          });
          if (collector.hasChanges()) {
            auto patches = collector.finalize(
                *shadowNodeProps, findMediaFeaturesContainer(contextContainer_.get(), context.contextContainer));
            for (const auto &[propName, rawValue] : patches) {
              setProp(propName, RawValue(rawValue));
            }
#ifdef RN_SERIALIZABLE_STATE
            if (fallbackToDynamicRawPropsAccumulation) {
              applyConditionalPatchesToDynamicProps(shadowNodeProps->rawProps, patches);
            }
#endif
          }
        } else {
          rawProps.forEachItem(setProp);
        }
      }
    }
    return shadowNodeProps;
  };

  virtual State::Shared createInitialState(const Props::Shared &props, const ShadowNodeFamily::Shared &family)
      const override
  {
    if (std::is_same<ConcreteStateData, StateData>::value) {
      // Default case: Returning `null` for nodes that don't use `State`.
      return nullptr;
    }

    return std::make_shared<ConcreteState>(
        std::make_shared<const ConcreteStateData>(ConcreteShadowNode::initialStateData(props, family, *this)), family);
  }

  virtual State::Shared createState(const ShadowNodeFamily &family, const StateData::Shared &data) const override
  {
    if (std::is_same<ConcreteStateData, StateData>::value) {
      // Default case: Returning `null` for nodes that don't use `State`.
      return nullptr;
    }

    react_native_assert(data && "Provided `data` is nullptr.");

    return std::make_shared<const ConcreteState>(
        std::static_pointer_cast<const ConcreteStateData>(data), *family.getMostRecentState());
  }

  ShadowNodeFamily::Shared createFamily(const ShadowNodeFamilyFragment &fragment) const override
  {
    auto eventEmitter = std::make_shared<ConcreteEventEmitter>(
        std::make_shared<EventTarget>(fragment.instanceHandle, fragment.surfaceId), eventDispatcher_);
    auto family = std::make_shared<ShadowNodeFamily>(fragment, eventEmitter, eventDispatcher_, *this);
    eventEmitter->setShadowNodeFamily(family);
    return family;
  }

 protected:
  virtual void adopt(ShadowNode &shadowNode) const override
  {
    // Default implementation does nothing.
    react_native_assert(shadowNode.getComponentHandle() == getComponentHandle());
  }
};

template <typename TManager>
std::shared_ptr<TManager> getManagerByName(std::shared_ptr<const ContextContainer> &contextContainer, const char name[])
{
  if (contextContainer) {
    if (auto manager = contextContainer->find<std::shared_ptr<TManager>>(name); manager.has_value()) {
      return manager.value();
    }
  }
  return std::make_shared<TManager>(contextContainer);
}

} // namespace facebook::react
