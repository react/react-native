/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <XCTest/XCTest.h>
#include <limits>
#import "../../Fabric/Surface/RCTSkiaFrameInputState.h"

// Pure protocol tests with NSObject identities, NOT native UIKit cancellation/UI acceptance.
@interface RCTSkiaFrameInputStateTests : XCTestCase
@end

@implementation RCTSkiaFrameInputStateTests

- (RCTSkiaInputReceipt *)applyFrame:(RCTSkiaFrameInputState *)state
{
  RCTSkiaInputReceipt *receipt = [state prepareFrame:[NSObject new]];
  XCTAssertTrue([state applyCPU:receipt atTime:receipt.sequence]);
  return receipt;
}

- (void)testReplacingDisplayLayersRetiresOldMetalFeedback
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *gpu = [state prepareFrame:@1];
  XCTAssertTrue([state submitMetal:gpu]);
  RCTSkiaInputReceipt *cpu = [state prepareFrame:@2];
  [state retireMetalSubmissions];
  XCTAssertTrue([state applyCPU:cpu atTime:1]);
  XCTAssertFalse([state presentMetal:gpu atTime:2]);
  [state timeoutMetal:gpu];
  XCTAssertFalse(state.unknown);
  XCTAssertEqual(state.latestPublishedReceipt, cpu);
}

- (void)testNilIsNotAnUnknownTransitionAndUnknownDownIsConsumed
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  XCTAssertTrue(state.unknown);
  NSObject *first = [NSObject new];
  XCTAssertTrue([state beginTouch:first disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt].consume);
  XCTAssertNil([state prepareFrame:nil]);
  XCTAssertTrue(state.unknown);
  [self applyFrame:state];
  XCTAssertNil([state prepareFrame:nil]);
  XCTAssertFalse(state.unknown);
  XCTAssertEqual([state publicationForReceipt:state.latestPublishedReceipt], RCTSkiaInputPublicationCPUApplied);
  XCTAssertTrue([state continueTouch:first].consume);
}

- (void)testPendingReceiptCannotAuthorizeWhilePublishedReceiptCan
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *cpu = [self applyFrame:state];
  NSObject *captured = [NSObject new];
  [state beginTouch:captured disposition:RCTSkiaInputDispositionVirtual selectedReceipt:state.latestPublishedReceipt];
  RCTSkiaInputReceipt *metal = [state prepareFrame:[NSObject new]];
  XCTAssertFalse([state presentMetal:metal atTime:metal.sequence]);
  XCTAssertTrue([state submitMetal:metal]);
  XCTAssertEqual([state publicationForReceipt:metal], RCTSkiaInputPublicationMetalPending);
  XCTAssertFalse([state beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:cpu].consume);
  NSObject *pending = [NSObject new];
  XCTAssertTrue([state beginTouch:pending disposition:RCTSkiaInputDispositionRN selectedReceipt:metal].consume);
  XCTAssertEqual([state continueTouch:captured].receipt, cpu);
  XCTAssertTrue([state presentMetal:metal atTime:metal.sequence]);
  XCTAssertEqual([state publicationForReceipt:metal], RCTSkiaInputPublicationMetalPresented);
  XCTAssertTrue([state continueTouch:pending].consume);
  XCTAssertEqual([state beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:state.latestPublishedReceipt].receipt, metal);
}

- (void)testFailureRecoveryDoesNotReviveOldMoveOrEnd
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *receipt = [self applyFrame:state];
  NSObject *key = [NSObject new];
  [state beginTouch:key disposition:RCTSkiaInputDispositionVirtual selectedReceipt:state.latestPublishedReceipt];
  NSArray<RCTSkiaInputCancellation *> *actions = [state enterUnknown];
  XCTAssertEqual(actions.count, 1u);
  XCTAssertEqual(actions.firstObject.receipt, receipt);
  XCTAssertTrue(state.unknown);
  XCTAssertTrue([state continueTouch:key].consume); // already quarantined before adapter executes action
  XCTAssertEqual([state enterUnknown].count, 0u);
  [self applyFrame:state];
  XCTAssertTrue([state beginTouch:key disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt].consume);
  XCTAssertTrue([state continueTouch:key].consume);
  XCTAssertTrue([state terminalTouch:key].consume);
  XCTAssertFalse([state beginTouch:key disposition:RCTSkiaInputDispositionVirtual selectedReceipt:state.latestPublishedReceipt].consume);
}

