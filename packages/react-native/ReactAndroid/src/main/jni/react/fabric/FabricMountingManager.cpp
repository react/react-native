/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "FabricMountingManager.h"
#include <folly/ScopeGuard.h>
#include <react/renderer/core/BinaryPropsDebug.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/animationbackend/AnimationFrame.h>
#endif

#include <react/renderer/animationbackend/AnimatedPropsSerializer.h>
#include <react/renderer/animationbackend/BinaryAnimatedProps.h>
#include "AnimatedPropBufferEncoder.h"
#include "EventEmitterWrapper.h"
#include "MountItem.h"
#include "StateWrapperImpl.h"

#include <cxxreact/TraceSection.h>
#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/jni/ReadableNativeArray.h>
#include <react/jni/ReadableNativeMap.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/DynamicPropsUtilities.h>
#include <react/renderer/core/conversions.h>
#include <react/renderer/mounting/MountingTransaction.h>
#include <react/renderer/mounting/ShadowView.h>
#include <react/renderer/mounting/ShadowViewMutation.h>

#include <fbjni/fbjni.h>
#include <glog/logging.h>

#ifdef REACT_NATIVE_DEBUG
#include <folly/json.h>
#endif

#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <deque>
#include <string_view>
#include <vector>

namespace facebook::react {

FabricMountingManager::FabricMountingManager(
    jni::global_ref<JFabricUIManager::javaobject>& javaUIManager)
    : javaUIManager_(javaUIManager) {}

FabricMountingManager::~FabricMountingManager() {
  // Manually reset `javaUIManager_` since FabricMountingManager may be retained
  // from a GC thread (destroyUnmountedShadowNode)
  jni::ThreadScope::WithClassLoader([&]() { javaUIManager_.reset(); });
}

void FabricMountingManager::onSurfaceStart(SurfaceId surfaceId) {
  std::lock_guard lock(allocatedViewsMutex_);
  allocatedViewRegistry_.emplace(
      surfaceId,
      std::unordered_map<Tag, AllocatedView>{
          {surfaceId,
           {.preallocatedProps = nullptr,
            .state = AllocatedViewState::Mounted}}});
}

void FabricMountingManager::onSurfaceStop(SurfaceId surfaceId) {
  std::lock_guard lock(allocatedViewsMutex_);
  allocatedViewRegistry_.erase(surfaceId);
}

void FabricMountingManager::onTransactionAvailable(SurfaceId surfaceId) {
  static auto onTransactionAvailable =
      JFabricUIManager::javaClassStatic()->getMethod<void(jint)>(
          "onTransactionAvailable");
  onTransactionAvailable(javaUIManager_, surfaceId);
}

bool FabricMountingManager::isViewAllocated(SurfaceId surfaceId, Tag tag) {
  std::lock_guard lock(allocatedViewsMutex_);
  auto it = allocatedViewRegistry_.find(surfaceId);
  if (it == allocatedViewRegistry_.end()) {
    return false;
  }
  return it->second.count(tag) > 0;
}

namespace {

#ifdef REACT_NATIVE_DEBUG
// List of layout-only props extracted from ViewProps.kt used to filter out
// component props from Props 1.5 to validate the Props 2.0 output
inline bool isLayoutOnlyProp(const std::string& propName) {
  static constexpr std::array<std::string_view, 46> layoutOnlyProps = {
      // Flexbox Alignment
      "alignItems",
      "alignSelf",
      "alignContent",

      // Flexbox Properties
      "flex",
      "flexBasis",
      "flexDirection",
      "flexGrow",
      "flexShrink",
      "flexWrap",
      "justifyContent",

      // Gaps
      "rowGap",
      "columnGap",
      "gap",

      // Display & Position
      "display",
      "position",

      // Positioning
      "right",
      "top",
      "bottom",
      "left",
      "start",
      "end",

      // Dimensions
      "width",
      "height",
      "minWidth",
      "maxWidth",
      "minHeight",
      "maxHeight",

      // Margins
      "margin",
      "marginVertical",
      "marginHorizontal",
      "marginLeft",
      "marginRight",
      "marginTop",
      "marginBottom",
      "marginStart",
      "marginEnd",

      // Paddings
      "padding",
      "paddingVertical",
      "paddingHorizontal",
      "paddingLeft",
      "paddingRight",
      "paddingTop",
      "paddingBottom",
      "paddingStart",
      "paddingEnd",

      // Other
      "collapsable",
  };
  return std::find(
             layoutOnlyProps.begin(),
             layoutOnlyProps.end(),
             std::string_view{propName}) != layoutOnlyProps.end();
}
#endif

inline int getIntBufferSizeForType(CppMountItem::Type mountItemType) {
  switch (mountItemType) {
    case CppMountItem::Type::Create:
      return 3; // componentNameId, tag, isLayoutable
    case CppMountItem::Type::CreateBinary:
      return 4; // componentNameId, tag, isLayoutable, record count
    case CppMountItem::Type::Insert:
    case CppMountItem::Type::Remove:
      return 3; // tag, parentTag, index
    case CppMountItem::Type::Delete:
    case CppMountItem::Type::UpdateProps:
    case CppMountItem::Type::UpdateState:
    case CppMountItem::Type::UpdateEventEmitter:
      return 1; // tag
    case CppMountItem::Type::UpdatePropsBinary:
      return 2; // tag, number of record ints (then the records)
    case CppMountItem::Type::UpdatePadding:
      return 5; // tag, top, left, bottom, right
    case CppMountItem::Type::UpdateLayout:
      return 8; // tag, parentTag, x, y, w, h, DisplayType, LayoutDirection
    case CppMountItem::Type::UpdateOverflowInset:
      return 5; // tag, left, top, right, bottom
    case CppMountItem::Undefined:
    case CppMountItem::Multiple:
      return -1;
  }
}

inline int getObjectBufferSizeForType(CppMountItem::Type mountItemType) {
  switch (mountItemType) {
    case CppMountItem::Type::Create:
      return 3; // props, state, event emitter
    case CppMountItem::Type::CreateBinary:
      return 2; // state, event emitter
    case CppMountItem::Type::UpdateProps:
      return 1; // props object
    case CppMountItem::Type::UpdateState:
      return 1; // state object
    case CppMountItem::Type::UpdateEventEmitter:
      return 1; // event emitter object
    case CppMountItem::Type::UpdatePropsBinary:
    case CppMountItem::Type::UpdatePadding:
    case CppMountItem::Type::UpdateLayout:
    case CppMountItem::Type::UpdateOverflowInset:
    case CppMountItem::Type::Insert:
    case CppMountItem::Type::Remove:
    case CppMountItem::Type::Delete:
      return 0;
    case CppMountItem::Undefined:
    case CppMountItem::Multiple:
      return -1;
  }
}

inline void updateBufferSizes(
    CppMountItem::Type mountItemType,
    size_t numInstructions,
    int& batchMountItemIntsSize,
    int& batchMountItemObjectsSize) {
  if (numInstructions == 0) {
    return;
  }

  batchMountItemIntsSize +=
      numInstructions == 1 ? 1 : 2; // instructionType[, numInstructions]
  batchMountItemIntsSize +=
      numInstructions * getIntBufferSizeForType(mountItemType);
  batchMountItemObjectsSize +=
      numInstructions * getObjectBufferSizeForType(mountItemType);
}

inline std::pair<int, int> computeBufferSizes(
    std::vector<CppMountItem>& cppCommonMountItems,
    std::vector<CppMountItem>& cppDeleteMountItems,
    std::vector<CppMountItem>& cppUpdatePropsMountItems,
    std::vector<CppMountItem>& cppUpdatePropsBinaryMountItems,
    std::vector<CppMountItem>& cppUpdateStateMountItems,
    std::vector<CppMountItem>& cppUpdatePaddingMountItems,
    std::vector<CppMountItem>& cppUpdateLayoutMountItems,
    std::vector<CppMountItem>& cppUpdateOverflowInsetMountItems,
    std::vector<CppMountItem>& cppUpdateEventEmitterMountItems) {
  int batchMountItemIntsSize = 0;
  int batchMountItemObjectsSize = 0;

  CppMountItem::Type lastType = CppMountItem::Type::Undefined;
  int numSameType = 0;
  for (const auto& mountItem : cppCommonMountItems) {
    const auto& mountItemType = mountItem.type;

    if (lastType == mountItemType) {
      numSameType++;
      if (numSameType == 2) {
        batchMountItemIntsSize += 1; // numInstructions
      }
    } else {
      numSameType = 1;
      lastType = mountItemType;
      batchMountItemIntsSize += 1; // instructionType
    }

    batchMountItemIntsSize += getIntBufferSizeForType(mountItemType);
    batchMountItemObjectsSize += getObjectBufferSizeForType(mountItemType);
  }

  updateBufferSizes(
      CppMountItem::Type::UpdateProps,
      cppUpdatePropsMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdatePropsBinary,
      cppUpdatePropsBinaryMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdateState,
      cppUpdateStateMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdatePadding,
      cppUpdatePaddingMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdateLayout,
      cppUpdateLayoutMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdateOverflowInset,
      cppUpdateOverflowInsetMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::UpdateEventEmitter,
      cppUpdateEventEmitterMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);
  updateBufferSizes(
      CppMountItem::Type::Delete,
      cppDeleteMountItems.size(),
      batchMountItemIntsSize,
      batchMountItemObjectsSize);

  return std::make_pair(batchMountItemIntsSize, batchMountItemObjectsSize);
}

inline float scale(Float value, Float pointScaleFactor) {
  std::feclearexcept(FE_ALL_EXCEPT);
  float result = value * pointScaleFactor;
  if (std::fetestexcept(FE_OVERFLOW) != 0) {
    LOG(ERROR) << "Binding::scale - FE_OVERFLOW - value: " << value
               << " pointScaleFactor: " << pointScaleFactor
               << " result: " << result;
  }
  if (std::fetestexcept(FE_UNDERFLOW) != 0) {
    LOG(ERROR) << "Binding::scale - FE_UNDERFLOW - value: " << value
               << " pointScaleFactor: " << pointScaleFactor
               << " result: " << result;
  }
  return result;
}

bool shouldDiffInsertPropsAgainstPreallocatedProps() {
  return ReactNativeFeatureFlags::enableAccumulatedUpdatesInRawPropsAndroid() &&
      ReactNativeFeatureFlags::enablePreallocatedPropsDiffOnInsertAndroid();
}

jni::local_ref<jobject> getProps(
    const ShadowView& oldShadowView,
    const ShadowView& newShadowView) {
  // We calculate the diffing between the props of the last mounted ShadowTree
  // and the Props of the latest commited ShadowTree). ONLY for <View>
  // components when the "enablePropsUpdateReconciliationAndroid" feature flag
  // is enabled.
  auto* oldProps = oldShadowView.props.get();
  auto* newProps = newShadowView.props.get();
  if ((ReactNativeFeatureFlags::enablePropsUpdateReconciliationAndroid()) &&
      strcmp(
          newShadowView.componentName,
          newProps->getDiffPropsImplementationTarget()) == 0) {
    auto diff = newProps->getDiffProps(oldProps);

#ifdef REACT_NATIVE_DEBUG
    if (oldProps != nullptr) {
      auto controlDiff =
          diffDynamicProps(oldProps->rawProps, newProps->rawProps);

      for (const auto& [prop, value] : controlDiff.items()) {
        if (diff.count(prop) == 0) {
          // Skip layout-only props since they are not included in Props 2.0
          if (!isLayoutOnlyProp(prop.asString())) {
            LOG(ERROR) << "Props diff validation failed: Props 1.5 has prop '"
                       << prop.asString()
                       << "' = " << (value != nullptr ? value : "NULL")
                       << " that Props 2.0 doesn't have for component "
                       << newShadowView.componentName;
          }
        }
      }
    }
#endif

    return ReadableNativeMap::newObjectCxxArgs(std::move(diff));
  }
  if (ReactNativeFeatureFlags::enableAccumulatedUpdatesInRawPropsAndroid()) {
    if (oldProps == nullptr) {
      return ReadableNativeMap::newObjectCxxArgs(newProps->rawProps);
    } else {
      return ReadableNativeMap::newObjectCxxArgs(
          diffDynamicProps(oldProps->rawProps, newProps->rawProps));
    }
  }
  return ReadableNativeMap::newObjectCxxArgs(newProps->rawProps);
}

bool binaryPropsEnabled() {
  return ReactNativeFeatureFlags::enableBinaryPropsAndroid() &&
      ReactNativeFeatureFlags::enablePropsUpdateReconciliationAndroid();
}

// Appends the records of `newShadowView`'s props against `oldProps`, or
// returns false and leaves `ints` as it was when the view's props are sent as
// a map.
bool appendBinaryProps(
    std::vector<jint>& ints,
    const Props* oldProps,
    const ShadowView& newShadowView) {
  const auto& newProps = *newShadowView.props;
  auto start = ints.size();
  BinaryPropsWriter writer{ints};
  if (!newProps.getBinaryDiffProps(writer, oldProps)) {
    ints.resize(start);
    return false;
  }
#ifdef REACT_NATIVE_DEBUG
  auto names = binaryPropNames(newShadowView.componentName);
  if (names == nullptr) {
    names = newProps.getBinaryPropNames();
  }
  if (names == nullptr) {
    // Hand-written Props: the View records are checked, the others left out.
    names = viewPropName;
  }
  auto expected = newProps.getDiffProps(oldProps);
  if (!binaryPropsMatch(
          writer.ints(),
          start,
          ints.size(),
          expected,
          names,
          static_cast<int32_t>(ViewPropId::Transform))) {
    folly::json::serialization_opts opts;
    opts.allow_nan_inf = true;
    LOG(ERROR) << "Binary props of " << newShadowView.componentName << " "
               << folly::json::serialize(
                      decodeBinaryPropsForDebug(
                          writer.ints(),
                          start,
                          ints.size(),
                          names,
                          static_cast<int32_t>(ViewPropId::Transform)),
                      opts)
               << " differ from the Props 2.0 payload "
               << folly::json::serialize(expected, opts);
    react_native_assert(false && "Binary props differ from getDiffProps");
  }
#endif
  return true;
}

struct InstructionBuffer {
  InstructionBuffer(int intsSize, int objectsSize)
      : objects(jni::JArrayClass<jobject>::newArray(objectsSize)) {
    ints.reserve(intsSize);
  }

