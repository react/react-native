/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "JReadableMapBuffer.h"

#include <stdexcept>

namespace facebook::react {

namespace {

struct JByteBufferMapBuffer
    : public jni::JavaClass<JByteBufferMapBuffer, JMapBuffer> {
  static auto constexpr kJavaDescriptor =
      "Lcom/facebook/react/common/mapbuffer/ByteBufferMapBuffer;";
};

} // namespace

jni::local_ref<jni::JByteBuffer> JReadableMapBuffer::importByteBuffer() {
  // TODO T83483191: Reevaluate what's the best approach here (allocateDirect vs
  // DirectByteBuffer).
  return jni::JByteBuffer::wrapBytes(
      serializedData_.data(), serializedData_.size());
}

std::vector<uint8_t> JReadableMapBuffer::data() const {
  return serializedData_;
}

jni::local_ref<JReadableMapBuffer::jhybridobject>
JReadableMapBuffer::createWithContents(MapBuffer&& map) {
  auto cxxPart = std::make_unique<JReadableMapBuffer>(std::move(map));
  auto javaPart = newObjectJavaArgs(cxxPart->importByteBuffer(), 0);
  setNativePointer(javaPart, std::move(cxxPart));
  return javaPart;
}

JReadableMapBuffer::ScopedMapBuffer::ScopedMapBuffer(MapBuffer& map) {
  react_native_assert((map.bytes_.size() != 0) && "Error no content in map");
  if (map.bytes_.empty()) {
    throw std::invalid_argument("Cannot borrow an empty MapBuffer");
  }
  static auto cls = JByteBufferMapBuffer::javaClassStatic();
  static auto wrapMethod =
      cls->getStaticMethod<JByteBufferMapBuffer::javaobject(
          jni::JByteBuffer::javaobject)>("wrap");
  // Resolve close() eagerly during construction so the noexcept destructor
  // never triggers a throwing fbjni method lookup or JMethod::operator().
  static jmethodID closeMethodId = cls->getMethod<void()>("close").getId();
  closeMethodId_ = closeMethodId;
  auto directBuffer =
      jni::JByteBuffer::wrapBytes(map.bytes_.data(), map.bytes_.size());
  auto wrapped = wrapMethod(cls, directBuffer.get());
  javaMapBuffer_ = jni::static_ref_cast<JMapBuffer::javaobject>(wrapped);
}

JReadableMapBuffer::ScopedMapBuffer::~ScopedMapBuffer() noexcept {
  if (!javaMapBuffer_ || closeMethodId_ == nullptr) {
    return;
  }
  JNIEnv* env = jni::Environment::current();
  jthrowable pendingException = env->ExceptionOccurred();
  if (pendingException != nullptr) {
    env->ExceptionClear();
  }
  env->CallVoidMethod(javaMapBuffer_.get(), closeMethodId_);
  if (env->ExceptionCheck() == JNI_TRUE) {
    env->ExceptionClear();
  }
  if (pendingException != nullptr) {
    env->Throw(pendingException);
    env->DeleteLocalRef(pendingException);
  }
}

JReadableMapBuffer::JReadableMapBuffer(MapBuffer&& map)
    : serializedData_(std::move(map.bytes_)) {
  react_native_assert(
      (serializedData_.size() != 0) && "Error no content in map");
}

} // namespace facebook::react