- (void)testEveryPointerIsGatedAndCancelRequestsAreOncePerStream
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  [self applyFrame:state];
  NSArray *keys = @[[NSObject new], [NSObject new], [NSObject new]];
  [state beginTouch:keys[0] disposition:RCTSkiaInputDispositionVirtual selectedReceipt:state.latestPublishedReceipt];
  [state beginTouch:keys[1] disposition:RCTSkiaInputDispositionRN selectedReceipt:state.latestPublishedReceipt];
  [state beginTouch:keys[2] disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt];
  NSArray<RCTSkiaInputCancellation *> *actions = [state enterUnknown];
  XCTAssertEqual(actions.count, 3u);
  NSUInteger nativeRequests = 0;
  for (RCTSkiaInputCancellation *action in actions) {
    XCTAssertTrue([state continueTouch:action.touchKey].consume);
    nativeRequests += action.nativeRequiresHostCancellation ? 1 : 0;
  }
  XCTAssertEqual(nativeRequests, 1u); // request only: no UIKit operation has occurred
  NSObject *secondFinger = [NSObject new];
  XCTAssertTrue([state beginTouch:secondFinger disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt].consume);
  XCTAssertEqual([state enterUnknown].count, 0u);
  [self applyFrame:state];
  for (id key in keys)
    XCTAssertTrue([state terminalTouch:key].consume);
  XCTAssertTrue([state terminalTouch:secondFinger].consume);
}

- (void)testRecognizerResetDoesNotForgetQuarantineOrCapturedReceipt
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *receipt = [self applyFrame:state];
  NSObject *key = [NSObject new];
  [state beginTouch:key disposition:RCTSkiaInputDispositionRN selectedReceipt:state.latestPublishedReceipt];
  [state enterUnknown];
  [state recognizerDidReset];
  [self applyFrame:state];
  XCTAssertTrue([state continueTouch:key].consume);
  XCTAssertEqual([state continueTouch:key].receipt, receipt);
  XCTAssertEqual([state terminalTouch:key].receipt, receipt);
  XCTAssertNil([state continueTouch:key].receipt);
}

- (void)testTimeoutInvalidatesLatePresentationAndCancelsExistingCapture
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  [self applyFrame:state];
  NSObject *key = [NSObject new];
  [state beginTouch:key disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt];
  RCTSkiaInputReceipt *metal = [state prepareFrame:[NSObject new]];
  XCTAssertTrue([state submitMetal:metal]);
  XCTAssertEqual([state timeoutMetal:metal].count, 1u);
  XCTAssertTrue(state.unknown);
  XCTAssertFalse([state presentMetal:metal atTime:metal.sequence]);
  XCTAssertEqual([state timeoutMetal:metal].count, 0u);
  [self applyFrame:state];
  XCTAssertFalse([state presentMetal:metal atTime:metal.sequence]);
  XCTAssertTrue([state continueTouch:key].consume);
}

- (void)testOwnerChangeAndDetachRejectOldCallbacksAndKeepOldStreamsSuppressed
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  [self applyFrame:state];
  NSObject *key = [NSObject new];
  [state beginTouch:key disposition:RCTSkiaInputDispositionRN selectedReceipt:state.latestPublishedReceipt];
  RCTSkiaInputReceipt *old = [state prepareFrame:[NSObject new]];
  [state submitMetal:old];
  XCTAssertEqual([state changeOwnerEpoch:2].count, 1u);
  RCTSkiaInputReceipt *current = [self applyFrame:state];
  XCTAssertEqual(current.ownerEpoch, 2u);
  XCTAssertGreaterThan(current.failureEpoch, old.failureEpoch);
  XCTAssertFalse([state presentMetal:old atTime:old.sequence]);
  XCTAssertFalse([state applyCPU:old atTime:old.sequence]);
  XCTAssertTrue([state continueTouch:key].consume);
  [state detach];
  XCTAssertNil([state prepareFrame:[NSObject new]]);
  XCTAssertFalse([state applyCPU:current atTime:current.sequence]);
  [state changeOwnerEpoch:2]; // same owner does not implicitly reattach
  XCTAssertNil([state prepareFrame:[NSObject new]]);
  [state changeOwnerEpoch:3];
  [self applyFrame:state];
  XCTAssertTrue([state continueTouch:key].consume);
}