  std::vector<jint> ints;
  jni::local_ref<jni::JArrayClass<jobject>> objects;

  int objectsPosition = 0;

  // Writes the number of record ints of a binary mount item, then its records.
  inline void writeRecords(
      const std::vector<jint>& records,
      const CppMountItem& mountItem) {
    ints.push_back(static_cast<jint>(mountItem.recordsSize));
    auto start = records.begin() + mountItem.recordsStart;
    ints.insert(ints.end(), start, start + mountItem.recordsSize);
  }

  inline void writeInt(int value) {
    ints.push_back(value);
  }

  template <size_t N>
  inline void writeIntArray(const std::array<int, N>& buffer) {
    ints.insert(ints.end(), buffer.begin(), buffer.end());
  }

  inline void writeObject(jobject obj) {
    objects->setElement(objectsPosition, obj);
    objectsPosition += 1;
  }

  template <size_t N>
  inline void writeObjectsArray(const std::array<jobject, N>& buffer) {
    for (size_t i = 0; i < N; i++) {
      objects->setElement(objectsPosition + i, buffer[i]);
    }
    objectsPosition += N;
  }
};

inline void writeMountItemPreamble(
    InstructionBuffer& buffer,
    int mountItemType,
    size_t numItems) {
  if (numItems == 1) {
    buffer.writeInt(mountItemType);
  } else {
    buffer.writeIntArray(
        std::array<int, 2>{
            mountItemType | CppMountItem::Type::Multiple,
            static_cast<int>(numItems)});
  }
}

inline void writeCreateMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem,
    jint componentNameId) {
  int isLayoutable =
      mountItem.newChildShadowView.layoutMetrics != EmptyLayoutMetrics ? 1 : 0;
  buffer.writeIntArray(
      std::array<int, 3>{
          componentNameId, mountItem.newChildShadowView.tag, isLayoutable});

  jni::local_ref<jobject> props =
      getProps(mountItem.oldChildShadowView, mountItem.newChildShadowView);

  // Do not hold onto Java object from C
  // We DO want to hold onto C object from Java, since we don't know the
  // lifetime of the Java object
  jni::local_ref<StateWrapperImpl::JavaPart> javaStateWrapper = nullptr;
  if (mountItem.newChildShadowView.state != nullptr) {
    javaStateWrapper =
        StateWrapperImpl::newObjectCxxArgs(mountItem.newChildShadowView.state);
  }

  // Do not hold a reference to javaEventEmitter from the C++ side.
  auto javaEventEmitter = EventEmitterWrapper::newObjectCxxArgs(
      mountItem.newChildShadowView.eventEmitter);

  buffer.writeObjectsArray(
      std::array<jobject, 3>{
          props.get(),
          javaStateWrapper != nullptr ? javaStateWrapper.get() : nullptr,
          javaEventEmitter.get()});
}

inline void writeCreateBinaryMountItem(
    InstructionBuffer& buffer,
    const std::vector<jint>& records,
    const CppMountItem& mountItem,
    jint componentNameId) {
  const auto& shadowView = mountItem.newChildShadowView;
  int isLayoutable = shadowView.layoutMetrics != EmptyLayoutMetrics ? 1 : 0;
  buffer.writeIntArray(
      std::array<int, 3>{componentNameId, shadowView.tag, isLayoutable});
  buffer.writeRecords(records, mountItem);

  jni::local_ref<StateWrapperImpl::JavaPart> javaStateWrapper = nullptr;
  if (shadowView.state != nullptr) {
    javaStateWrapper = StateWrapperImpl::newObjectCxxArgs(shadowView.state);
  }

  auto javaEventEmitter =
      EventEmitterWrapper::newObjectCxxArgs(shadowView.eventEmitter);

  buffer.writeObjectsArray(
      std::array<jobject, 2>{
          javaStateWrapper != nullptr ? javaStateWrapper.get() : nullptr,
          javaEventEmitter.get()});
}

inline void writeDeleteMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeInt(mountItem.oldChildShadowView.tag);
}

