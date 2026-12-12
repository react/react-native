/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>

#import <react/renderer/textlayoutmanager/TextLayoutManager.h>

#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/AttributedStringBox.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/attributedstring/TextAttributes.h>
#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/telemetry/TransactionTelemetry.h>
#include <react/utils/ContextContainer.h>

#include <memory>

using namespace facebook::react;

@interface RCTTextMeasureCacheTests : XCTestCase

@end

@implementation RCTTextMeasureCacheTests {
  std::unique_ptr<TextLayoutManager> _textLayoutManager;
  std::unique_ptr<TransactionTelemetry> _telemetry;
}

- (void)setUp
{
  [super setUp];
  _textLayoutManager = std::make_unique<TextLayoutManager>(std::make_shared<const ContextContainer>());
  _telemetry = std::make_unique<TransactionTelemetry>();
  _telemetry->setAsThreadLocal();
}

- (void)tearDown
{
  _telemetry->unsetAsThreadLocal();
  _telemetry.reset();
  _textLayoutManager.reset();
  [super tearDown];
}

static AttributedStringBox AttributedStringBoxWithText(std::string text)
{
  auto attributedString = AttributedString{};
  attributedString.appendFragment(
      {.string = std::move(text), .textAttributes = TextAttributes::defaultTextAttributes()});
  return AttributedStringBox{attributedString};
}

static LayoutConstraints ConstraintsWithMaximumWidth(Float maximumWidth)
{
  auto constraints = LayoutConstraints{};
  constraints.maximumSize.width = maximumWidth;
  return constraints;
}

- (TextMeasurement)measure:(const AttributedStringBox &)attributedStringBox
               constraints:(const LayoutConstraints &)constraints
{
  return _textLayoutManager->measure(attributedStringBox, ParagraphAttributes{}, TextLayoutContext{}, constraints);
}

- (void)testConstraintsThatDifferOnlyInMinimumSizeShareAMeasurement
{
  auto text = AttributedStringBoxWithText("Hello, world");

  auto constraints = ConstraintsWithMaximumWidth(200);
  auto measurement = [self measure:text constraints:constraints];
  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 1);

  auto withMinimumSize = constraints;
  withMinimumSize.minimumSize = facebook::react::Size{.width = 150, .height = 60};
  auto measurementWithMinimumSize = [self measure:text constraints:withMinimumSize];

  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 1);
  // The shared measurement is still clamped to the caller's constraints.
  XCTAssertLessThan(measurement.size.width, 150);
  XCTAssertEqual(measurementWithMinimumSize.size.width, 150);
  XCTAssertEqual(measurementWithMinimumSize.size.height, 60);
}

- (void)testConstraintsThatDifferOnlyInMaximumHeightShareAMeasurement
{
  auto text = AttributedStringBoxWithText("Hello, world");

  auto constraints = ConstraintsWithMaximumWidth(200);
  auto measurement = [self measure:text constraints:constraints];
  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 1);
  XCTAssertGreaterThan(measurement.size.height, 5);

  auto withMaximumHeight = constraints;
  withMaximumHeight.maximumSize.height = 5;
  auto measurementWithMaximumHeight = [self measure:text constraints:withMaximumHeight];

  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 1);
  // The shared measurement is still clamped to the caller's constraints.
  XCTAssertEqual(measurementWithMaximumHeight.size.height, 5);
  XCTAssertEqual(measurementWithMaximumHeight.size.width, measurement.size.width);
}

- (void)testConstraintsWithADifferentMaximumWidthMeasureAgain
{
  auto text = AttributedStringBoxWithText("Hello, world");

  [self measure:text constraints:ConstraintsWithMaximumWidth(200)];
  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 1);

  [self measure:text constraints:ConstraintsWithMaximumWidth(30)];
  XCTAssertEqual(_telemetry->getNumberOfTextMeasurements(), 2);
}

@end
