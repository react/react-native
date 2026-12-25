/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "StringEncoding.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace facebook::jsi {

namespace {

constexpr size_t kBlockSize = 16;

bool isAscii(const char16_t* data, size_t size) {
  uint16_t bits = 0;
  for (size_t i = 0; i < size; i++) {
    bits |= data[i];
  }
  return bits < 0x80;
}

void copyAscii(char* out, const char16_t* in, size_t size) {
  for (size_t i = 0; i < size; i++) {
    out[i] = static_cast<char>(in[i]);
  }
}

size_t utf8Length(const char16_t* data, size_t size) {
  constexpr size_t kChunkSize = std::numeric_limits<uint16_t>::max() / 2;
  size_t length = size;
  for (size_t i = 0; i < size;) {
    const size_t end = std::min(size, i + kChunkSize);
    uint16_t extra = 0;
    for (; i < end; i++) {
      const uint16_t unit = data[i];
      extra += static_cast<uint16_t>(
          (unit >= 0x80) + (unit >= 0x800) - ((unit & 0xF800) == 0xD800));
    }
    length += extra;
  }
  return length;
}

bool appendWellFormedUtf8(std::string& out, const char16_t* in, size_t size) {
  const size_t length = utf8Length(in, size);
  const size_t start = out.size();
  out.resize(start + length);
  char* p = out.data() + start;
  if (length == size) {
    copyAscii(p, in, size);
    return true;
  }

  for (size_t i = 0; i < size;) {
    if (size - i >= kBlockSize && isAscii(in + i, kBlockSize)) {
      copyAscii(p, in + i, kBlockSize);
      p += kBlockSize;
      i += kBlockSize;
      continue;
    }
    const size_t end = std::min(size, i + kBlockSize);
    while (i < end) {
      uint32_t c = in[i++];
      if (c < 0x80) {
        *p++ = static_cast<char>(c);
        continue;
      }
      if (c < 0x800) {
        *p++ = static_cast<char>(0xC0 | (c >> 6));
        *p++ = static_cast<char>(0x80 | (c & 0x3F));
        continue;
      }
      if ((c & 0xF800) == 0xD800) {
        if (c >= 0xDC00 || i == size || (in[i] & 0xFC00) != 0xDC00) {
          return false;
        }
        c = 0x10000 + ((c - 0xD800) << 10) + (in[i++] - 0xDC00);
        *p++ = static_cast<char>(0xF0 | (c >> 18));
        *p++ = static_cast<char>(0x80 | ((c >> 12) & 0x3F));
      } else {
        *p++ = static_cast<char>(0xE0 | (c >> 12));
      }
      *p++ = static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      *p++ = static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  return true;
}

} // namespace

std::string utf8FromString(Runtime& runtime, const String& value) {
  std::string result;
  bool isWellFormed = true;
  auto append = [&](bool ascii, const void* data, size_t size) {
    if (ascii) {
      result.append(static_cast<const char*>(data), size);
    } else if (isWellFormed) {
      isWellFormed =
          appendWellFormedUtf8(result, static_cast<const char16_t*>(data), size);
    }
  };
  value.getStringData(runtime, append);
  if (!isWellFormed) {
    return value.utf8(runtime);
  }
  return result;
}

} // namespace facebook::jsi