inline void writeInsertMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeIntArray(
      std::array<int, 3>{
          mountItem.newChildShadowView.tag,
          mountItem.parentTag,
          mountItem.index});
}

inline void writeRemoveMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeIntArray(
      std::array<int, 3>{
          mountItem.oldChildShadowView.tag,
          mountItem.parentTag,
          mountItem.index});
}

inline void writeUpdatePropsMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeInt(mountItem.newChildShadowView.tag);
  buffer.writeObject(
      getProps(mountItem.oldChildShadowView, mountItem.newChildShadowView)
          .get());
}

inline void writeUpdatePropsBinaryMountItem(
    InstructionBuffer& buffer,
    const std::vector<jint>& records,
    const CppMountItem& mountItem) {
  buffer.writeInt(mountItem.newChildShadowView.tag);
  buffer.writeRecords(records, mountItem);
}

inline void writeUpdateStateMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeInt(mountItem.newChildShadowView.tag);

  auto state = mountItem.newChildShadowView.state;
  // Do not hold onto Java object from C
  // We DO want to hold onto C object from Java, since we don't know the
  // lifetime of the Java object
  jni::local_ref<StateWrapperImpl::JavaPart> javaStateWrapper = nullptr;
  if (state != nullptr) {
    javaStateWrapper = StateWrapperImpl::newObjectCxxArgs(state);
  }

  buffer.writeObject(
      javaStateWrapper != nullptr ? javaStateWrapper.get() : nullptr);
}

inline void writeUpdateLayoutMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  const auto& layoutMetrics = mountItem.newChildShadowView.layoutMetrics;
  auto pointScaleFactor = layoutMetrics.pointScaleFactor;
  auto frame = layoutMetrics.frame;

  int x = round(scale(frame.origin.x, pointScaleFactor));
  int y = round(scale(frame.origin.y, pointScaleFactor));
  int w = round(scale(frame.size.width, pointScaleFactor));
  int h = round(scale(frame.size.height, pointScaleFactor));

  buffer.writeIntArray(
      std::array<int, 8>{
          mountItem.newChildShadowView.tag,
          mountItem.parentTag,
          x,
          y,
          w,
          h,
          toInt(layoutMetrics.displayType),
          toInt(layoutMetrics.layoutDirection)});
}

inline void writeUpdateEventEmitterMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  buffer.writeInt(mountItem.newChildShadowView.tag);

  // Do not hold a reference to javaEventEmitter from the C++ side.
  auto javaEventEmitter = EventEmitterWrapper::newObjectCxxArgs(
      mountItem.newChildShadowView.eventEmitter);
  buffer.writeObject(javaEventEmitter.get());
}

inline void writeUpdatePaddingMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  auto layoutMetrics = mountItem.newChildShadowView.layoutMetrics;
  auto pointScaleFactor = layoutMetrics.pointScaleFactor;
  auto contentInsets = layoutMetrics.contentInsets;

  int insetLeft = floor(scale(contentInsets.left, pointScaleFactor));
  int insetTop = floor(scale(contentInsets.top, pointScaleFactor));
  int insetRight = floor(scale(contentInsets.right, pointScaleFactor));
  int insetBottom = floor(scale(contentInsets.bottom, pointScaleFactor));

  buffer.writeIntArray(
      std::array<int, 5>{
          mountItem.newChildShadowView.tag,
          insetLeft,
          insetTop,
          insetRight,
          insetBottom});
}

inline void writeUpdateOverflowInsetMountItem(
    InstructionBuffer& buffer,
    const CppMountItem& mountItem) {
  auto layoutMetrics = mountItem.newChildShadowView.layoutMetrics;
  auto pointScaleFactor = layoutMetrics.pointScaleFactor;
  auto overflowInset = layoutMetrics.overflowInset;

  int overflowInsetLeft = round(scale(overflowInset.left, pointScaleFactor));
  int overflowInsetTop = round(scale(overflowInset.top, pointScaleFactor));
  int overflowInsetRight = round(scale(overflowInset.right, pointScaleFactor));
  int overflowInsetBottom =
      round(scale(overflowInset.bottom, pointScaleFactor));

  buffer.writeIntArray(
      std::array<int, 5>{
          mountItem.newChildShadowView.tag,
          overflowInsetLeft,
          overflowInsetTop,
          overflowInsetRight,
          overflowInsetBottom});
}

// The views one drain preallocates on one surface with binary props, sent to
// Java in one call: per view its tag, isLayoutable, the index of its component
// name in the shared table, the number of record ints and the records.
struct BinaryPreallocations {
  SurfaceId surfaceId{};
  std::vector<jint> ints;
  std::vector<State::Shared> states;
};

// Returns false when the view's props are sent as a map.
bool addBinaryPreallocation(
    BinaryPreallocations& preallocations,
    const ShadowView& shadowView,
    jint componentNameId) {
  auto& ints = preallocations.ints;
  auto start = ints.size();
  ints.insert(
      ints.end(),
      {shadowView.tag,
       shadowView.layoutMetrics != EmptyLayoutMetrics ? 1 : 0,
       0,
       0});
  if (!appendBinaryProps(ints, nullptr, shadowView)) {
    ints.resize(start);
    return false;
  }
  ints[start + 2] = componentNameId;
  ints[start + 3] = static_cast<jint>(ints.size() - start - 4);
  // Paragraph only has a dummy state during view preallocation, see
  // preallocateRegisteredView.
  preallocations.states.push_back(
      strcmp(shadowView.componentName, "Paragraph") == 0 ? nullptr
                                                         : shadowView.state);
  return true;
}

// Java gets one state per view.
void preallocateViewsWithBinaryProps(
    jni::alias_ref<JFabricUIManager::javaobject> javaUIManager,
    BinaryPreallocations& preallocations) {
  if (preallocations.states.empty()) {
    return;
  }
  TraceSection section(
      "FabricMountingManager::preallocateViewsWithBinaryProps");
  const auto& states = preallocations.states;
  auto objects = jni::JArrayClass<jobject>::newArray(states.size());
  for (size_t i = 0; i < states.size(); i++) {
    if (states[i] != nullptr) {
      objects->setElement(
          i, StateWrapperImpl::newObjectCxxArgs(states[i]).get());
    }
  }
  const auto& ints = preallocations.ints;
  auto javaInts = jni::make_int_array(static_cast<jsize>(ints.size()));
  javaInts->setRegion(0, static_cast<jsize>(ints.size()), ints.data());

  static auto preallocate =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jint, jintArray, jni::jtypeArray<jobject>)>(
              "preallocateViewsWithBinaryProps");
  preallocate(
      javaUIManager, preallocations.surfaceId, javaInts.get(), objects.get());

  preallocations.ints.clear();
  preallocations.states.clear();
}

} // namespace

