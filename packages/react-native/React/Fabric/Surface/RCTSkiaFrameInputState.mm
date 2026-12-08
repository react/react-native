/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaFrameInputState.h"

#include <cmath>

static void RCTSkiaRequireInputMainThread(void)
{
  if (![NSThread isMainThread]) {
    [NSException raise:NSInternalInconsistencyException format:@"Skia input state requires the main thread"];
  }
}

@interface RCTSkiaInputReceipt ()
- (instancetype)initWithFrame:(id)frame owner:(uint64_t)owner failure:(uint64_t)failure sequence:(uint64_t)sequence;
@end
@implementation RCTSkiaInputReceipt
- (instancetype)initWithFrame:(id)frame owner:(uint64_t)owner failure:(uint64_t)failure sequence:(uint64_t)sequence
{
  if ((self = [super init])) {
    _frame = frame;
    _ownerEpoch = owner;
    _failureEpoch = failure;
    _sequence = sequence;
  }
  return self;
}
@end

@interface RCTSkiaInputDecision ()
- (instancetype)initWithDisposition:(RCTSkiaInputDisposition)disposition receipt:(nullable RCTSkiaInputReceipt *)receipt;
@end
@implementation RCTSkiaInputDecision
- (instancetype)initWithDisposition:(RCTSkiaInputDisposition)disposition receipt:(RCTSkiaInputReceipt *)receipt
{
  if ((self = [super init])) {
    _disposition = disposition;
    _consume = disposition == RCTSkiaInputDispositionSuppressed;
    _receipt = receipt;
  }
  return self;
}
@end

@interface RCTSkiaInputCancellation ()
- (instancetype)initWithKey:(id)key decision:(RCTSkiaInputDecision *)decision;
@end
@implementation RCTSkiaInputCancellation
- (instancetype)initWithKey:(id)key decision:(RCTSkiaInputDecision *)decision
{
  if ((self = [super init])) {
    _touchKey = key;
    _disposition = decision.disposition;
    _receipt = decision.receipt;
    _nativeRequiresHostCancellation = decision.disposition == RCTSkiaInputDispositionNative;
  }
  return self;
}
@end

@interface RCTSkiaInputPublicationRecord : NSObject
@property (nonatomic, strong) RCTSkiaInputReceipt *receipt;
@property (nonatomic) RCTSkiaInputPublication publication;
@property (nonatomic) NSTimeInterval time;
@end
@implementation RCTSkiaInputPublicationRecord
@end

@implementation RCTSkiaFrameInputState {
  uint64_t _ownerEpoch;
  uint64_t _failureEpoch;
  uint64_t _sequence;
  BOOL _detached;
  BOOL _unknown;
  RCTSkiaInputReceipt *_prepared;
  NSMutableArray<RCTSkiaInputReceipt *> *_submitted;
  NSMutableArray<RCTSkiaInputPublicationRecord *> *_history;
  NSMapTable<id, RCTSkiaInputDecision *> *_streams;
}

- (instancetype)initWithOwnerEpoch:(uint64_t)ownerEpoch
{
  RCTSkiaRequireInputMainThread();
  if ((self = [super init])) {
    _ownerEpoch = ownerEpoch;
    _unknown = YES;
    _submitted = [NSMutableArray new];
    _history = [NSMutableArray new];
    _streams = [NSMapTable mapTableWithKeyOptions:NSPointerFunctionsWeakMemory | NSPointerFunctionsObjectPointerPersonality
                                   valueOptions:NSPointerFunctionsStrongMemory];
  }
  return self;
}

- (BOOL)unknown
{
  RCTSkiaRequireInputMainThread();
  return _unknown;
}

- (NSUInteger)historyCount
{
  RCTSkiaRequireInputMainThread();
  return _history.count;
}

- (NSUInteger)submittedCount
{
  RCTSkiaRequireInputMainThread();
  return _submitted.count;
}

- (RCTSkiaInputReceipt *)latestPublishedReceipt
{
  RCTSkiaRequireInputMainThread();
  return _history.lastObject.receipt;
}

