/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RendererCore.h>
#include <React/Utils.h>
#include <react/jni/SafeReleaseJniRef.h>
#include <react/renderer/attributedstring/AttributedStringBox.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/textlayoutmanager/JPreparedLayout.h>
#include <react/renderer/textlayoutmanager/TextLayoutContext.h>
#include <react/renderer/textlayoutmanager/TextMeasureCache.h>
#include <react/utils/SimpleThreadSafeCache.h>

#include <fbjni/fbjni.h>
#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <variant>
#include <vector>

namespace facebook::react {

class TextLayoutManager;

/*
 * Cross platform facade for text measurement (e.g. Android-specific
 * TextLayoutManager)
 */
class TextLayoutManager {
 public:
  /*
   * A prepared layout's Java object. Copies share one JNI global reference, so
   * returning a cached layout or storing it in state doesn't create another.
   */
  class PreparedTextLayout {
   public:
    PreparedTextLayout() = default;
    explicit PreparedTextLayout(jni::global_ref<JPreparedLayout> ref)
        : ref_(std::make_shared<const SafeReleaseJniRef<jni::global_ref<JPreparedLayout>>>(std::move(ref)))
    {
    }

    PreparedTextLayout withDivergentReactTags() const
    {
      PreparedTextLayout copy(*this);
      copy.hasDivergentReactTags_ = true;
      return copy;
    }

    JPreparedLayout::javaobject get() const
    {
      return ref_ ? ref_->get() : nullptr;
    }

    bool isCachedInJava() const noexcept
    {
      return javaCached_ != nullptr;
    }

    bool hasDivergentReactTags() const noexcept
    {
      return hasDivergentReactTags_;
    }

    explicit operator bool() const noexcept
    {
      return (ref_ && *ref_) || javaCached_ != nullptr;
    }

   private:
    friend class TextLayoutManager;

    jlong cacheId() const noexcept
    {
      return javaCached_ ? javaCached_->cacheId : 0;
    }

    const TextMeasurement *cachedMeasurementFor(const LayoutConstraints &layoutConstraints) const noexcept
    {
      if (javaCached_ && javaCached_->cachedConstraints == layoutConstraints) {
        return &javaCached_->cachedMeasurement;
      }
      return nullptr;
    }

    struct PendingReleaseQueue {
      std::atomic<bool> hasPending{false};
      std::mutex mutex;
      std::vector<jlong> ids;

      void enqueue(jlong id)
      {
        std::lock_guard<std::mutex> lock(mutex);
        ids.push_back(id);
        hasPending.store(true, std::memory_order_release);
      }
    };

    struct JavaCachedLayout {
      jlong cacheId{0};
      LayoutConstraints cachedConstraints{};
      TextMeasurement cachedMeasurement;
      std::weak_ptr<PendingReleaseQueue> releaseQueue;

      JavaCachedLayout(
          jlong id,
          LayoutConstraints constraints,
          TextMeasurement measurement,
          std::weak_ptr<PendingReleaseQueue> queue)
          : cacheId(id),
            cachedConstraints(constraints),
            cachedMeasurement(std::move(measurement)),
            releaseQueue(std::move(queue))
      {
      }

      JavaCachedLayout(const JavaCachedLayout &) = delete;
      JavaCachedLayout &operator=(const JavaCachedLayout &) = delete;
      JavaCachedLayout(JavaCachedLayout &&) = delete;
      JavaCachedLayout &operator=(JavaCachedLayout &&) = delete;

      ~JavaCachedLayout()
      {
        if (cacheId != 0) {
          if (auto queue = releaseQueue.lock()) {
            queue->enqueue(cacheId);
          }
        }
      }
    };

    PreparedTextLayout(
        jlong cacheId,
        LayoutConstraints cachedConstraints,
        TextMeasurement cachedMeasurement,
        std::weak_ptr<PendingReleaseQueue> releaseQueue)
        : javaCached_(
              std::make_shared<const JavaCachedLayout>(
                  cacheId,
                  cachedConstraints,
                  std::move(cachedMeasurement),
                  std::move(releaseQueue)))
    {
    }

    std::shared_ptr<const SafeReleaseJniRef<jni::global_ref<JPreparedLayout>>> ref_;
    std::shared_ptr<const JavaCachedLayout> javaCached_;
    bool hasDivergentReactTags_{false};
  };

  TextLayoutManager(const std::shared_ptr<const ContextContainer> &contextContainer);

  /*
   * Not copyable.
   */
  TextLayoutManager(const TextLayoutManager &) = delete;
  TextLayoutManager &operator=(const TextLayoutManager &) = delete;

  /*
   * Not movable.
   */
  TextLayoutManager(TextLayoutManager &&) = delete;
  TextLayoutManager &operator=(TextLayoutManager &&) = delete;

  /*
   * Measures `attributedString` using native text rendering infrastructure.
   */
  TextMeasurement measure(
      const AttributedStringBox &attributedStringBox,
      const ParagraphAttributes &paragraphAttributes,
      const TextLayoutContext &layoutContext,
      const LayoutConstraints &layoutConstraints) const;

  /**
   * Measures an AttributedString on the platform, as identified by some
   * opaque cache ID.
   */
  TextMeasurement measureCachedSpannableById(
      int64_t cacheId,
      const ParagraphAttributes &paragraphAttributes,
      const TextLayoutContext &layoutContext,
      const LayoutConstraints &layoutConstraints) const;

  /*
   * Measures lines of `attributedString` using native text rendering
   * infrastructure.
   */
  LinesMeasurements measureLines(
      const AttributedStringBox &attributedStringBox,
      const ParagraphAttributes &paragraphAttributes,
      const Size &size) const;