jint FabricMountingManager::getPlatformComponentNameId(
    const ShadowView& shadowView) {
  std::string_view name = shadowView.componentName;
  // TODO: remove this special case when component bindings are generated by
  // codegen
  if (name == "ScrollView") {
    const auto& newViewProps =
        static_cast<const ScrollViewProps&>(*shadowView.props);
    if (newViewProps.getProbablyMoreHorizontalThanVertical_DEPRECATED()) {
      name = "AndroidHorizontalScrollView";
    }
  }

  // Register in Java under the lock that assigns the index so Java receives
  // indices in order and concurrent callers cannot race on the table update or
  // pass an index Java has not stored yet.
  std::lock_guard lock(componentNamesMutex_);
  for (size_t i = 0; i < componentNames_.size(); ++i) {
    if (componentNames_[i] == name) {
      return static_cast<jint>(i);
    }
  }

  static auto registerComponentName =
      JFabricUIManager::javaClassStatic()->getMethod<void(jint, jstring)>(
          "registerComponentName");

  std::string key(name);
  auto id = static_cast<jint>(componentNames_.size());
  auto javaName = jni::make_jstring(key);
  registerComponentName(javaUIManager_, id, javaName.get());
  componentNames_.push_back(std::move(key));
  return id;
}

void FabricMountingManager::executeMount(
    const MountingTransaction& transaction,
    bool synchronous) {
  TraceSection section("FabricMountingManager::executeMount");

  std::scoped_lock lock(commitMutex_);
  auto finishTransactionStartTime = telemetryTimePointNow();

  auto env = jni::Environment::current();

  const auto& telemetry = transaction.getTelemetry();
  auto surfaceId = transaction.getSurfaceId();
  auto& mutations = transaction.getMutations();

  bool maintainMutationOrder =
      ReactNativeFeatureFlags::disableMountItemReorderingAndroid();
  bool updateViewsOnDensityChange =
      ReactNativeFeatureFlags::fixTextLayoutOnPixelDensityChange();

  auto revisionNumber = telemetry.getRevisionNumber();

  std::vector<CppMountItem> cppCommonMountItems;
  std::vector<CppMountItem> cppDeleteMountItems;
  std::vector<CppMountItem> cppUpdatePropsMountItems;
  std::vector<CppMountItem> cppUpdatePropsBinaryMountItems;
  // The records of the binary mount items, written when the items are made.
  std::vector<jint> binaryRecords;
  std::vector<CppMountItem> cppUpdateStateMountItems;
  std::vector<CppMountItem> cppUpdatePaddingMountItems;
  std::vector<CppMountItem> cppUpdateLayoutMountItems;
  std::vector<CppMountItem> cppUpdateOverflowInsetMountItems;
  std::vector<CppMountItem> cppUpdateEventEmitterMountItems;

  // Views created by this transaction, with the state and event emitter their
  // Create item already passes to Java. Their Insert skips its UpdateState and
  // UpdateEventEmitter items when they would carry the same objects. The
  // pointers are compared rather than assumed equal because the mutation list
  // is not always a single diff: schedulerDidFinishTransaction concatenates
  // pending transactions (MountingTransaction::mergeWith), so one tag can
  // appear with more than one revision.
  // TODO: Simplify this to a plain set of tags once transactions are pulled
  // in schedulerShouldRenderTransactions, i.e. when
  // enableAccumulatedUpdatesInRawPropsAndroid is rolled out.
  struct CreatedView {
    const State* state;
    const EventEmitter* eventEmitter;
  };
  std::unordered_map<Tag, CreatedView> createdViews;
  std::deque<ShadowView> preallocatedShadowViews;

  {
    std::lock_guard allocatedViewsLock(allocatedViewsMutex_);

    auto allocatedViewsIterator = allocatedViewRegistry_.find(surfaceId);
    auto defaultAllocatedViews = std::unordered_map<Tag, AllocatedView>{};
    // Do not remove `defaultAllocatedViews` or initialize
    // `std::unordered_map<Tag, AllocatedView>{}` inline in below ternary
    // expression - if falsy operand is a value type, the compiler will decide
    // the expression to be a value type, an unnecessary (sometimes expensive)
    // copy will happen as a result.
    auto& allocatedViewTags =
        allocatedViewsIterator != allocatedViewRegistry_.end()
        ? allocatedViewsIterator->second
        : defaultAllocatedViews;
    if (allocatedViewsIterator == allocatedViewRegistry_.end()) {
      LOG(ERROR) << "Executing commit after surface " << surfaceId
                 << " was stopped!";
    }

    bool useBinaryProps = binaryPropsEnabled();
    // Appends the view's records to binaryRecords and returns where they
    // start, or nullopt when its props are sent as a map.
    auto appendRecords =
        [&](const ShadowView& oldShadowView,
            const ShadowView& newShadowView) -> std::optional<size_t> {
      auto start = binaryRecords.size();
      if (useBinaryProps &&
          appendBinaryProps(
              binaryRecords, oldShadowView.props.get(), newShadowView)) {
        return start;
      }
      return std::nullopt;
    };
    auto pushBinaryUpdatePropsMountItem = [&](const ShadowView& oldShadowView,
                                              const ShadowView& newShadowView) {
      auto start = appendRecords(oldShadowView, newShadowView);
      if (!start) {
        return false;
      }
      (maintainMutationOrder ? cppCommonMountItems
                             : cppUpdatePropsBinaryMountItems)
          .push_back(
              CppMountItem::UpdatePropsBinaryMountItem(
                  oldShadowView,
                  newShadowView,
                  *start,
                  binaryRecords.size() - *start));
      return true;
    };
    auto pushUpdatePropsMountItem = [&](const ShadowView& oldShadowView,
                                        const ShadowView& newShadowView) {
      if (!pushBinaryUpdatePropsMountItem(oldShadowView, newShadowView)) {
        (maintainMutationOrder ? cppCommonMountItems : cppUpdatePropsMountItems)
            .push_back(
                CppMountItem::UpdatePropsMountItem(
                    oldShadowView, newShadowView));
      }
    };

    for (const auto& mutation : mutations) {
      auto parentTag = mutation.parentTag;
      const auto& oldChildShadowView = mutation.oldChildShadowView;
      const auto& newChildShadowView = mutation.newChildShadowView;
      auto& mutationType = mutation.type;
      auto& index = mutation.index;

      bool isVirtual = mutation.mutatedViewIsVirtual();
      switch (mutationType) {
        case ShadowViewMutation::Create: {
          auto [allocatedView, shouldCreateView] =
              allocatedViewTags.try_emplace(
                  newChildShadowView.tag,
                  AllocatedView{
                      .preallocatedProps = nullptr,
                      .state = AllocatedViewState::Mounted});

          if (shouldCreateView) {
            auto start = appendRecords(
                CppMountItem::emptyShadowView(), newChildShadowView);
            cppCommonMountItems.push_back(
                start ? CppMountItem::CreateBinaryMountItem(
                            newChildShadowView,
                            *start,
                            binaryRecords.size() - *start)
                      : CppMountItem::CreateMountItem(newChildShadowView));
            createdViews[newChildShadowView.tag] = CreatedView{
                .state = newChildShadowView.state.get(),
                .eventEmitter = newChildShadowView.eventEmitter.get()};
          } else {
            allocatedView->second.state = AllocatedViewState::Mounted;
          }
          break;
        }
        case ShadowViewMutation::Remove: {
          if (!isVirtual) {
            cppCommonMountItems.push_back(
                CppMountItem::RemoveMountItem(
                    parentTag, oldChildShadowView, index));
          }
          break;
        }
        case ShadowViewMutation::Delete: {
          (maintainMutationOrder ? cppCommonMountItems : cppDeleteMountItems)
              .push_back(CppMountItem::DeleteMountItem(oldChildShadowView));
          if (allocatedViewTags.erase(oldChildShadowView.tag) != 1) {
            LOG(ERROR) << "Emitting delete for unallocated view "
                       << oldChildShadowView.tag;
          }
          break;
        }
        case ShadowViewMutation::Update: {
          if (!isVirtual) {
            if (!allocatedViewTags.contains(newChildShadowView.tag)) {
              LOG(ERROR) << "Emitting update for unallocated view "
                         << newChildShadowView.tag;
            }

            if (oldChildShadowView.props != newChildShadowView.props) {
              pushUpdatePropsMountItem(oldChildShadowView, newChildShadowView);
            }
            if (oldChildShadowView.state != newChildShadowView.state) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdateStateMountItems)
                  .push_back(
                      CppMountItem::UpdateStateMountItem(newChildShadowView));
            }

            bool pointScaleChanged = updateViewsOnDensityChange &&
                oldChildShadowView.layoutMetrics.pointScaleFactor !=
                    newChildShadowView.layoutMetrics.pointScaleFactor;

            // Padding: padding mountItems must be executed before layout props
            // are updated in the view. This is necessary to ensure that events
            // (resulting from layout changes) are dispatched with the correct
            // padding information.
            if (oldChildShadowView.layoutMetrics.contentInsets !=
                    newChildShadowView.layoutMetrics.contentInsets ||
                (pointScaleChanged &&
                 newChildShadowView.layoutMetrics.contentInsets !=
                     EdgeInsets::ZERO)) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdatePaddingMountItems)
                  .push_back(
                      CppMountItem::UpdatePaddingMountItem(newChildShadowView));
            }

            if (oldChildShadowView.layoutMetrics !=
                newChildShadowView.layoutMetrics) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdateLayoutMountItems)
                  .push_back(
                      CppMountItem::UpdateLayoutMountItem(
                          mutation.newChildShadowView, parentTag));
            }

            // OverflowInset: This is the values indicating boundaries including
            // children of the current view. The layout of current view may not
            // change, and we separate this part from layout mount items to not
            // pack too much data there.
            if (oldChildShadowView.layoutMetrics.overflowInset !=
                    newChildShadowView.layoutMetrics.overflowInset ||
                (pointScaleChanged &&
                 newChildShadowView.layoutMetrics.overflowInset !=
                     EdgeInsets::ZERO)) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdateOverflowInsetMountItems)
                  .push_back(
                      CppMountItem::UpdateOverflowInsetMountItem(
                          newChildShadowView));
            }
          }

          if (oldChildShadowView.eventEmitter !=
              newChildShadowView.eventEmitter) {
            // In cppUpdatePropsMountItems it is written as an UpdateProps item
            // with all props.
            if (maintainMutationOrder ||
                !pushBinaryUpdatePropsMountItem(
                    CppMountItem::emptyShadowView(), newChildShadowView)) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdatePropsMountItems)
                  .push_back(
                      CppMountItem::UpdateEventEmitterMountItem(
                          mutation.newChildShadowView));
            }
          }
          break;
        }
        case ShadowViewMutation::Insert: {
          auto createdView = createdViews.find(newChildShadowView.tag);
          bool createdWithSameState = createdView != createdViews.end() &&
              createdView->second.state == newChildShadowView.state.get();
          bool createdWithSameEventEmitter =
              createdView != createdViews.end() &&
              createdView->second.eventEmitter ==
                  newChildShadowView.eventEmitter.get();
          if (!isVirtual) {
            // Insert item
            cppCommonMountItems.push_back(
                CppMountItem::InsertMountItem(
                    parentTag, newChildShadowView, index));

            auto allocatedView = allocatedViewTags.find(newChildShadowView.tag);
            bool shouldCreateView = allocatedView == allocatedViewTags.end();
            if (ReactNativeFeatureFlags::
                    enableAccumulatedUpdatesInRawPropsAndroid()) {
              if (shouldCreateView) {
                LOG(ERROR) << "Emitting insert for unallocated view "
                           << newChildShadowView.tag;
              }
              if (shouldCreateView ||
                  !shouldDiffInsertPropsAgainstPreallocatedProps()) {
                pushUpdatePropsMountItem(
                    CppMountItem::emptyShadowView(), newChildShadowView);
              } else if (auto& preallocatedProps =
                             allocatedView->second.preallocatedProps;
                         preallocatedProps != nullptr) {
                if (preallocatedProps != newChildShadowView.props) {
                  // Mount items hold references, so the copy must outlive
                  // them.
                  auto& preallocatedShadowView =
                      preallocatedShadowViews.emplace_back(newChildShadowView);
                  preallocatedShadowView.props = preallocatedProps;
                  pushUpdatePropsMountItem(
                      preallocatedShadowView, newChildShadowView);
                }
                preallocatedProps = nullptr;
              }
            } else {
              if (shouldCreateView) {
                LOG(ERROR) << "Emitting insert for unallocated view "
                           << newChildShadowView.tag;
                pushUpdatePropsMountItem(
                    CppMountItem::emptyShadowView(), newChildShadowView);
              }
            }

            // State
            if (newChildShadowView.state && !createdWithSameState) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdateStateMountItems)
                  .push_back(
                      CppMountItem::UpdateStateMountItem(newChildShadowView));
            }

            // Padding: padding mountItems must be executed before layout props
            // are updated in the view. This is necessary to ensure that events
            // (resulting from layout changes) are dispatched with the correct
            // padding information.
            if (newChildShadowView.layoutMetrics.contentInsets !=
                EdgeInsets::ZERO) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdatePaddingMountItems)
                  .push_back(
                      CppMountItem::UpdatePaddingMountItem(newChildShadowView));
            }

            // Layout
            (maintainMutationOrder ? cppCommonMountItems
                                   : cppUpdateLayoutMountItems)
                .push_back(
                    CppMountItem::UpdateLayoutMountItem(
                        newChildShadowView, parentTag));

            // OverflowInset: This is the values indicating boundaries including
            // children of the current view. The layout of current view may not
            // change, and we separate this part from layout mount items to not
            // pack too much data there.
            if (newChildShadowView.layoutMetrics.overflowInset !=
                EdgeInsets::ZERO) {
              (maintainMutationOrder ? cppCommonMountItems
                                     : cppUpdateOverflowInsetMountItems)
                  .push_back(
                      CppMountItem::UpdateOverflowInsetMountItem(
                          newChildShadowView));
            }
          }

          // EventEmitter
          // On insert we update the event emitter, as we do not pass it in
          // when preallocating views. A view created by this transaction got
          // it with its Create item, so skip it unless the emitter changed.
          if (!createdWithSameEventEmitter) {
            (maintainMutationOrder ? cppCommonMountItems
                                   : cppUpdateEventEmitterMountItems)
                .push_back(
                    CppMountItem::UpdateEventEmitterMountItem(
                        mutation.newChildShadowView));
          }

          break;
        }
        default: {
          break;
        }
      }
    }
  }

  // We now have all the information we need, including ordering of mount items,
  // to know exactly how much space must be allocated
  auto [batchMountItemIntsSize, batchMountItemObjectsSize] = computeBufferSizes(
      cppCommonMountItems,
      cppDeleteMountItems,
      cppUpdatePropsMountItems,
      cppUpdatePropsBinaryMountItems,
      cppUpdateStateMountItems,
      cppUpdatePaddingMountItems,
      cppUpdateLayoutMountItems,
      cppUpdateOverflowInsetMountItems,
      cppUpdateEventEmitterMountItems);

  static auto scheduleMountItem = JFabricUIManager::javaClassStatic()
                                      ->getMethod<void(
                                          JMountItem::javaobject,
                                          jint,
                                          jlong,
                                          jlong,
                                          jlong,
                                          jlong,
                                          jlong,
                                          jlong,
                                          jlong,
                                          jint,
                                          jboolean)>("scheduleMountItem");

  if (batchMountItemIntsSize == 0) {
    auto finishTransactionEndTime = telemetryTimePointNow();
    scheduleMountItem(
        javaUIManager_,
        nullptr,
        telemetry.getRevisionNumber(),
        telemetryTimePointToMilliseconds(telemetry.getCommitStartTime()),
        telemetryTimePointToMilliseconds(telemetry.getDiffStartTime()),
        telemetryTimePointToMilliseconds(telemetry.getDiffEndTime()),
        telemetryTimePointToMilliseconds(telemetry.getLayoutStartTime()),
        telemetryTimePointToMilliseconds(telemetry.getLayoutEndTime()),
        telemetryTimePointToMilliseconds(finishTransactionStartTime),
        telemetryTimePointToMilliseconds(finishTransactionEndTime),
        telemetry.getAffectedLayoutNodesCount(),
        static_cast<jboolean>(synchronous));
    return;
  }

  // Allocate the intBuffer and object array, now that we know exact sizes
  // necessary
  InstructionBuffer buffer(
      batchMountItemIntsSize + static_cast<int>(binaryRecords.size()),
      batchMountItemObjectsSize);

  // Fill in arrays
  int prevMountItemType = -1;

  // Fill in CREATE instructions.
  for (int i = 0; i < cppCommonMountItems.size(); i++) {
    const auto& mountItem = cppCommonMountItems[i];
    const auto& mountItemType = mountItem.type;

    // Get type here, and count forward how many items of this type are in a
    // row. Write preamble to any common type here.
    if (prevMountItemType != mountItemType) {
      int numSameItemTypes = 1;
      for (int j = i + 1; j < cppCommonMountItems.size() &&
           cppCommonMountItems[j].type == mountItemType;
           j++) {
        numSameItemTypes++;
      }

      writeMountItemPreamble(buffer, mountItemType, numSameItemTypes);
      prevMountItemType = mountItemType;
    }

    switch (mountItemType) {
      case CppMountItem::Type::Create:
        writeCreateMountItem(
            buffer,
            mountItem,
            getPlatformComponentNameId(mountItem.newChildShadowView));
        break;
      case CppMountItem::Type::CreateBinary:
        writeCreateBinaryMountItem(
            buffer,
            binaryRecords,
            mountItem,
            getPlatformComponentNameId(mountItem.newChildShadowView));
        break;
      case CppMountItem::Type::Delete:
        writeDeleteMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::Insert:
        writeInsertMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::Remove:
        writeRemoveMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdateProps:
        writeUpdatePropsMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdatePropsBinary:
        writeUpdatePropsBinaryMountItem(buffer, binaryRecords, mountItem);
        break;
      case CppMountItem::Type::UpdateState:
        writeUpdateStateMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdateLayout:
        writeUpdateLayoutMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdateEventEmitter:
        writeUpdateEventEmitterMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdatePadding:
        writeUpdatePaddingMountItem(buffer, mountItem);
        break;
      case CppMountItem::Type::UpdateOverflowInset:
        writeUpdateOverflowInsetMountItem(buffer, mountItem);
        break;
      default:
        LOG(FATAL) << "Unexpected CppMountItem type: " << mountItemType;
    }
  }

  if (!cppUpdatePropsMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdateProps,
        cppUpdatePropsMountItems.size());
    for (const auto& mountItem : cppUpdatePropsMountItems) {
      writeUpdatePropsMountItem(buffer, mountItem);
    }
  }
  if (!cppUpdatePropsBinaryMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdatePropsBinary,
        cppUpdatePropsBinaryMountItems.size());
    for (const auto& mountItem : cppUpdatePropsBinaryMountItems) {
      writeUpdatePropsBinaryMountItem(buffer, binaryRecords, mountItem);
    }
  }
  if (!cppUpdateStateMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdateState,
        cppUpdateStateMountItems.size());
    for (const auto& mountItem : cppUpdateStateMountItems) {
      writeUpdateStateMountItem(buffer, mountItem);
    }
  }
  if (!cppUpdatePaddingMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdatePadding,
        cppUpdatePaddingMountItems.size());
    for (const auto& mountItem : cppUpdatePaddingMountItems) {
      writeUpdatePaddingMountItem(buffer, mountItem);
    }
  }
  if (!cppUpdateLayoutMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdateLayout,
        cppUpdateLayoutMountItems.size());
    for (const auto& mountItem : cppUpdateLayoutMountItems) {
      writeUpdateLayoutMountItem(buffer, mountItem);
    }
  }
  if (!cppUpdateOverflowInsetMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdateOverflowInset,
        cppUpdateOverflowInsetMountItems.size());
    for (const auto& mountItem : cppUpdateOverflowInsetMountItems) {
      writeUpdateOverflowInsetMountItem(buffer, mountItem);
    }
  }
  if (!cppUpdateEventEmitterMountItems.empty()) {
    writeMountItemPreamble(
        buffer,
        CppMountItem::Type::UpdateEventEmitter,
        cppUpdateEventEmitterMountItems.size());
    for (const auto& mountItem : cppUpdateEventEmitterMountItems) {
      writeUpdateEventEmitterMountItem(buffer, mountItem);
    }
  }

  // Write deletes last - so that all prop updates, etc, for the tag in the same
  // batch don't fail. Without additional machinery, moving deletes here
  // requires that the differ never produces "DELETE...CREATE" in that order for
  // the same tag. It's nice to be able to batch all similar operations together
  // for space efficiency.
  // FIXME: this optimization is incorrect when multiple transactions are
  // merged together
  if (!cppDeleteMountItems.empty()) {
    writeMountItemPreamble(
        buffer, CppMountItem::Type::Delete, cppDeleteMountItems.size());
    for (const auto& mountItem : cppDeleteMountItems) {
      writeDeleteMountItem(buffer, mountItem);
    }
  }

  // Copy the ints to Java in a single JNI call, rather than one per write
  react_native_assert(
      buffer.ints.size() == batchMountItemIntsSize + binaryRecords.size());
  jintArray ints = env->NewIntArray(static_cast<jsize>(buffer.ints.size()));
  env->SetIntArrayRegion(
      ints, 0, static_cast<jsize>(buffer.ints.size()), buffer.ints.data());

  static auto createMountItemsIntBufferBatchContainer =
      JFabricUIManager::javaClassStatic()
          ->getMethod<jni::alias_ref<JMountItem>(
              jint, jintArray, jni::jtypeArray<jobject>, jint)>(
              "createIntBufferBatchMountItem");
  auto batch = createMountItemsIntBufferBatchContainer(
      javaUIManager_,
      surfaceId,
      // If there are no items, we pass a nullptr instead of passing the
      // object through the JNI
      batchMountItemIntsSize > 0 ? ints : nullptr,
      batchMountItemObjectsSize > 0 ? buffer.objects.get() : nullptr,
      revisionNumber);

  auto finishTransactionEndTime = telemetryTimePointNow();

  scheduleMountItem(
      javaUIManager_,
      batch.get(),
      telemetry.getRevisionNumber(),
      telemetryTimePointToMilliseconds(telemetry.getCommitStartTime()),
      telemetryTimePointToMilliseconds(telemetry.getDiffStartTime()),
      telemetryTimePointToMilliseconds(telemetry.getDiffEndTime()),
      telemetryTimePointToMilliseconds(telemetry.getLayoutStartTime()),
      telemetryTimePointToMilliseconds(telemetry.getLayoutEndTime()),
      telemetryTimePointToMilliseconds(finishTransactionStartTime),
      telemetryTimePointToMilliseconds(finishTransactionEndTime),
      telemetry.getAffectedLayoutNodesCount(),
      static_cast<jboolean>(synchronous));

  env->DeleteLocalRef(ints);
}

