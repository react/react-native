/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/View.h>
#include <react/renderer/attributedstring/AttributedString.h>

#include <string>
#include <vector>

namespace facebook::react {

class TextInputEventEmitter : public ViewEventEmitter {
 public:
  using ViewEventEmitter::ViewEventEmitter;

  struct Metrics {
    std::string text;
    AttributedString::Range selectionRange;
    // ScrollView-like metrics
    Size contentSize;
    Point contentOffset;
    EdgeInsets contentInset;
    Size containerSize;
    int eventCount;
    Size layoutMeasurement;
    Float zoomScale;
    bool responderIgnoreScroll{false};
    Tag target;
  };

  struct KeyPressMetrics {
    std::string text;
    int eventCount;
  };

  enum class InputSuggestionKind { Base, SmartReply, PhotoSearch };

  struct InputSuggestionMetrics {
    InputSuggestionKind kind{InputSuggestionKind::Base};
    // Set for `SmartReply`.
    std::string smartReply;
    // Set for `PhotoSearch`.
    std::vector<std::string> whoValues;
    std::vector<std::string> whatValues;
    std::vector<std::string> whereValues;
    std::vector<std::string> whenValues;
  };

  void onFocus(const Metrics &textInputMetrics) const;
  void onBlur(const Metrics &textInputMetrics) const;
  void onChange(const Metrics &textInputMetrics) const;
  /*
   * Dispatches `change` as a synchronous, discrete event. Used for controlled
   * inputs, so a value that JavaScript changes is drawn in the same frame.
   */
  void onChangeSync(const Metrics &textInputMetrics) const;
  void onContentSizeChange(const Metrics &textInputMetrics) const;
  void onSelectionChange(const Metrics &textInputMetrics) const;
  void onEndEditing(const Metrics &textInputMetrics) const;
  void onSubmitEditing(const Metrics &textInputMetrics) const;
  void onKeyPress(const KeyPressMetrics &keyPressMetrics) const;
  void onScroll(const Metrics &textInputMetrics) const;
  void onInsertInputSuggestion(const InputSuggestionMetrics &inputSuggestionMetrics) const;

 protected:
  /*
   * For a platform's text input event emitter that adds its own events. They
   * dispatch the shared text input payload, and can build on it with
   * `textInputMetricsPayload`.
   */
  void dispatchTextInputEvent(
      const std::string &name,
      const Metrics &textInputMetrics,
      bool includeSelectionState = false,
      RawEvent::Category category = RawEvent::Category::Unspecified) const;

  void dispatchTextInputContentSizeChangeEvent(const std::string &name, const Metrics &textInputMetrics) const;

  static jsi::Value
  textInputMetricsPayload(jsi::Runtime &runtime, const Metrics &textInputMetrics, bool includeSelectionState);
};

} // namespace facebook::react
