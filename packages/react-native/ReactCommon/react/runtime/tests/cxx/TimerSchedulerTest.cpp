/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/runtime/TimerScheduler.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <random>
#include <vector>

namespace facebook::react {

namespace {

using TimerId = TimerScheduler::TimerId;

std::vector<TimerId> ids(const std::vector<TimerScheduler::DueTimer>& due) {
  std::vector<TimerId> result;
  for (const auto& timer : due) {
    result.push_back(timer.id);
  }
  return result;
}

} // namespace

TEST(TimerSchedulerTest, timeoutFiresAtItsDueTime) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 100, false, 1000);
  EXPECT_EQ(scheduler.nextDueTime(), 1100);
  EXPECT_TRUE(scheduler.takeDueTimers(1099).empty());
  EXPECT_EQ(ids(scheduler.takeDueTimers(1100)), std::vector<TimerId>{1});
  EXPECT_EQ(scheduler.nextDueTime(), std::nullopt);
  EXPECT_TRUE(scheduler.takeDueTimers(5000).empty());
}

TEST(TimerSchedulerTest, zeroAndNegativeDelaysAreDueAtOnce) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 0, false, 1000);
  scheduler.createTimer(2, -50, false, 1000);
  scheduler.createTimer(3, NAN, false, 1000);
  EXPECT_EQ(scheduler.nextDueTime(), 1000);
  EXPECT_EQ(
      ids(scheduler.takeDueTimers(1000)), (std::vector<TimerId>{1, 2, 3}));
}

TEST(TimerSchedulerTest, intervalKeepsItsPeriodWhenWakeUpsAreLate) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 100, true, 0);
  std::mt19937 random(1);
  for (int period = 1; period <= 100; period++) {
    auto due = *scheduler.nextDueTime();
    EXPECT_EQ(due, period * 100.0);
    // A wake-up up to 30 ms late does not move the next period.
    auto late = due + std::uniform_int_distribution<int>(0, 30)(random);
    EXPECT_EQ(ids(scheduler.takeDueTimers(late)), std::vector<TimerId>{1});
  }
}

TEST(TimerSchedulerTest, stalledIntervalFiresOnceAndKeepsItsPhase) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 100, true, 0);
  EXPECT_EQ(ids(scheduler.takeDueTimers(100)), std::vector<TimerId>{1});
  // The JS thread was busy for a second: one call, not ten.
  EXPECT_EQ(ids(scheduler.takeDueTimers(1150)), std::vector<TimerId>{1});
  EXPECT_TRUE(scheduler.takeDueTimers(1150).empty());
  EXPECT_EQ(scheduler.nextDueTime(), 1200);
  // Exactly on a missed period: the next one is after it.
  EXPECT_EQ(ids(scheduler.takeDueTimers(1400)), std::vector<TimerId>{1});
  EXPECT_EQ(scheduler.nextDueTime(), 1500);
}

TEST(TimerSchedulerTest, timersDueTogetherAreInDueTimeThenCreationOrder) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 300, false, 0);
  scheduler.createTimer(2, 200, false, 0);
  scheduler.createTimer(3, 250, false, 0);
  scheduler.createTimer(4, 200, false, 0);
  scheduler.createTimer(5, 150, true, 0);
  EXPECT_EQ(
      ids(scheduler.takeDueTimers(400)), (std::vector<TimerId>{5, 2, 4, 3, 1}));
  EXPECT_EQ(scheduler.nextDueTime(), 450);
}

TEST(TimerSchedulerTest, deleteAndRecreate) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 100, false, 0);
  scheduler.createTimer(2, 50, true, 0);
  scheduler.deleteTimer(2);
  scheduler.deleteTimer(42);
  EXPECT_EQ(scheduler.nextDueTime(), 100);
  // The same id again replaces the timer.
  scheduler.createTimer(1, 300, false, 0);
  EXPECT_TRUE(scheduler.takeDueTimers(200).empty());
  EXPECT_EQ(ids(scheduler.takeDueTimers(300)), std::vector<TimerId>{1});
  // An interval deleted from its own callback does not come back.
  scheduler.createTimer(3, 10, true, 300);
  EXPECT_EQ(ids(scheduler.takeDueTimers(310)), std::vector<TimerId>{3});
  scheduler.deleteTimer(3);
  EXPECT_EQ(scheduler.nextDueTime(), std::nullopt);
}

TEST(TimerSchedulerTest, nestedZeroDelayTimeoutsAreClampedAfterFiveLevels) {
  TimerScheduler scheduler;
  double now = 0;
  std::vector<double> fireTimes;
  TimerId id = 1;
  scheduler.createTimer(id, 0, false, now);
  while (fireTimes.size() < 10) {
    now = *scheduler.nextDueTime();
    auto due = scheduler.takeDueTimers(now);
    ASSERT_EQ(due.size(), 1u);
    fireTimes.push_back(now);
    // Each callback schedules the next one with no delay.
    scheduler.createTimer(++id, 0, false, now, due[0].nestingLevel);
  }
  EXPECT_EQ(fireTimes, (std::vector<double>{0, 0, 0, 0, 0, 0, 4, 8, 12, 16}));
}

TEST(TimerSchedulerTest, zeroDelayIntervalIsClampedAfterFiveRepeats) {
  TimerScheduler scheduler;
  scheduler.createTimer(1, 0, true, 0);
  std::vector<double> fireTimes;
  double now = 0;
  while (fireTimes.size() < 9) {
    now = *scheduler.nextDueTime();
    EXPECT_EQ(ids(scheduler.takeDueTimers(now)), std::vector<TimerId>{1});
    fireTimes.push_back(now);
  }
  EXPECT_EQ(fireTimes, (std::vector<double>{0, 0, 0, 0, 0, 0, 4, 8, 12}));
}