void FabricMountingManager::drainPreallocateViewsQueue() {
  std::vector<QueuedView> queuedViews;
  std::vector<ShadowView> shadowViews;

  {
    std::lock_guard lock(preallocateMutex_);
    std::swap(queuedViews, preallocatedViewsQueue_);
  }
  if (queuedViews.empty()) {
    return;
  }

  bool pullModel =
      ReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid();
  {
    std::lock_guard allocatedViewsLock(allocatedViewsMutex_);
    for (auto& [shadowView, family] : queuedViews) {
      auto queuedFamily = family.lock();
      if (pullModel && queuedFamily == nullptr) {
        continue;
      }
      // Once a family is part of a committed tree, its view is executeMount's
      // to create. The commit can run before this drain and both create and
      // delete the view, e.g. when it is flattened again by the next commit;
      // registering the tag now would leave it allocated with no view behind
      // it, and its next Create would be skipped. executeMount takes
      // allocatedViewsMutex_ after the commit has marked the family mounted.
      if (queuedFamily != nullptr && queuedFamily->hasBeenMounted()) {
        continue;
      }
      auto allocatedViewsIterator =
          allocatedViewRegistry_.find(shadowView.surfaceId);
      if (allocatedViewsIterator != allocatedViewRegistry_.end() &&
          allocatedViewsIterator->second
              .emplace(
                  shadowView.tag,
                  AllocatedView{
                      .preallocatedProps =
                          shouldDiffInsertPropsAgainstPreallocatedProps()
                          ? shadowView.props
                          : nullptr,
                      .state = AllocatedViewState::Preallocated})
              .second) {
        shadowViews.push_back(std::move(shadowView));
      }
    }
  }

  bool useBinaryProps = binaryPropsEnabled();
  BinaryPreallocations binaryPreallocations;
  for (const auto& shadowView : shadowViews) {
    if (useBinaryProps) {
      if (shadowView.surfaceId != binaryPreallocations.surfaceId) {
        preallocateViewsWithBinaryProps(javaUIManager_, binaryPreallocations);
        binaryPreallocations.surfaceId = shadowView.surfaceId;
      }
      if (addBinaryPreallocation(
              binaryPreallocations,
              shadowView,
              getPlatformComponentNameId(shadowView))) {
        continue;
      }
    }
    preallocateRegisteredView(shadowView);
  }
  preallocateViewsWithBinaryProps(javaUIManager_, binaryPreallocations);
}

