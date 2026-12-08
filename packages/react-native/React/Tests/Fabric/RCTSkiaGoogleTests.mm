/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#include <gtest/gtest.h>
#include <react/renderer/components/text/SkiaSurface.h>

@interface RCTSkiaGoogleTests : XCTestCase
@end

@implementation RCTSkiaGoogleTests

- (void)testSkiaRegressions
{
  if (!facebook::react::skia::available()) {
    XCTFail(@"Skia backend is unavailable");
    return;
  }

  NSString *report = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
  GTEST_FLAG_SET(output, std::string("xml:") + report.UTF8String);
  GTEST_FLAG_SET(filter, "SkiaFrameTest.*:SkiaHitTest.*:SkiaParagraphTest.*:SkiaAccessibilityTest.*");
  GTEST_FLAG_SET(list_tests, false);
  GTEST_FLAG_SET(repeat, 1);
  GTEST_FLAG_SET(break_on_failure, false);
  GTEST_FLAG_SET(throw_on_failure, false);
  char name[] = "SkiaRegression";
  char *argv[] = {name, nullptr};
  int argc = 1;
  testing::InitGoogleTest(&argc, argv);
  const int result = RUN_ALL_TESTS();
  const auto *unit = testing::UnitTest::GetInstance();
  XCTAssertEqual(result, 0);
  XCTAssertGreaterThan(unit->test_to_run_count(), 0);
  XCTAssertEqual(unit->successful_test_count(), unit->test_to_run_count());
  XCTAssertEqual(unit->skipped_test_count(), 0);

  NSData *xml = [NSData dataWithContentsOfFile:report];
  if (xml == nil) {
    XCTFail(@"Missing GoogleTest XML report");
    return;
  }
  XCTAttachment *attachment = [XCTAttachment attachmentWithData:xml uniformTypeIdentifier:@"public.xml"];
  attachment.name = @"skia-gtest.xml";
  attachment.lifetime = XCTAttachmentLifetimeKeepAlways;
  [self addAttachment:attachment];
  [[NSFileManager defaultManager] removeItemAtPath:report error:nil];
}

@end
