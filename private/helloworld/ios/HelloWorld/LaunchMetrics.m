/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// Records how long the app takes to show its first frame and its React content.
//
// It does nothing unless the app is launched with the `-LaunchMetrics YES` argument.
// `yarn measure-launch ios` launches the app with it and reads the results. See
// `scripts/measure-launch.md` for what each value means.

#import <UIKit/UIKit.h>
#import <os/lock.h>
#import <sys/sysctl.h>
#import <sys/time.h>
#import <sys/utsname.h>

static NSString *const kEnabledKey = @"LaunchMetrics";
static NSString *const kRunIdKey = @"LaunchMetricsRunId";
static NSString *const kDurationKey = @"LaunchMetricsDurationMs";
// Comma-separated notification names. Each one is recorded as a mark, with the same name.
static NSString *const kExtraMarksKey = @"LaunchMetricsMarks";
static NSString *const kResultsFileName = @"LaunchMetrics.jsonl";
static NSString *const kLogPrefix = @"LaunchMetrics: ";
static const double kDefaultDurationMs = 3000;
// Core Animation commits the frame in a main run loop observer with this order.
// The probe runs right after it, so it sees what that commit put on screen.
static const CFIndex kCoreAnimationCommitOrder = 2000000;
static const NSUInteger kMaxEvents = 200;

static double sProcessStartMs;
static os_unfair_lock sMarksLock = OS_UNFAIR_LOCK_INIT;
static NSMutableDictionary<NSString *, NSNumber *> *sMarks; // Protected by `sMarksLock`.

// Main thread only.
static CFRunLoopObserverRef sObserver;
static Class sRootComponentViewClass;
static __weak UIView *sRootComponentView;
static NSMutableArray<NSArray<NSNumber *> *> *sEvents;
static NSInteger sLastWindowViews = -1;
static NSInteger sLastContentViews = -1;
static uint64_t sLastContentLayout = 0;
static double sFirstFrameMs = -1;
static NSInteger sFirstFrameContentViews = 0;
static double sFirstContentFrameMs = -1;
static double sContentStableMs = -1;
// Passive UIUpdateLinks (iOS 18 and later), one for each window scene.
static NSMutableArray *sUpdateLinks;

// What committed the frame.
typedef NS_ENUM(NSInteger, LMCommitSource) {
  // Core Animation's run loop observer, which commits changes made outside a UI update.
  LMCommitSourceRunLoop = 0,
  // A UIKit UI update (iOS 18 and later).
  LMCommitSourceUIUpdate = 1,
};

static double LMWallClockMs(void)
{
  struct timeval now;
  gettimeofday(&now, NULL);
  return (double)now.tv_sec * 1000 + (double)now.tv_usec / 1000;
}

static double LMProcessStartMs(void)
{
  struct kinfo_proc info;
  size_t size = sizeof(info);
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
  if (sysctl(mib, 4, &info, &size, NULL, 0) != 0) {
    return LMWallClockMs();
  }
  return (double)info.kp_proc.p_starttime.tv_sec * 1000 + (double)info.kp_proc.p_starttime.tv_usec / 1000;
}

static double LMMsSinceProcessStart(void)
{
  return LMWallClockMs() - sProcessStartMs;
}

static NSNumber *LMRoundedMs(double ms)
{
  return @(round(ms * 10) / 10);
}

static void LMMark(NSString *name)
{
  double ms = LMMsSinceProcessStart();
  os_unfair_lock_lock(&sMarksLock);
  if (sMarks[name] == nil) {
    sMarks[name] = LMRoundedMs(ms);
  }
  os_unfair_lock_unlock(&sMarksLock);
}

static BOOL LMIsVisible(UIView *view)
{
  return !view.hidden && view.alpha > 0.01;
}

static NSInteger LMCountVisibleViews(UIView *view)
{
  NSInteger count = 1;
  for (UIView *subview in view.subviews) {
    if (LMIsVisible(subview)) {
      count += LMCountVisibleViews(subview);
    }
  }
  return count;
}

static uint64_t LMHash(uint64_t hash, uint64_t value)
{
  // FNV-1a, one 64-bit value at a time.
  return (hash ^ value) * 1099511628211ULL;
}