void FabricMountingManager::destroyUnmountedShadowNode(
    const ShadowNodeFamily& family) {
  auto tag = family.getTag();
  auto surfaceId = family.getSurfaceId();
  bool pullModel =
      ReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid();

  if (!pullModel && family.hasBeenMounted()) {
    return;
  }

  // Remove from allocatedViewRegistry so that executeMount does not skip
  // the Create mount item for this tag. Without this, if the view was
  // preallocated and then destroyed (e.g. due to a superseded concurrent
  // render), executeMount would skip the Create because allocatedViewTags
  // still contains the tag, but the Java side no longer has the view in
  // tagToViewState (it was deleted by destroyUnmountedView below).
  {
    std::lock_guard allocatedViewsLock(allocatedViewsMutex_);
    auto allocatedViewsIterator = allocatedViewRegistry_.find(surfaceId);
    if (pullModel) {
      if (allocatedViewsIterator == allocatedViewRegistry_.end()) {
        return;
      }
      auto allocatedView = allocatedViewsIterator->second.find(tag);
      // In the pull model, a committed family can have a preallocated view that
      // no mount created (its Create and Delete were never pulled), and a
      // mounted view's family can be destroyed before its Delete is pulled.
      if (allocatedView == allocatedViewsIterator->second.end() ||
          allocatedView->second.state != AllocatedViewState::Preallocated) {
        return;
      }
      allocatedViewsIterator->second.erase(allocatedView);
    } else if (allocatedViewsIterator != allocatedViewRegistry_.end()) {
      allocatedViewsIterator->second.erase(tag);
    }
  }

  // ThreadScope::WithClassLoader is necessary because
  // destroyUnmountedShadowNode is being called from a destructor thread
  jni::ThreadScope::WithClassLoader([&]() {
    static auto destroyUnmountedView =
        JFabricUIManager::javaClassStatic()->getMethod<void(jint, jint)>(
            "destroyUnmountedView");
    destroyUnmountedView(javaUIManager_, surfaceId, tag);
  });
}

