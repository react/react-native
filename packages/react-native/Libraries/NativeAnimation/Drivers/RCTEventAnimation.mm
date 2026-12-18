/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTEventAnimation.h>

@implementation RCTEventAnimation {
  NSArray<NSString *> *_eventPath;
  NSNumber *_constantValue;
}

- (instancetype)initWithEventPath:(NSArray<NSString *> *)eventPath valueNode:(RCTValueAnimatedNode *)valueNode
{
  return [self initWithEventPath:eventPath constantValue:nil valueNode:valueNode];
}

- (instancetype)initWithEventPath:(NSArray<NSString *> *)eventPath
                    constantValue:(NSNumber *)constantValue
                        valueNode:(RCTValueAnimatedNode *)valueNode
{
  if ((self = [super init]) != nullptr) {
    _eventPath = eventPath;
    _constantValue = constantValue;
    _valueNode = valueNode;
  }
  return self;
}

- (void)updateWithEvent:(id<RCTEvent>)event
{
  NSNumber *currentValue = _constantValue;
  if (currentValue == nil) {
    NSArray *args = event.arguments;
    // Supported events args are in the following order: viewTag, eventName, eventData.
    id nestedValue = args[2];
    for (NSString *key in _eventPath) {
      nestedValue = [nestedValue valueForKey:key];
    }
    currentValue = (NSNumber *)nestedValue;
  }

  _valueNode.value = currentValue.doubleValue;
  [_valueNode setNeedsUpdate];
}

@end