TEST(TimerSchedulerTest, timersOutsideCallbacksAreNotClamped) {
  TimerScheduler scheduler;
  for (TimerId id = 1; id <= 20; id++) {
    scheduler.createTimer(id, 0, false, 0);
  }
  EXPECT_EQ(scheduler.takeDueTimers(0).size(), 20u);
}

TEST(TimerSchedulerTest, animationFramesAreTakenOnceInRequestOrder) {
  TimerScheduler scheduler;
  EXPECT_FALSE(scheduler.hasAnimationFrames());
  scheduler.createAnimationFrame(3);
  scheduler.createAnimationFrame(1);
  scheduler.createAnimationFrame(2);
  scheduler.deleteTimer(1);
  scheduler.createTimer(4, 0, false, 0);
  EXPECT_TRUE(scheduler.hasAnimationFrames());
  // Animation frames are not timers.
  EXPECT_EQ(ids(scheduler.takeDueTimers(0)), std::vector<TimerId>{4});
  EXPECT_EQ(scheduler.nextDueTime(), std::nullopt);
  EXPECT_EQ(scheduler.takeAnimationFrames(), (std::vector<TimerId>{3, 2}));
  EXPECT_FALSE(scheduler.hasAnimationFrames());
  EXPECT_TRUE(scheduler.takeAnimationFrames().empty());
}

namespace {

// The same rules, written as plainly as possible, to compare against.
struct ModelTimer {
  TimerId id;
  double due;
  double interval;
  bool repeat;
  int level;
  uint64_t sequence;
};

double modelDelay(double delay, int parentLevel) {
  delay = std::isfinite(delay) ? std::max(delay, 0.0) : 0.0;
  return parentLevel > 5 && delay < 4 ? 4 : delay;
}

} // namespace

TEST(TimerSchedulerTest, randomSequencesMatchAPlainModel) {
  for (uint32_t seed = 1; seed <= 2000; seed++) {
    std::mt19937 random(seed);
    auto pick = [&](int n) {
      return std::uniform_int_distribution<int>(0, n - 1)(random);
    };
    TimerScheduler scheduler;
    std::vector<ModelTimer> model;
    std::vector<TimerId> frames;
    uint64_t sequence = 0;
    TimerId nextId = 1;
    double now = 0;
    int runningLevel = 0;

    for (int step = 0; step < 200; step++) {
      int roll = pick(100);
      if (roll < 35) {
        // A timer, sometimes from inside a callback (nested).
        TimerId id = nextId++;
        double delay = pick(2) ? pick(20) : pick(3000);
        bool repeat = pick(4) == 0;
        int parent = pick(3) == 0 ? runningLevel : 0;
        scheduler.createTimer(id, delay, repeat, now, parent);
        model.push_back(
            {id,
             now + modelDelay(delay, parent),
             delay,
             repeat,
             std::min(parent + 1, 6),
             sequence++});
      } else if (roll < 42) {
        TimerId id = nextId++;
        scheduler.createAnimationFrame(id);
        frames.push_back(id);
        sequence++;
      } else if (roll < 55) {
        if (nextId > 1) {
          TimerId id = 1 + pick(nextId - 1);
          scheduler.deleteTimer(id);
          std::erase_if(model, [&](auto& t) { return t.id == id; });
          std::erase(frames, id);
        }
      } else if (roll < 62) {
        EXPECT_EQ(scheduler.takeAnimationFrames(), frames) << "seed " << seed;
        frames.clear();
      } else {
        // A wake-up, on time or late.
        auto next = scheduler.nextDueTime();
        now = std::max(now, next.value_or(now)) + (pick(3) ? 0 : pick(500));
        std::vector<ModelTimer> due;
        for (auto& t : model) {
          if (t.due <= now) {
            due.push_back(t);
          }
        }
        std::sort(due.begin(), due.end(), [](auto& a, auto& b) {
          return a.due != b.due ? a.due < b.due : a.sequence < b.sequence;
        });
        std::vector<TimerId> expected;
        for (auto& t : due) {
          expected.push_back(t.id);
        }
        auto actual = scheduler.takeDueTimers(now);
        ASSERT_EQ(ids(actual), expected) << "seed " << seed << " step " << step;
        for (auto& firing : actual) {
          EXPECT_LE(
              std::find_if(
                  model.begin(),
                  model.end(),
                  [&](auto& t) { return t.id == firing.id; })
                  ->due,
              now);
        }
        std::erase_if(
            model, [&](auto& t) { return t.due <= now && !t.repeat; });
        for (auto& t : model) {
          if (t.due <= now) {
            double interval = modelDelay(t.interval, t.level);
            t.level = std::min(t.level + 1, 6);
            if (interval <= 0) {
              t.due = now;
            } else {
              while (t.due <= now) {
                t.due += interval;
              }
            }
          }
        }
        if (!actual.empty()) {
          runningLevel = actual.back().nestingLevel;
        }
      }
      std::optional<double> expectedNext;
      for (auto& t : model) {
        if (!expectedNext || t.due < *expectedNext) {
          expectedNext = t.due;
        }
      }
      ASSERT_EQ(scheduler.nextDueTime(), expectedNext)
          << "seed " << seed << " step " << step;
      EXPECT_EQ(scheduler.hasAnimationFrames(), !frames.empty());
    }
  }
}

} // namespace facebook::react