void FabricMountingManager::maybePreallocateShadowNode(
    const ShadowNode& shadowNode) {
  if (!shadowNode.getTraits().check(ShadowNodeTraits::Trait::FormsView)) {
    return;
  }

  static thread_local bool onMainThread = isOnMainThread();
  if (onMainThread) {
    // View preallocation is not beneficial when rendering on the main thread
    return;
  }

  auto shadowView = ShadowView(shadowNode);

  {
    std::lock_guard lock(preallocateMutex_);
    preallocatedViewsQueue_.push_back(
        {.shadowView = std::move(shadowView),
         .family = shadowNode.getFamilyShared()});
  }
}

void FabricMountingManager::preallocateRegisteredView(
    const ShadowView& shadowView) {
  TraceSection section("FabricMountingManager::preallocateRegisteredView");

  bool isLayoutableShadowNode = shadowView.layoutMetrics != EmptyLayoutMetrics;

  static auto preallocateView =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jint, jint, jint, jobject, jobject, jboolean)>(
              "preallocateView");

  // Do not hold onto Java object from C
  // We DO want to hold onto C object from Java, since we don't know the
  // lifetime of the Java object
  jni::local_ref<StateWrapperImpl::JavaPart> javaStateWrapper = nullptr;

  // Paragraph only has a dummy state during view preallocation.
  // Updating state on Android side has a cost and doing it unnecessarily for
  // dummy state is wasteful.
  bool preventPassingStateWrapperForText =
      strcmp(shadowView.componentName, "Paragraph") == 0;
  if (shadowView.state != nullptr && !preventPassingStateWrapperForText) {
    javaStateWrapper = StateWrapperImpl::newObjectCxxArgs(shadowView.state);
  }

  jni::local_ref<jobject> props = getProps({}, shadowView);

  jint componentNameId = getPlatformComponentNameId(shadowView);

  preallocateView(
      javaUIManager_,
      shadowView.surfaceId,
      shadowView.tag,
      componentNameId,
      props.get(),
      (javaStateWrapper != nullptr ? javaStateWrapper.get() : nullptr),
      static_cast<unsigned char>(isLayoutableShadowNode));
}

bool FabricMountingManager::isOnMainThread() {
  static auto isOnMainThread =
      JFabricUIManager::javaClassStatic()->getMethod<jboolean()>(
          "isOnMainThread");
  return isOnMainThread(javaUIManager_) != 0u;
}

void FabricMountingManager::dispatchCommand(
    const ShadowView& shadowView,
    const std::string& commandName,
    const folly::dynamic& args) {
  static auto dispatchCommand =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jint, jint, jstring, ReadableArray::javaobject)>(
              "dispatchCommand");
  auto command = jni::make_jstring(commandName);
  auto argsArray = jni::adopt_local(
      reinterpret_cast<ReadableArray::javaobject>(
          ReadableNativeArray::newObjectCxxArgs(args).release()));
  dispatchCommand(
      javaUIManager_,
      shadowView.surfaceId,
      shadowView.tag,
      command.get(),
      argsArray.get());
}

void FabricMountingManager::sendAccessibilityEvent(
    const ShadowView& shadowView,
    const std::string& eventType) {
  static auto sendAccessibilityEventFromJS =
      JFabricUIManager::javaClassStatic()->getMethod<void(jint, jint, jstring)>(
          "sendAccessibilityEventFromJS");

  auto eventTypeStr = jni::make_jstring(eventType);
  sendAccessibilityEventFromJS(
      javaUIManager_, shadowView.surfaceId, shadowView.tag, eventTypeStr.get());
}

void FabricMountingManager::setIsJSResponder(
    const ShadowView& shadowView,
    bool isJSResponder,
    bool blockNativeResponder) {
  static auto setJSResponder =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jint, jint, jint, jboolean)>("setJSResponder");

  static auto clearJSResponder =
      JFabricUIManager::javaClassStatic()->getMethod<void()>(
          "clearJSResponder");

  if (isJSResponder) {
    setJSResponder(
        javaUIManager_,
        shadowView.surfaceId,
        shadowView.tag,
        // The closest non-flattened ancestor of the same value if the node is
        // not flattened. For now, we don't support the case when the node can
        // be flattened because the only component that uses this feature -
        // ScrollView - cannot be flattened.
        shadowView.tag,
        (jboolean)blockNativeResponder);
  } else {
    clearJSResponder(javaUIManager_);
  }
}

void FabricMountingManager::onAnimationStarted() {
  static auto layoutAnimationsStartedJNI =
      JFabricUIManager::javaClassStatic()->getMethod<void()>(
          "onAnimationStarted");

  layoutAnimationsStartedJNI(javaUIManager_);
}

void FabricMountingManager::onAllAnimationsComplete() {
  static auto allAnimationsCompleteJNI =
      JFabricUIManager::javaClassStatic()->getMethod<void()>(
          "onAllAnimationsComplete");

  allAnimationsCompleteJNI(javaUIManager_);
}

