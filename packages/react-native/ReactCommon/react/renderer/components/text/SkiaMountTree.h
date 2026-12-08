/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <react/renderer/mounting/ShadowViewMutation.h>
#include <unordered_map>
#include <utility>
#include <vector>

namespace facebook::react::skia::detail {

// Native views and their mounting order after virtual scene nodes are projected out.
struct MountTree {
  // Content-space origins of embedded views positioned by the Android scroll
  // frame.
  std::unordered_map<Tag, Point> scrollContentOrigins;
  std::unordered_map<Tag, ShadowView> views;
  std::unordered_map<Tag, std::vector<Tag>> children;
  std::vector<Tag> order;
};

inline void diffMountTrees(
    const MountTree& old,
    const MountTree& next,
    ShadowViewMutationList& mutations) {
  // Preserve unaffected siblings (notably focused input) when a native island
  // moves.
  for (auto it = old.order.rbegin(); it != old.order.rend(); ++it) {
    auto before = old.children.find(*it);
    if (before == old.children.end())
      continue;
    auto after = next.children.find(*it);
    const auto& siblings = before->second;
    size_t prefix = 0;
    if (after != next.children.end()) {
      while (prefix < siblings.size() && prefix < after->second.size() &&
             siblings[prefix] == after->second[prefix])
        ++prefix;
    }
    for (size_t i = siblings.size(); i > prefix; --i) {
      mutations.push_back(
          ShadowViewMutation::RemoveMutation(
              old.views.at(*it), old.views.at(siblings[i - 1]), i - 1));
    }
  }
  for (Tag tag : old.order) {
    if (!next.views.count(tag))
      mutations.push_back(
          ShadowViewMutation::DeleteMutation(old.views.at(tag)));
  }
  for (Tag tag : next.order) {
    if (!old.views.count(tag))
      mutations.push_back(
          ShadowViewMutation::CreateMutation(next.views.at(tag)));
  }
#ifdef __ANDROID__
  for (Tag parent : next.order) {
#else
  // UIKit containers may select their initial child in willMoveToSuperview.
  // Attach each parent's children before attaching the parent to its own owner.
  for (auto it = next.order.rbegin(); it != next.order.rend(); ++it) {
    Tag parent = *it;
#endif
    auto after = next.children.find(parent);
    if (after == next.children.end())
      continue;
    auto before = old.children.find(parent);
    bool reordered = false;
    for (size_t i = 0; i < after->second.size(); ++i) {
      Tag tag = after->second[i];
      const auto& child = next.views.at(tag);
      reordered |= before == old.children.end() || i >= before->second.size() ||
          before->second[i] != tag;
      if (reordered) {
        mutations.push_back(
            ShadowViewMutation::InsertMutation(
                next.views.at(parent), child, i));
      }
      auto previous = old.views.find(tag);
      if (previous == old.views.end() || previous->second == child) {
        continue;
      }
      auto prior = previous->second;
#ifdef __ANDROID__
      if (prior.layoutMetrics.frame.origin !=
          child.layoutMetrics.frame.origin) {
        auto beforeOrigin = old.scrollContentOrigins.find(tag);
        auto afterOrigin = next.scrollContentOrigins.find(tag);
        if (beforeOrigin != old.scrollContentOrigins.end() &&
            afterOrigin != next.scrollContentOrigins.end() &&
            beforeOrigin->second == afterOrigin->second) {
          // The frame already positioned this view. Preserve real prop and size
          // updates.
          prior.layoutMetrics.frame.origin = child.layoutMetrics.frame.origin;
          if (prior == child) {
            continue;
          }
        }
      }
#endif
      mutations.push_back(
          ShadowViewMutation::UpdateMutation(
              std::move(prior), child, next.views.at(parent)));
    }
  }
}

} // namespace facebook::react::skia::detail
