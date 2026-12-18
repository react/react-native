/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <React/Debug.h>
#include <React/MapBuffer.h>
#include <fbjni/fbjni.h>

#include <fbjni/ByteBuffer.h>

namespace facebook::react {

struct JMapBuffer : public jni::JavaClass<JMapBuffer> {
  static auto constexpr kJavaDescriptor = "Lcom/facebook/react/common/mapbuffer/MapBuffer;";
};

class JReadableMapBuffer : public jni::HybridClass<JReadableMapBuffer> {
 public:
  static auto constexpr kJavaDescriptor = "Lcom/facebook/react/common/mapbuffer/ReadableMapBuffer;";

  static jni::local_ref<JReadableMapBuffer::jhybridobject> createWithContents(MapBuffer &&map);

  /**
   * Stack-bound RAII guard exposing a caller-owned [MapBuffer] to Java as a
   * `MapBuffer` (`ByteBufferMapBuffer`) without copying bytes or allocating a
   * `HybridClass` destructor.
   *
   * Lifetime guarantee:
   * - The raw direct `ByteBuffer` never leaves C++; Java only receives the
   *   wrapped `MapBuffer` view.
   * - `map` MUST outlive this guard without being moved or mutated (declare
   *   `ScopedMapBuffer` after `map` in the same scope).
   * - On destruction (including during exception unwinding), the guard
   *   unconditionally invokes `ByteBufferMapBuffer.close()`, invalidating the
   *   root view and all nested sub-views/entries so any escaped Java reference
   *   fails fast with `IllegalStateException`.
   */
  class ScopedMapBuffer {
   public:
    explicit ScopedMapBuffer(MapBuffer &map);
    ~ScopedMapBuffer() noexcept;

    ScopedMapBuffer(const ScopedMapBuffer &) = delete;
    ScopedMapBuffer &operator=(const ScopedMapBuffer &) = delete;
    ScopedMapBuffer(ScopedMapBuffer &&) = delete;
    ScopedMapBuffer &operator=(ScopedMapBuffer &&) = delete;

    JMapBuffer::javaobject get() const noexcept
    {
      return javaMapBuffer_.get();
    }

   private:
    jni::local_ref<JMapBuffer::javaobject> javaMapBuffer_;
    jmethodID closeMethodId_{nullptr};
  };

  explicit JReadableMapBuffer(MapBuffer &&map);

  std::vector<uint8_t> data() const;

 private:
  jni::local_ref<jni::JByteBuffer> importByteBuffer();

  std::vector<uint8_t> serializedData_;
};

} // namespace facebook::react