- (void)testDuplicateBeginAndHistoryEvictionNeverRebindCapture
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *first = [self applyFrame:state];
  NSObject *key = [NSObject new];
  [state beginTouch:key disposition:RCTSkiaInputDispositionVirtual selectedReceipt:state.latestPublishedReceipt];
  for (NSUInteger i = 0; i < 20; ++i)
    [self applyFrame:state];
  XCTAssertEqual(state.historyCount, 8u);
  RCTSkiaInputDecision *duplicate = [state beginTouch:key disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt];
  XCTAssertEqual(duplicate.receipt, first);
  XCTAssertEqual(duplicate.disposition, RCTSkiaInputDispositionVirtual);
  XCTAssertEqual([state continueTouch:key].receipt, first);
  XCTAssertEqual([state terminalTouch:key].receipt, first);
  XCTAssertNil([state continueTouch:key].receipt);
}

- (void)testReceiptStrongLifetimeUntilTerminalDespiteEvictionAndFailure
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  NSObject *key = [NSObject new];
  __weak NSObject *weakFrame;
  @autoreleasepool {
    NSObject *frame = [NSObject new];
    weakFrame = frame;
    RCTSkiaInputReceipt *receipt = [state prepareFrame:frame];
    [state applyCPU:receipt atTime:receipt.sequence];
    [state beginTouch:key disposition:RCTSkiaInputDispositionNative selectedReceipt:state.latestPublishedReceipt];
    for (NSUInteger i = 0; i < 9; ++i)
      [self applyFrame:state];
    [state enterUnknown];
  }
  XCTAssertNotNil(weakFrame);
  @autoreleasepool {
    [state terminalTouch:key];
  }
  XCTAssertNil(weakFrame);
}

- (void)testPreparedSupersessionDoesNotInvalidateSubmittedReceipt
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *a = [state prepareFrame:[NSObject new]];
  XCTAssertTrue([state submitMetal:a]);
  RCTSkiaInputReceipt *b = [state prepareFrame:[NSObject new]];
  RCTSkiaInputReceipt *c = [state prepareFrame:[NSObject new]];
  XCTAssertFalse([state submitMetal:b]);
  XCTAssertFalse([state presentMetal:c atTime:1]);
  XCTAssertTrue([state presentMetal:a atTime:1]);
  RCTSkiaFrameInputState *other = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  XCTAssertFalse([other applyCPU:c atTime:2]);
  [self applyFrame:other];
  XCTAssertTrue([other beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:a].consume);
  XCTAssertTrue([state submitMetal:c]);
  XCTAssertTrue([state presentMetal:c atTime:2]);
  XCTAssertFalse([state presentMetal:c atTime:2]);
  XCTAssertEqual([state timeoutMetal:a].count, 0u);
}

- (void)testContinuousPipelineKeepsRealPresentationEvidence
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *a = [state prepareFrame:[NSObject new]];
  [state submitMetal:a];
  RCTSkiaInputReceipt *b = [state prepareFrame:[NSObject new]];
  [state submitMetal:b];
  XCTAssertTrue(state.unknown);
  XCTAssertTrue([state presentMetal:a atTime:10]);
  XCTAssertFalse(state.unknown);
  RCTSkiaInputReceipt *c = [state prepareFrame:[NSObject new]];
  [state submitMetal:c];
  XCTAssertTrue([state presentMetal:b atTime:20]);
  NSObject *key = [NSObject new];
  RCTSkiaInputDecision *decision = [state beginTouch:key disposition:RCTSkiaInputDispositionNative selectedReceipt:a];
  XCTAssertFalse(decision.consume);
  XCTAssertEqual(decision.receipt, a); // caller selection, not latest b
  XCTAssertTrue([state beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:c].consume);
  XCTAssertTrue([state beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:nil].consume);
  XCTAssertTrue([state presentMetal:c atTime:30]);
  XCTAssertEqual([state continueTouch:key].receipt, a);
}

