/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <UIKit/UIKit.h>
#import <XCTest/XCTest.h>

#import <react/renderer/graphics/AppleSemanticColorLookup.h>
#import <react/renderer/graphics/RCTPlatformColorUtils.h>

#import <string>
#import <vector>

using namespace facebook::react;

namespace {

// Resolves "asset:<name>" as an app asset and "system:<name>" as a system color.
struct PrefixColorPolicy {
  using ColorType = UIColor;

  static UIColor *_Nullable colorNamed(NSString *name)
  {
    return [name isEqualToString:@"asset:green"] ? UIColor.greenColor : nil;
  }

  static UIColor *_Nullable systemColorNamed(NSString *name)
  {
    if ([name isEqualToString:@"asset:green"] || [name isEqualToString:@"system:blue"]) {
      return UIColor.blueColor;
    }
    return nil;
  }
};

} // namespace

@interface RCTSemanticColorLookupTests : XCTestCase
@end

@implementation RCTSemanticColorLookupTests

- (void)testAppAssetWinsOverSystemColor
{
  std::vector<std::string> items{"asset:green"};
  XCTAssertEqualObjects(apple::colorFromSemanticItemsOrNil<PrefixColorPolicy>(items), UIColor.greenColor);
}

- (void)testFirstNameThatResolvesWins
{
  std::vector<std::string> items{"missing", "system:blue", "asset:green"};
  XCTAssertEqualObjects(apple::colorFromSemanticItemsOrNil<PrefixColorPolicy>(items), UIColor.blueColor);
}

- (void)testNamesThatAreNotUtf8AreSkipped
{
  std::vector<std::string> items{"\xFF\xFE", "system:blue"};
  XCTAssertEqualObjects(apple::colorFromSemanticItemsOrNil<PrefixColorPolicy>(items), UIColor.blueColor);
}

- (void)testMissReturnsNil
{
  std::vector<std::string> items{"missing"};
  XCTAssertNil(apple::colorFromSemanticItemsOrNil<PrefixColorPolicy>(items));
}

- (void)testCallClassColorSelectorReturnsNilForAnUnknownSelector
{
  XCTAssertEqualObjects(apple::callClassColorSelector([UIColor class], @"systemRedColor"), UIColor.systemRedColor);
  XCTAssertNil(apple::callClassColorSelector([UIColor class], @"notASystemColor"));
}

- (void)testUIKitResolvesSystemColorsWithOrWithoutTheColorSuffix
{
  std::vector<std::string> plain{"systemRed"};
  std::vector<std::string> suffixed{"systemRedColor"};
  XCTAssertEqualObjects(RCTPlatformColorFromSemanticItemsOrNil(plain), UIColor.systemRedColor);
  XCTAssertEqualObjects(RCTPlatformColorFromSemanticItemsOrNil(suffixed), UIColor.systemRedColor);
}

- (void)testUIKitMissIsNilOrClear
{
  std::vector<std::string> items{"notASystemColor"};
  XCTAssertNil(RCTPlatformColorFromSemanticItemsOrNil(items));
  XCTAssertEqualObjects(RCTPlatformColorFromSemanticItems(items), UIColor.clearColor);
}

- (void)testUIKitIgnoresSelectorsOutsideItsTable
{
  std::vector<std::string> items{"red"};
  XCTAssertNil(RCTPlatformColorFromSemanticItemsOrNil(items));
}

@end