// Counts `view` and its visible descendants that are inside `screen` (window coordinates), and
// hashes their classes and frames into `layout`. Views outside the screen, such as list cells
// below the fold, do not count. `origin` is the position of `view`'s frame origin in window
// coordinates. Transforms are ignored.
static NSInteger LMCountOnScreenViews(UIView *view, CGPoint origin, CGRect screen, uint64_t *layout)
{
  CGRect frame = {origin, view.bounds.size};
  BOOL onScreen = CGRectIsEmpty(frame) ? CGRectContainsPoint(screen, origin) : CGRectIntersectsRect(frame, screen);
  NSInteger count = 0;
  if (onScreen) {
    count = 1;
    *layout = LMHash(*layout, (uint64_t)(uintptr_t)view.class);
    *layout = LMHash(*layout, (uint64_t)llround(frame.origin.x * 2));
    *layout = LMHash(*layout, (uint64_t)llround(frame.origin.y * 2));
    *layout = LMHash(*layout, (uint64_t)llround(frame.size.width * 2));
    *layout = LMHash(*layout, (uint64_t)llround(frame.size.height * 2));
  }
  CGPoint contentOrigin = CGPointMake(origin.x - view.bounds.origin.x, origin.y - view.bounds.origin.y);
  for (UIView *subview in view.subviews) {
    if (LMIsVisible(subview)) {
      CGPoint subviewOrigin = CGPointMake(
          contentOrigin.x + subview.center.x - subview.bounds.size.width * subview.layer.anchorPoint.x,
          contentOrigin.y + subview.center.y - subview.bounds.size.height * subview.layer.anchorPoint.y);
      count += LMCountOnScreenViews(subview, subviewOrigin, screen, layout);
    }
  }
  return count;
}

static UIView *_Nullable LMFindRootComponentView(UIView *view)
{
  if ([view isKindOfClass:sRootComponentViewClass]) {
    return view;
  }
  for (UIView *subview in view.subviews) {
    UIView *found = LMFindRootComponentView(subview);
    if (found != nil) {
      return found;
    }
  }
  return nil;
}

static NSArray<UIWindow *> *LMVisibleWindows(void)
{
  NSMutableArray<UIWindow *> *windows = [NSMutableArray new];
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:[UIWindowScene class]]) {
      continue;
    }
    for (UIWindow *window in ((UIWindowScene *)scene).windows) {
      if (LMIsVisible(window)) {
        [windows addObject:window];
      }
    }
  }
  return windows;
}

// Runs on the main thread after each Core Animation commit: after Core Animation's run loop
// observer, and after the commit of each UIKit UI update.
static void LMRecordFrame(LMCommitSource source)
{
  NSArray<UIWindow *> *windows = LMVisibleWindows();
  NSInteger windowViews = 0;
  for (UIWindow *window in windows) {
    windowViews += LMCountVisibleViews(window);
  }
  if (windowViews == 0) {
    return;
  }

  UIView *rootComponentView = sRootComponentView;
  if (rootComponentView == nil && sRootComponentViewClass != nil) {
    for (UIWindow *window in windows) {
      rootComponentView = LMFindRootComponentView(window);
      if (rootComponentView != nil) {
        sRootComponentView = rootComponentView;
        break;
      }
    }
  }
  NSInteger contentViews = 0;
  uint64_t contentLayout = 14695981039346656037ULL;
  UIWindow *rootWindow = rootComponentView.window;
  if (rootComponentView != nil && rootWindow != nil) {
    CGPoint origin = [rootComponentView convertPoint:CGPointZero toView:rootWindow];
    // The root view itself is not content.
    contentViews = LMCountOnScreenViews(rootComponentView, origin, rootWindow.bounds, &contentLayout) - 1;
  }

  BOOL contentChanged = contentViews > 0 && contentLayout != sLastContentLayout;
  if (windowViews == sLastWindowViews && contentViews == sLastContentViews && !contentChanged) {
    return;
  }
  sLastWindowViews = windowViews;
  sLastContentViews = contentViews;
  sLastContentLayout = contentLayout;

  double ms = LMMsSinceProcessStart();
  if (sFirstFrameMs < 0) {
    sFirstFrameMs = ms;
    sFirstFrameContentViews = contentViews;
  }
  if (sFirstContentFrameMs < 0 && contentViews > 0) {
    sFirstContentFrameMs = ms;
  }
  if (contentChanged) {
    sContentStableMs = ms;
  }
  if (sEvents.count < kMaxEvents) {
    [sEvents addObject:@[ LMRoundedMs(ms), @(windowViews), @(contentViews), @(contentChanged), @(source) ]];
  }
}

static void LMObserveUpdates(UIWindowScene *scene)
{
  if (@available(iOS 18.0, *)) {
    UIUpdateLink *link = [UIUpdateLink updateLinkForWindowScene:scene];
    [link addActionToPhase:UIUpdateActionPhase.afterCATransactionCommit
                   handler:^(__unused UIUpdateLink *updateLink, __unused UIUpdateInfo *info) {
                     LMRecordFrame(LMCommitSourceUIUpdate);
                   }];
    link.enabled = YES;
    [sUpdateLinks addObject:link];
  }
}

static NSString *LMDeviceModel(void)
{
  NSString *simulatorModel = NSProcessInfo.processInfo.environment[@"SIMULATOR_MODEL_IDENTIFIER"];
  if (simulatorModel != nil) {
    return simulatorModel;
  }
  struct utsname systemInfo;
  uname(&systemInfo);
  return [NSString stringWithUTF8String:systemInfo.machine];
}

static id LMNullable(double ms)
{
  return ms >= 0 ? LMRoundedMs(ms) : [NSNull null];
}

