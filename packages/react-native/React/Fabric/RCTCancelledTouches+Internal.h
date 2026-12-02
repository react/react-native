/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#import <UIKit/UIKit.h>

#import <cstddef>
#import <unordered_set>

namespace facebook::react {

/*
 * The touches that a touch or pointer handler cancelled for JavaScript and that have not ended.
 * UIKit keeps reporting them. The handler passes the touches of each event through this class,
 * which returns the ones to report to JavaScript.
 */
class RCTCancelledTouches {
 public:
  /*
   * Remembers `touches`, which began inside `view`, as cancelled.
   */
  void add(NSSet<UITouch *> *touches, UIView *view)
  {
    for (UITouch *touch in touches) {
      touches_.insert(touch);
    }
    view_ = view;
  }

  /*
   * Returns the touches of a `touchesBegan:` to report. A touch that begins inside the view whose
   * touches were cancelled last, while a remembered touch is still down, is part of the gesture
   * that the view took: it is remembered too and not returned.
   */
  NSSet<UITouch *> *touchesToReportBegan(NSSet<UITouch *> *touches)
  {
    UIView *view = view_;
    if (touches_.empty() || view == nil) {
      return touches;
    }

    NSMutableSet<UITouch *> *remainingTouches = [NSMutableSet setWithCapacity:touches.count];
    for (UITouch *touch in touches) {
      if ([touch.view isDescendantOfView:view]) {
        touches_.insert(touch);
      } else {
        [remainingTouches addObject:touch];
      }
    }
    return remainingTouches;
  }

  /*
   * Returns the touches of a `touchesMoved:` to report: those that are not remembered.
   */
  NSSet<UITouch *> *touchesToReportMoved(NSSet<UITouch *> *touches)
  {
    return touchesNotCancelled(touches, false);
  }

  /*
   * Returns the touches of a `touchesEnded:` or a `touchesCancelled:` to report: those that are
   * not remembered. Forgets the remembered ones, which UIKit reports for the last time.
   */
  NSSet<UITouch *> *touchesToReportEndedOrCancelled(NSSet<UITouch *> *touches)
  {
    return touchesNotCancelled(touches, true);
  }

  /*
   * Forgets the remembered touches. The view is kept: it matters only while a touch is remembered.
   */
  void clear()
  {
    touches_.clear();
  }

 private:
  // `std::hash` cannot hash an `__unsafe_unretained` pointer
  struct TouchHasher {
    std::size_t operator()(__unsafe_unretained UITouch *touch) const
    {
      return reinterpret_cast<std::size_t>(touch);
    }
  };

  NSSet<UITouch *> *touchesNotCancelled(NSSet<UITouch *> *touches, bool forgetCancelledTouches)
  {
    if (touches_.empty()) {
      return touches;
    }

    NSMutableSet<UITouch *> *remainingTouches = [NSMutableSet setWithCapacity:touches.count];
    for (UITouch *touch in touches) {
      auto iterator = touches_.find(touch);
      if (iterator == touches_.end()) {
        [remainingTouches addObject:touch];
      } else if (forgetCancelledTouches) {
        touches_.erase(iterator);
      }
    }
    return remainingTouches;
  }

  std::unordered_set<__unsafe_unretained UITouch *, TouchHasher> touches_;

  /*
   * The view whose touches were cancelled last.
   */
  __weak UIView *view_;
};

} // namespace facebook::react