- (void)testOutOfOrderCallbacksAndEqualTimesNeverRegressLatestEvidence
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *a = [state prepareFrame:[NSObject new]];
  [state submitMetal:a];
  RCTSkiaInputReceipt *b = [state prepareFrame:[NSObject new]];
  [state submitMetal:b];
  XCTAssertTrue([state presentMetal:b atTime:20]);
  XCTAssertTrue([state presentMetal:a atTime:10]);
  XCTAssertEqual(state.latestPublishedReceipt, b);
  XCTAssertEqual([state publicationTimeForReceipt:a], 10);
  RCTSkiaInputReceipt *c = [state prepareFrame:[NSObject new]];
  [state submitMetal:c];
  RCTSkiaInputReceipt *d = [state prepareFrame:[NSObject new]];
  [state submitMetal:d];
  XCTAssertTrue([state presentMetal:d atTime:30]);
  XCTAssertTrue([state presentMetal:c atTime:30]);
  XCTAssertEqual(state.latestPublishedReceipt, d);
  XCTAssertNil([state publishedReceiptAtTime:9]);
  XCTAssertEqual([state publishedReceiptAtTime:10], a);
  XCTAssertEqual([state publishedReceiptAtTime:29], b);
  XCTAssertEqual([state publishedReceiptAtTime:30], d);
  [state enterUnknown];
  XCTAssertNil([state publishedReceiptAtTime:30]);
}

- (void)testSubmittedCapacityNeverSilentlyEvictsInFlightReceipts
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  NSMutableArray<RCTSkiaInputReceipt *> *submitted = [NSMutableArray new];
  for (NSUInteger i = 0; i < 8; ++i) {
    RCTSkiaInputReceipt *receipt = [state prepareFrame:[NSObject new]];
    [submitted addObject:receipt];
    XCTAssertTrue([state submitMetal:receipt]);
  }
  RCTSkiaInputReceipt *ninth = [state prepareFrame:[NSObject new]];
  XCTAssertFalse([state submitMetal:ninth]);
  XCTAssertEqual(state.submittedCount, 8u);
  XCTAssertEqual([state publicationForReceipt:ninth], RCTSkiaInputPublicationPrepared);
  XCTAssertTrue([state presentMetal:submitted[0] atTime:1]);
  XCTAssertTrue([state submitMetal:ninth]);
  for (NSUInteger i = 1; i < 8; ++i)
    XCTAssertTrue([state presentMetal:submitted[i] atTime:i + 1]);
  XCTAssertTrue([state presentMetal:ninth atTime:9]);
  XCTAssertEqual(state.submittedCount, 0u);
  XCTAssertEqual(state.historyCount, 8u);
  XCTAssertTrue([state beginTouch:[NSObject new] disposition:RCTSkiaInputDispositionRN selectedReceipt:submitted[0]].consume);
}

- (void)testInvalidTimesAndSimulatorCompletionDoNotPublish
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  RCTSkiaInputReceipt *a = [state prepareFrame:[NSObject new]];
  XCTAssertFalse([state applyCPU:a atTime:0]);
  XCTAssertFalse([state applyCPU:a atTime:std::numeric_limits<double>::quiet_NaN()]);
  XCTAssertTrue([state submitMetal:a]);
  XCTAssertFalse([state presentMetal:a atTime:0]);
  XCTAssertFalse([state presentMetal:a atTime:-1]);
  XCTAssertFalse([state presentMetal:a atTime:std::numeric_limits<double>::infinity()]);
  XCTAssertFalse([state presentMetal:a atTime:std::numeric_limits<double>::quiet_NaN()]);
  XCTAssertTrue(state.unknown);
  XCTAssertEqual([state publicationForReceipt:a], RCTSkiaInputPublicationMetalPending);
  XCTAssertEqual(state.submittedCount, 1u);
  XCTAssertTrue([state presentMetal:a atTime:1]);
}

- (void)testOffMainReadsAndWritesAreRejectedBeforeMutation
{
  RCTSkiaFrameInputState *state = [[RCTSkiaFrameInputState alloc] initWithOwnerEpoch:1];
  [self applyFrame:state];
  XCTestExpectation *done = [self expectationWithDescription:@"off-main rejection"];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
    XCTAssertThrowsSpecificNamed([state enterUnknown], NSException, NSInternalInconsistencyException);
    XCTAssertThrowsSpecificNamed([state unknown], NSException, NSInternalInconsistencyException);
    [done fulfill];
  });
  [self waitForExpectations:@[done] timeout:5];
  XCTAssertFalse(state.unknown);
  XCTAssertEqual([state publicationForReceipt:state.latestPublishedReceipt], RCTSkiaInputPublicationCPUApplied);
}
@end