static void LMFinish(void)
{
  if (sObserver != NULL) {
    CFRunLoopRemoveObserver(CFRunLoopGetMain(), sObserver, kCFRunLoopCommonModes);
    CFRelease(sObserver);
    sObserver = NULL;
  }
  for (id link in sUpdateLinks) {
    if (@available(iOS 18.0, *)) {
      ((UIUpdateLink *)link).enabled = NO;
    }
  }

  os_unfair_lock_lock(&sMarksLock);
  NSDictionary<NSString *, NSNumber *> *marks = [sMarks copy];
  os_unfair_lock_unlock(&sMarksLock);

  NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
  NSDictionary *result = @{
    @"runId" : [defaults stringForKey:kRunIdKey] ?: [NSNull null],
    @"processStartEpochMs" : @(sProcessStartMs),
#if DEBUG
    @"configuration" : @"Debug",
#else
    @"configuration" : @"Release",
#endif
    @"device" : LMDeviceModel(),
    @"systemVersion" : UIDevice.currentDevice.systemVersion,
    @"firstFrameMs" : LMNullable(sFirstFrameMs),
    @"firstContentFrameMs" : LMNullable(sFirstContentFrameMs),
    @"contentStableMs" : LMNullable(sContentStableMs),
    @"contentInFirstFrame" : @(sFirstFrameMs >= 0 && sFirstFrameContentViews > 0),
    @"firstFrameContentViews" : @(sFirstFrameContentViews),
    @"finalContentViews" : @(MAX(sLastContentViews, 0)),
    @"marks" : marks,
    @"events" : sEvents,
  };

  NSData *json = [NSJSONSerialization dataWithJSONObject:result options:0 error:nil];
  if (json == nil) {
    return;
  }
  NSString *line = [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding];
  NSLog(@"%@%@", kLogPrefix, line);

  NSURL *documents =
      [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask].firstObject;
  NSString *path = [documents URLByAppendingPathComponent:kResultsFileName].path;
  if (![NSFileManager.defaultManager fileExistsAtPath:path]) {
    [NSFileManager.defaultManager createFileAtPath:path contents:nil attributes:nil];
  }
  NSFileHandle *file = [NSFileHandle fileHandleForWritingAtPath:path];
  [file seekToEndOfFile];
  [file writeData:[[line stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding]];
  [file closeFile];
}

static void LMObserveMark(NSNotificationName name, NSString *mark)
{
  [NSNotificationCenter.defaultCenter addObserverForName:name
                                                  object:nil
                                                   queue:nil
                                              usingBlock:^(__unused NSNotification *notification) {
                                                LMMark(mark);
                                              }];
}

// Runs before `main()`, after the app's libraries are loaded. The Swift app delegate does not
// need to call it.
__attribute__((constructor)) static void LMInstallIfEnabled(void)
{
  NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
  if (![defaults boolForKey:kEnabledKey]) {
    return;
  }

  sProcessStartMs = LMProcessStartMs();
  sMarks = [NSMutableDictionary new];
  sEvents = [NSMutableArray new];
  sRootComponentViewClass = NSClassFromString(@"RCTRootComponentView");
  LMMark(@"start");

  LMObserveMark(UIApplicationDidFinishLaunchingNotification, @"didFinishLaunching");
  sUpdateLinks = [NSMutableArray new];
  [NSNotificationCenter.defaultCenter addObserverForName:UISceneWillConnectNotification
                                                  object:nil
                                                   queue:nil
                                              usingBlock:^(NSNotification *notification) {
                                                LMMark(@"sceneWillConnect");
                                                if ([notification.object isKindOfClass:[UIWindowScene class]]) {
                                                  LMObserveUpdates(notification.object);
                                                }
                                              }];
  // Posted on the JavaScript thread right after the bundle has run.
  LMObserveMark(@"RCTInstanceDidLoadBundle", @"bundleLoaded");
  // Posted on the main queue after the first React views are mounted.
  LMObserveMark(@"RCTContentDidAppearNotification", @"contentDidAppear");
  for (NSString *name in [[defaults stringForKey:kExtraMarksKey] componentsSeparatedByString:@","]) {
    if (name.length > 0) {
      LMObserveMark(name, name);
    }
  }

  sObserver = CFRunLoopObserverCreateWithHandler(
      kCFAllocatorDefault,
      kCFRunLoopBeforeWaiting | kCFRunLoopExit,
      true,
      kCoreAnimationCommitOrder + 1,
      ^(__unused CFRunLoopObserverRef observer, __unused CFRunLoopActivity activity) {
        LMRecordFrame(LMCommitSourceRunLoop);
      });
  CFRunLoopAddObserver(CFRunLoopGetMain(), sObserver, kCFRunLoopCommonModes);

  double durationMs = [defaults doubleForKey:kDurationKey];
  if (durationMs <= 0) {
    durationMs = kDefaultDurationMs;
  }
  double delayMs = MAX(durationMs - LMMsSinceProcessStart(), 0);
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(delayMs * NSEC_PER_MSEC)), dispatch_get_main_queue(), ^{
    LMFinish();
  });
}