  /**
   * Create a platform representation of fully laid out text, to later be
   * reused.
   */
  PreparedTextLayout prepareLayout(
      const AttributedString &attributedString,
      const ParagraphAttributes &paragraphAttributes,
      const TextLayoutContext &layoutContext,
      const LayoutConstraints &layoutConstraints) const;

  /**
   * Derive text and attachment measurements from a PreparedTextLayout.
   */
  TextMeasurement measurePreparedLayout(
      const PreparedTextLayout &layout,
      const TextLayoutContext &layoutContext,
      const LayoutConstraints &layoutConstraints) const;

  /**
   * Resolve a Java-cached PreparedTextLayout into a local JNI reference for
   * mounting, attaching fragment React tags when divergent and draining any
   * pending released cache IDs.
   */
  jni::local_ref<JPreparedLayout> resolvePreparedLayoutForMount(
      const PreparedTextLayout &preparedLayout,
      const AttributedString &attributedString) const;

 private:
  struct PreparedTextCacheProbe {
    const AttributedString *attributedString;
    const ParagraphAttributes *paragraphAttributes;
    LayoutConstraints layoutConstraints;
    Float pointScaleFactor;
  };

  struct PreparedTextCacheKeyHash {
    using is_transparent = void;

    size_t operator()(const std::shared_ptr<const PreparedTextCacheKey> &key) const
    {
      return std::hash<PreparedTextCacheKey>{}(*key);
    }

    size_t operator()(const PreparedTextCacheProbe &probe) const
    {
      return facebook::react::detail::hashConstrainedTextCacheKey(
          attributedStringHashDisplayWise(*probe.attributedString),
          *probe.paragraphAttributes,
          probe.layoutConstraints,
          probe.pointScaleFactor);
    }
  };

  struct PreparedTextCacheKeyEqual {
    using is_transparent = void;

    bool operator()(
        const std::shared_ptr<const PreparedTextCacheKey> &lhs,
        const std::shared_ptr<const PreparedTextCacheKey> &rhs) const
    {
      return *lhs == *rhs;
    }

    bool operator()(const std::shared_ptr<const PreparedTextCacheKey> &lhs, const PreparedTextCacheProbe &rhs) const
    {
      return areAttributedStringsEquivalentDisplayWise(lhs->attributedString, *rhs.attributedString) &&
          lhs->paragraphAttributes.equalsForTextCache(*rhs.paragraphAttributes) &&
          lhs->layoutConstraints == rhs.layoutConstraints &&
          exactFloatEquality(lhs->pointScaleFactor, rhs.pointScaleFactor);
    }

    bool operator()(const PreparedTextCacheProbe &lhs, const std::shared_ptr<const PreparedTextCacheKey> &rhs) const
    {
      return (*this)(rhs, lhs);
    }
  };

  class JavaPreparedTextCache {
   public:
    explicit JavaPreparedTextCache(size_t maxSize) : maxSize_(maxSize) {}

    template <typename GeneratorT>
    std::pair<std::shared_ptr<const PreparedTextCacheKey>, PreparedTextLayout> getOrCreate(
        const AttributedString &attributedString,
        const ParagraphAttributes &paragraphAttributes,
        const LayoutConstraints &layoutConstraints,
        Float pointScaleFactor,
        GeneratorT &&generator) const
    {
      const PreparedTextCacheProbe probe{
          .attributedString = &attributedString,
          .paragraphAttributes = &paragraphAttributes,
          .layoutConstraints = layoutConstraints,
          .pointScaleFactor = pointScaleFactor};

      std::unique_lock<std::mutex> lock(mutex_);
      if (auto it = map_.find(probe); it != map_.end()) {
        list_.splice(list_.begin(), list_, it->second);
        return {it->first, it->second->second};
      }
      lock.unlock();

      auto value = std::forward<GeneratorT>(generator)();
      auto cacheKey = std::make_shared<const PreparedTextCacheKey>(PreparedTextCacheKey{
          .attributedString = attributedString,
          .paragraphAttributes = paragraphAttributes,
          .layoutConstraints = layoutConstraints,
          .pointScaleFactor = pointScaleFactor});

      if (maxSize_ > 0) {
        lock.lock();
        if (auto it = map_.find(probe); it != map_.end()) {
          list_.splice(list_.begin(), list_, it->second);
          return {it->first, it->second->second};
        }
        list_.emplace_front(cacheKey, value);
        map_.insert_or_assign(cacheKey, list_.begin());
        if (list_.size() > maxSize_) {
          map_.erase(list_.back().first);
          list_.pop_back();
        }
      }
      return {std::move(cacheKey), std::move(value)};
    }

   private:
    using EntryT = std::pair<std::shared_ptr<const PreparedTextCacheKey>, PreparedTextLayout>;
    using ListIterator = std::list<EntryT>::iterator;

    size_t maxSize_;
    mutable std::mutex mutex_;
    mutable std::list<EntryT> list_;
    mutable std::unordered_map<
        std::shared_ptr<const PreparedTextCacheKey>,
        ListIterator,
        PreparedTextCacheKeyHash,
        PreparedTextCacheKeyEqual>
        map_;
  };

  using PreparedTextCacheVariant = std::variant<
      SimpleThreadSafeCache<PreparedTextCacheKey, PreparedTextLayout, -1 /* Set dynamically*/>,
      JavaPreparedTextCache>;

  static PreparedTextCacheVariant makePreparedTextCache();

  jni::local_ref<jni::JArrayLong> drainPendingEvictions() const;

  std::shared_ptr<const ContextContainer> contextContainer_;
  TextMeasureCache textMeasureCache_;
  LineMeasureCache lineMeasureCache_;
  PreparedTextCacheVariant preparedTextCache_;
  std::shared_ptr<PreparedTextLayout::PendingReleaseQueue> pendingReleaseQueue_;
};

} // namespace facebook::react