- (RCTSkiaInputReceipt *)publishedReceiptAtTime:(NSTimeInterval)time
{
  RCTSkiaRequireInputMainThread();
  if (_unknown || !std::isfinite(time))
    return nil;
  for (RCTSkiaInputPublicationRecord *record in _history.reverseObjectEnumerator) {
    if (record.time <= time)
      return record.receipt;
  }
  return nil;
}

- (RCTSkiaInputPublicationRecord *)recordForReceipt:(RCTSkiaInputReceipt *)receipt
{
  RCTSkiaRequireInputMainThread();
  for (RCTSkiaInputPublicationRecord *record in _history)
    if (record.receipt == receipt)
      return record;
  return nil;
}

- (RCTSkiaInputPublication)publicationForReceipt:(RCTSkiaInputReceipt *)receipt
{
  RCTSkiaRequireInputMainThread();
  if (!receipt)
    return RCTSkiaInputPublicationUnknown;
  if (receipt == _prepared)
    return RCTSkiaInputPublicationPrepared;
  if ([_submitted indexOfObjectIdenticalTo:receipt] != NSNotFound)
    return RCTSkiaInputPublicationMetalPending;
  RCTSkiaInputPublicationRecord *record = [self recordForReceipt:receipt];
  return record ? record.publication : RCTSkiaInputPublicationUnknown;
}

- (NSTimeInterval)publicationTimeForReceipt:(RCTSkiaInputReceipt *)receipt
{
  RCTSkiaRequireInputMainThread();
  return [self recordForReceipt:receipt].time;
}

- (RCTSkiaInputReceipt *)prepareFrame:(id)frame
{
  RCTSkiaRequireInputMainThread();
  if (!frame || _detached)
    return nil;
  _prepared = [[RCTSkiaInputReceipt alloc] initWithFrame:frame
                                                 owner:_ownerEpoch
                                               failure:_failureEpoch
                                              sequence:++_sequence];
  return _prepared;
}

- (BOOL)isCurrentEpoch:(RCTSkiaInputReceipt *)receipt
{
  RCTSkiaRequireInputMainThread();
  return !_detached && receipt && receipt.ownerEpoch == _ownerEpoch && receipt.failureEpoch == _failureEpoch;
}

- (void)publish:(RCTSkiaInputReceipt *)receipt
   publication:(RCTSkiaInputPublication)publication
        atTime:(NSTimeInterval)time
{
  RCTSkiaRequireInputMainThread();
  RCTSkiaInputPublicationRecord *record = [RCTSkiaInputPublicationRecord new];
  record.receipt = receipt;
  record.publication = publication;
  record.time = time;
  [_history addObject:record];
  [_history sortUsingComparator:^NSComparisonResult(RCTSkiaInputPublicationRecord *a, RCTSkiaInputPublicationRecord *b) {
    if (a.time != b.time)
      return a.time < b.time ? NSOrderedAscending : NSOrderedDescending;
    if (a.receipt.sequence == b.receipt.sequence)
      return NSOrderedSame;
    return a.receipt.sequence < b.receipt.sequence ? NSOrderedAscending : NSOrderedDescending;
  }];
  if (_history.count > 8)
    [_history removeObjectAtIndex:0];
  _unknown = NO;
}

- (BOOL)applyCPU:(RCTSkiaInputReceipt *)candidate atTime:(NSTimeInterval)time
{
  RCTSkiaRequireInputMainThread();
  if (![self isCurrentEpoch:candidate] || candidate != _prepared || !std::isfinite(time) || time <= 0)
    return NO;
  _prepared = nil;
  [self publish:candidate publication:RCTSkiaInputPublicationCPUApplied atTime:time];
  return YES;
}

- (BOOL)submitMetal:(RCTSkiaInputReceipt *)candidate
{
  RCTSkiaRequireInputMainThread();
  if (![self isCurrentEpoch:candidate] || candidate != _prepared || _submitted.count >= 8)
    return NO;
  [_submitted addObject:candidate];
  _prepared = nil;
  return YES;
}

- (void)retireMetalSubmissions
{
  RCTSkiaRequireInputMainThread();
  [_submitted removeAllObjects];
}

