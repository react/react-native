/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NativeBase64.h"

#include <react/utils/Base64.h>

#include <array>
#include <cstdint>
#include <string_view>

namespace facebook::react {

namespace {

constexpr auto kDecodeTable = [] {
  std::array<uint8_t, 256> table{};
  constexpr std::string_view charset =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (size_t i = 0; i < charset.size(); i++) {
    table[static_cast<uint8_t>(charset[i])] = static_cast<uint8_t>(i);
  }
  table['-'] = 62;
  table['_'] = 63;
  return table;
}();

class Decoder {
 public:
  Decoder(uint8_t* output, size_t size)
      : output_(output), end_(output + size) {}

  template <typename Char>
  void append(const Char* text, size_t length) {
    size_t i = 0;
    while (i < length && count_ != 0) {
      push(text[i++]);
    }
    while (length - i >= 4 && end_ - output_ >= 3) {
      uint32_t group = value(text[i]) << 18 | value(text[i + 1]) << 12 |
          value(text[i + 2]) << 6 | value(text[i + 3]);
      output_[0] = static_cast<uint8_t>(group >> 16);
      output_[1] = static_cast<uint8_t>(group >> 8);
      output_[2] = static_cast<uint8_t>(group);
      output_ += 3;
      i += 4;
    }
    while (i < length) {
      push(text[i++]);
    }
  }

 private:
  template <typename Char>
  static uint32_t value(Char character) {
    return kDecodeTable[static_cast<uint8_t>(character)];
  }

  template <typename Char>
  void push(Char character) {
    group_ = group_ << 6 | value(character);
    if (++count_ == 4) {
      for (int shift = 16; shift >= 0 && output_ != end_; shift -= 8) {
        *output_++ = static_cast<uint8_t>(group_ >> shift);
      }
      group_ = 0;
      count_ = 0;
    }
  }

  uint8_t* output_;
  uint8_t* end_;
  uint32_t group_{0};
  int count_{0};
};

} // namespace

NativeBase64::NativeBase64(std::shared_ptr<CallInvoker> jsInvoker)
    : NativeBase64CxxSpec(std::move(jsInvoker)) {}

jsi::String NativeBase64::encode(
    jsi::Runtime& runtime,
    jsi::ArrayBuffer data,
    double byteOffset,
    double byteLength) {
  auto size = static_cast<double>(data.size(runtime));
  if (!(byteOffset >= 0 && byteLength >= 0 &&
        byteOffset + byteLength <= size)) {
    throw jsi::JSError(runtime, "The range is outside the ArrayBuffer");
  }
  auto encoded = base64Encode(
      std::string_view(
          reinterpret_cast<const char*>(data.data(runtime)) +
              static_cast<size_t>(byteOffset),
          static_cast<size_t>(byteLength)));
  return jsi::String::createFromAscii(runtime, encoded);
}

void NativeBase64::decode(
    jsi::Runtime& runtime,
    jsi::String text,
    jsi::ArrayBuffer output) {
  Decoder decoder(output.data(runtime), output.size(runtime));
  auto append = [&decoder](bool ascii, const void* data, size_t length) {
    if (ascii) {
      decoder.append(static_cast<const char*>(data), length);
    } else {
      decoder.append(static_cast<const char16_t*>(data), length);
    }
  };
  text.getStringData(runtime, append);
}

} // namespace facebook::react
