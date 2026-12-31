/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <jsinspector-modern/network/HttpUtils.h>

#include <gtest/gtest.h>

namespace facebook::react::jsinspector_modern {

TEST(HttpUtilsTest, MimeTypeFromHeadersFindsContentTypeInAnyCase) {
  for (const char* name :
       {"Content-Type", "content-type", "CONTENT-TYPE", "cOnTeNt-TyPe"}) {
    EXPECT_EQ(mimeTypeFromHeaders({{name, "text/plain"}}), "text/plain")
        << name;
  }
}

TEST(HttpUtilsTest, MimeTypeFromHeadersDiscardsParameters) {
  EXPECT_EQ(
      mimeTypeFromHeaders({{"Content-Type", "text/html; charset=utf-8"}}),
      "text/html");
  EXPECT_EQ(mimeTypeFromHeaders({{"Content-Type", "; charset=utf-8"}}), "");
}

TEST(HttpUtilsTest, MimeTypeFromHeadersDefaultsWithoutContentType) {
  EXPECT_EQ(mimeTypeFromHeaders({}), "application/octet-stream");
  EXPECT_EQ(
      mimeTypeFromHeaders({{"Content-Length", "42"}}),
      "application/octet-stream");
  // '\r' and '-' differ only by the ASCII case bit, but aren't letters.
  for (const char* name :
       {"Content-Type ", " Content-Type", "Content-Typ", "Content\rType"}) {
    EXPECT_EQ(
        mimeTypeFromHeaders({{name, "text/plain"}}), "application/octet-stream")
        << name;
  }
}

TEST(HttpUtilsTest, MimeTypeFromHeadersHandlesNonAsciiNames) {
  EXPECT_EQ(
      mimeTypeFromHeaders(
          {{"\xC3\x89tat", "text/plain"}, {"Content-Type", "text/html"}}),
      "text/html");
  EXPECT_EQ(
      mimeTypeFromHeaders({{"content-typ\xC3\xA9", "text/plain"}}),
      "application/octet-stream");
  EXPECT_EQ(
      mimeTypeFromHeaders({{std::string("\xFF\xFE", 2), "text/plain"}}),
      "application/octet-stream");
}

} // namespace facebook::react::jsinspector_modern