- (BOOL)presentMetal:(RCTSkiaInputReceipt *)candidate atTime:(NSTimeInterval)time
{
  RCTSkiaRequireInputMainThread();
  if (![self isCurrentEpoch:candidate] || [_submitted indexOfObjectIdenticalTo:candidate] == NSNotFound ||
      !std::isfinite(time) || time <= 0)
    return NO;
  [_submitted removeObjectIdenticalTo:candidate];
  [self publish:candidate publication:RCTSkiaInputPublicationMetalPresented atTime:time];
  return YES;
}

- (NSArray<RCTSkiaInputCancellation *> *)timeoutMetal:(RCTSkiaInputReceipt *)candidate
{
  RCTSkiaRequireInputMainThread();
  if (![self isCurrentEpoch:candidate] || [_submitted indexOfObjectIdenticalTo:candidate] == NSNotFound)
    return @[];
  return [self enterUnknown];
}

- (NSArray<RCTSkiaInputCancellation *> *)enterUnknown
{
  RCTSkiaRequireInputMainThread();
  ++_failureEpoch;
  _unknown = YES;
  _prepared = nil;
  [_submitted removeAllObjects];
  [_history removeAllObjects];
  NSMutableArray<RCTSkiaInputCancellation *> *actions = [NSMutableArray new];
  for (id key in _streams.keyEnumerator.allObjects) {
    RCTSkiaInputDecision *old = [_streams objectForKey:key];
    if (old && !old.consume) {
      // Quarantine owns the original receipt until physical terminal (or dead weak key).
      [_streams setObject:[[RCTSkiaInputDecision alloc] initWithDisposition:RCTSkiaInputDispositionSuppressed
                                                                  receipt:old.receipt]
                   forKey:key];
      [actions addObject:[[RCTSkiaInputCancellation alloc] initWithKey:key decision:old]];
    }
  }
  return actions;
}

- (NSArray<RCTSkiaInputCancellation *> *)changeOwnerEpoch:(uint64_t)ownerEpoch
{
  RCTSkiaRequireInputMainThread();
  if (ownerEpoch == _ownerEpoch)
    return @[];
  _ownerEpoch = ownerEpoch;
  _detached = NO;
  return [self enterUnknown];
}

- (NSArray<RCTSkiaInputCancellation *> *)detach
{
  RCTSkiaRequireInputMainThread();
  _detached = YES;
  return [self enterUnknown];
}

- (RCTSkiaInputDecision *)beginTouch:(id)touchKey
                       disposition:(RCTSkiaInputDisposition)disposition
                   selectedReceipt:(RCTSkiaInputReceipt *)receipt
{
  RCTSkiaRequireInputMainThread();
  if (!touchKey)
    [NSException raise:NSInvalidArgumentException format:@"A stable touch key is required"];
  RCTSkiaInputDecision *existing = [_streams objectForKey:touchKey];
  if (existing)
    return existing;
  BOOL allowed = !_unknown && [self isCurrentEpoch:receipt] && [self recordForReceipt:receipt] != nil;
  RCTSkiaInputDecision *decision = [[RCTSkiaInputDecision alloc]
      initWithDisposition:allowed ? disposition : RCTSkiaInputDispositionSuppressed
                  receipt:allowed ? receipt : nil];
  [_streams setObject:decision forKey:touchKey];
  return decision;
}

- (RCTSkiaInputDecision *)continueTouch:(id)touchKey
{
  RCTSkiaRequireInputMainThread();
  return [_streams objectForKey:touchKey] ?: [[RCTSkiaInputDecision alloc]
                                               initWithDisposition:RCTSkiaInputDispositionSuppressed
                                                           receipt:nil];
}

- (RCTSkiaInputDecision *)terminalTouch:(id)touchKey
{
  RCTSkiaRequireInputMainThread();
  RCTSkiaInputDecision *decision = [self continueTouch:touchKey];
  [_streams removeObjectForKey:touchKey];
  return decision;
}

- (void)recognizerDidReset
{
  RCTSkiaRequireInputMainThread();
  // Intentionally retain all live keys and their quarantine/capture receipts.
}
@end
