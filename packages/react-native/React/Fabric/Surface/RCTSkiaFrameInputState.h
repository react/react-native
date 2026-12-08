/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, RCTSkiaInputPublication) {
  RCTSkiaInputPublicationUnknown,
  RCTSkiaInputPublicationPrepared,
  RCTSkiaInputPublicationCPUApplied,
  RCTSkiaInputPublicationMetalPending,
  RCTSkiaInputPublicationMetalPresented,
};

typedef NS_ENUM(NSUInteger, RCTSkiaInputDisposition) {
  RCTSkiaInputDispositionVirtual,
  RCTSkiaInputDispositionRN,
  RCTSkiaInputDispositionNative,
  RCTSkiaInputDispositionSuppressed,
};

// Immutable publication identity. The opaque frame may itself own a C++ hit-frame handle.
@interface RCTSkiaInputReceipt : NSObject
@property (nonatomic, strong, readonly) id frame;
@property (nonatomic, readonly) uint64_t ownerEpoch;
@property (nonatomic, readonly) uint64_t failureEpoch;
@property (nonatomic, readonly) uint64_t sequence;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface RCTSkiaInputDecision : NSObject
// YES means swallow; never interpret a missing receipt as ordinary/native fallback.
@property (nonatomic, readonly) BOOL consume;
@property (nonatomic, readonly) RCTSkiaInputDisposition disposition;
@property (nonatomic, strong, readonly, nullable) RCTSkiaInputReceipt *receipt;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface RCTSkiaInputCancellation : NSObject
@property (nonatomic, strong, readonly) id touchKey;
@property (nonatomic, readonly) RCTSkiaInputDisposition disposition;
@property (nonatomic, strong, readonly, nullable) RCTSkiaInputReceipt *receipt;
// A request for an unimplemented host operation, NOT evidence that UIKit was cancelled.
@property (nonatomic, readonly) BOOL nativeRequiresHostCancellation;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

// Pure, main-thread-only protocol. No UIKit delivery, recognizers, timers or host hooks.
// Callers supply stable live touch identities, actual terminal notifications and owner epochs.
@interface RCTSkiaFrameInputState : NSObject
- (instancetype)initWithOwnerEpoch:(uint64_t)ownerEpoch NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@property (nonatomic, readonly) BOOL unknown;
@property (nonatomic, readonly) NSUInteger historyCount;
@property (nonatomic, readonly) NSUInteger submittedCount;
// Evidence only, never an implicit input selection. CPU Applied is NOT Metal Presented.
@property (nonatomic, strong, readonly, nullable) RCTSkiaInputReceipt *latestPublishedReceipt;
// Newest publication at or before the event time. The host must still check native geometry.
- (nullable RCTSkiaInputReceipt *)publishedReceiptAtTime:(NSTimeInterval)time;
- (RCTSkiaInputPublication)publicationForReceipt:(RCTSkiaInputReceipt *)receipt;
- (NSTimeInterval)publicationTimeForReceipt:(RCTSkiaInputReceipt *)receipt;
// One prepared candidate, eight submitted slots, eight published history slots.
// New prepare supersedes only unsubmitted preparation. Captures retain their own receipts.
// nil is rejected without changing the gate; use enterUnknown for an explicit failure.
- (nullable RCTSkiaInputReceipt *)prepareFrame:(nullable id)frame;
// Caller supplies finite positive times in one monotonic domain. Completion time 0 is not presentation.
- (BOOL)applyCPU:(RCTSkiaInputReceipt *)candidate atTime:(NSTimeInterval)time;
// Capacity exhaustion returns NO without discarding any submitted receipt or the prepared candidate.
- (BOOL)submitMetal:(RCTSkiaInputReceipt *)candidate;
// Called after replacing all display layers with a complete CPU frame.
- (void)retireMetalSubmissions;
- (BOOL)presentMetal:(RCTSkiaInputReceipt *)candidate atTime:(NSTimeInterval)time;
- (NSArray<RCTSkiaInputCancellation *> *)timeoutMetal:(RCTSkiaInputReceipt *)candidate;
// Gate/quarantine are updated before any cancellation requests are returned.
- (NSArray<RCTSkiaInputCancellation *> *)enterUnknown;
// A different owner epoch invalidates publication and reattaches after detach;
// an unchanged epoch is a no-op. Caller changes it whenever sameFrameScene changes.
- (NSArray<RCTSkiaInputCancellation *> *)changeOwnerEpoch:(uint64_t)ownerEpoch;
- (NSArray<RCTSkiaInputCancellation *> *)detach;
// Caller selects history by event time AND native coherence policy. nil/pending/evicted/foreign
// receipts are consumed, never replaced by latest. Foundation does not certify native coherence.
- (RCTSkiaInputDecision *)beginTouch:(id)touchKey
                       disposition:(RCTSkiaInputDisposition)disposition
                   selectedReceipt:(nullable RCTSkiaInputReceipt *)receipt;
- (RCTSkiaInputDecision *)continueTouch:(id)touchKey;
// Returns the old stream's decision, then releases its capture. Does not synthesize an End.
- (RCTSkiaInputDecision *)terminalTouch:(id)touchKey;
// A recognizer lifecycle callback is NOT a physical touch terminal.
- (void)recognizerDidReset;
@end

NS_ASSUME_NONNULL_END