void FabricMountingManager::synchronouslyUpdateViewOnUIThread(
    Tag viewTag,
    const folly::dynamic& props) {
  static auto synchronouslyUpdateViewOnUIThreadJNI =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jint, ReadableMap::javaobject)>(
              "synchronouslyUpdateViewOnUIThread");
  auto propsMap = jni::adopt_local(
      reinterpret_cast<ReadableMap::javaobject>(
          ReadableNativeMap::newObjectCxxArgs(props).release()));
  synchronouslyUpdateViewOnUIThreadJNI(javaUIManager_, viewTag, propsMap.get());
}

void FabricMountingManager::synchronouslyUpdateAnimatedProps(
    const std::unordered_map<Tag, AnimatedProps>& updates) {
  TraceSection s(
      "FabricMountingManager::synchronouslyUpdateAnimatedProps",
      "viewCount",
      updates.size());
  if (useBinaryAnimatedProps()) {
    std::vector<int32_t> records;
    std::vector<folly::dynamic> fallback;
    for (const auto& [tag, props] : updates) {
      if (props.rawProps || !props.props.empty()) {
        records.insert(records.end(), {tag, -1});
        fallback.push_back(animationbackend::packAnimatedProps(props));
      }
    }
    synchronouslyUpdateViewBinaryBatch(records, std::move(fallback));
    return;
  }
  static auto synchronouslyUpdateViewBatchJNI =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jintArray, jdoubleArray, jni::jtypeArray<jobject>)>(
              "synchronouslyUpdateViewBatch");
  auto buffer = encodeAnimatedProps(updates);
  auto ints = jni::JArrayInt::newArray(buffer.ints.size());
  ints->setRegion(
      0, static_cast<jsize>(buffer.ints.size()), buffer.ints.data());
  auto doubles = jni::JArrayDouble::newArray(buffer.doubles.size());
  doubles->setRegion(
      0, static_cast<jsize>(buffer.doubles.size()), buffer.doubles.data());
  auto rawProps = jni::JArrayClass<jobject>::newArray(buffer.rawProps.size());
  for (size_t i = 0; i < buffer.rawProps.size(); i++) {
    rawProps->setElement(
        i,
        ReadableNativeMap::newObjectCxxArgs(std::move(buffer.rawProps[i]))
            .get());
  }
  synchronouslyUpdateViewBatchJNI(
      javaUIManager_, ints.get(), doubles.get(), rawProps.get());
}

void FabricMountingManager::synchronouslyUpdateViewBinaryBatch(
    const std::vector<int32_t>& records,
    std::vector<folly::dynamic> fallback) {
  if (records.empty())
    return;
  auto ints = jni::JArrayInt::newArray(records.size());
  ints->setRegion(0, static_cast<jsize>(records.size()), records.data());
  auto rawProps = jni::JArrayClass<jobject>::newArray(fallback.size());
  for (size_t i = 0; i < fallback.size(); i++) {
    rawProps->setElement(
        i, ReadableNativeMap::newObjectCxxArgs(std::move(fallback[i])).get());
  }
  static auto update =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jintArray, jni::jtypeArray<jobject>)>(
              "synchronouslyUpdateViewBinaryBatch");
  update(javaUIManager_, ints.get(), rawProps.get());
}

#ifdef RN_SERIALIZABLE_STATE
void FabricMountingManager::releaseAnimatedRecords() {
  std::lock_guard lock(animatedRecordsMutex_);
  if (!animatedRecordsInUse_) {
    std::vector<int32_t>().swap(animatedRecordsBuffer_);
    animatedRecordsArray_.reset();
    emptyAnimatedRawProps_.reset();
  }
}

void FabricMountingManager::synchronouslyUpdateAnimatedRecords(
    const AnimationFrame& frame) {
  std::unique_lock lock(animatedRecordsMutex_);
  if (frame.empty())
    return;
  auto nested = std::exchange(animatedRecordsInUse_, true);
  auto restore = folly::makeGuard([&] {
    if (!lock.owns_lock())
      lock.lock();
    if (!nested)
      animatedRecordsInUse_ = false;
  });
  std::vector<int32_t> nestedBuffer;
  auto& buffer = nested ? nestedBuffer : animatedRecordsBuffer_;
  buffer.clear();
  for (const auto& slot : frame.records.slots) {
    auto records = frame.records.records(slot);
    auto start = buffer.size();
    buffer.insert(buffer.end(), {slot.tag, 0});
    for (size_t i = 0; i < records.size();) {
      auto end = i + binaryTokenSize(records.data(), i);
      if (isJavaAnimatedProp(records[i] >> 8))
        buffer.insert(buffer.end(), records.begin() + i, records.begin() + end);
      i = end;
    }
    if (buffer.size() == start + 2)
      buffer.resize(start);
    else
      buffer[start + 1] = static_cast<int32_t>(buffer.size() - start - 2);
  }
  std::vector<folly::dynamic> fallback;
  for (const auto& [tag, mutation] : frame.cold) {
    if (mutation.props.rawProps || !mutation.props.props.empty()) {
      buffer.insert(buffer.end(), {tag, -1});
      fallback.push_back(animationbackend::packAnimatedProps(mutation.props));
    }
  }
  if (buffer.capacity() > buffer.size() * 2)
    std::vector<int32_t>(buffer).swap(buffer);
  if (buffer.empty()) {
    if (!nested) {
      animatedRecordsArray_.reset();
      emptyAnimatedRawProps_.reset();
    }
    return;
  }
  jni::global_ref<jni::JArrayInt> ints;
  if (nested)
    ints = jni::make_global(jni::JArrayInt::newArray(buffer.size()));
  else
    ints = animatedRecordsArray_;
  if (!ints || ints->size() < buffer.size() || ints->size() > buffer.size() * 2)
    ints = jni::make_global(jni::JArrayInt::newArray(buffer.size()));
  if (!nested) {
    animatedRecordsArray_ = ints;
  }
  ints->setRegion(0, static_cast<jsize>(buffer.size()), buffer.data());
  if (!emptyAnimatedRawProps_)
    emptyAnimatedRawProps_ =
        jni::make_global(jni::JArrayClass<jobject>::newArray(0));
  static auto update =
      JFabricUIManager::javaClassStatic()
          ->getMethod<void(jintArray, jint, jni::jtypeArray<jobject>)>(
              "synchronouslyUpdateViewBinaryBatch");
  jni::local_ref<jni::JArrayClass<jobject>> rawProps;
  if (fallback.empty())
    rawProps = jni::make_local(emptyAnimatedRawProps_);
  else
    rawProps = jni::JArrayClass<jobject>::newArray(fallback.size());
  for (size_t i = 0; i < fallback.size(); ++i)
    rawProps->setElement(
        i, ReadableNativeMap::newObjectCxxArgs(std::move(fallback[i])).get());
  auto size = static_cast<jint>(buffer.size());
  lock.unlock();
  update(javaUIManager_, ints.get(), size, rawProps.get());
}
#endif

void FabricMountingManager::captureViewSnapshot(Tag tag, SurfaceId surfaceId) {
  static auto captureViewSnapshotJNI =
      JFabricUIManager::javaClassStatic()->getMethod<void(jint, jint)>(
          "captureViewSnapshot");
  captureViewSnapshotJNI(javaUIManager_, tag, surfaceId);
}

void FabricMountingManager::setViewSnapshot(
    Tag sourceTag,
    Tag targetTag,
    SurfaceId surfaceId) {
  static auto setViewSnapshotJNI =
      JFabricUIManager::javaClassStatic()->getMethod<void(jint, jint, jint)>(
          "setViewSnapshot");
  setViewSnapshotJNI(javaUIManager_, sourceTag, targetTag, surfaceId);
}

void FabricMountingManager::clearPendingSnapshots() {
  static auto clearPendingSnapshotsJNI =
      JFabricUIManager::javaClassStatic()->getMethod<void()>(
          "clearPendingSnapshots");
  clearPendingSnapshotsJNI(javaUIManager_);
}

void FabricMountingManager::scheduleReactRevisionMerge(SurfaceId surfaceId) {
  static const auto scheduleReactRevisionMerge =
      JFabricUIManager::javaClassStatic()->getMethod<void(int32_t)>(
          "scheduleReactRevisionMerge");
  scheduleReactRevisionMerge(javaUIManager_, surfaceId);
}

} // namespace facebook::react
