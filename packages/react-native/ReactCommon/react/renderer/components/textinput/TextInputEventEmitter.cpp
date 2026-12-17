/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextInputEventEmitter.h"

namespace facebook::react {

/* static */ jsi::Value TextInputEventEmitter::textInputMetricsPayload(
    jsi::Runtime& runtime,
    const Metrics& textInputMetrics,
    bool includeSelectionState) {
  auto payload = jsi::Object(runtime);

  payload.setProperty(
      runtime,
      "text",
      jsi::String::createFromUtf8(runtime, textInputMetrics.text));

  payload.setProperty(runtime, "target", textInputMetrics.target);

  payload.setProperty(runtime, "eventCount", textInputMetrics.eventCount);

  if (includeSelectionState) {
    auto selection = jsi::Object(runtime);
    selection.setProperty(
        runtime, "start", textInputMetrics.selectionRange.location);
    selection.setProperty(
        runtime,
        "end",
        textInputMetrics.selectionRange.location +
            textInputMetrics.selectionRange.length);
    payload.setProperty(runtime, "selection", selection);
  }

  return payload;
}

static jsi::Value textInputMetricsScrollPayload(
    jsi::Runtime& runtime,
    const TextInputEventEmitter::Metrics& textInputMetrics) {
  auto payload = jsi::Object(runtime);

  {
    auto contentOffset = jsi::Object(runtime);
    contentOffset.setProperty(runtime, "x", textInputMetrics.contentOffset.x);
    contentOffset.setProperty(runtime, "y", textInputMetrics.contentOffset.y);
    payload.setProperty(runtime, "contentOffset", contentOffset);
  }

  {
    auto contentInset = jsi::Object(runtime);
    contentInset.setProperty(runtime, "top", textInputMetrics.contentInset.top);
    contentInset.setProperty(
        runtime, "left", textInputMetrics.contentInset.left);
    contentInset.setProperty(
        runtime, "bottom", textInputMetrics.contentInset.bottom);
    contentInset.setProperty(
        runtime, "right", textInputMetrics.contentInset.right);
    payload.setProperty(runtime, "contentInset", contentInset);
  }

  {
    auto contentSize = jsi::Object(runtime);
    contentSize.setProperty(
        runtime, "width", textInputMetrics.contentSize.width);
    contentSize.setProperty(
        runtime, "height", textInputMetrics.contentSize.height);
    payload.setProperty(runtime, "contentSize", contentSize);
  }

  {
    auto layoutMeasurement = jsi::Object(runtime);
    layoutMeasurement.setProperty(
        runtime, "width", textInputMetrics.layoutMeasurement.width);
    layoutMeasurement.setProperty(
        runtime, "height", textInputMetrics.layoutMeasurement.height);
    payload.setProperty(runtime, "layoutMeasurement", layoutMeasurement);
  }

  payload.setProperty(
      runtime,
      "zoomScale",
      textInputMetrics.zoomScale != 0.0f ? textInputMetrics.zoomScale : 1);

  payload.setProperty(
      runtime, "responderIgnoreScroll", textInputMetrics.responderIgnoreScroll);

  return payload;
};

static jsi::Value textInputMetricsContentSizePayload(
    jsi::Runtime& runtime,
    const TextInputEventEmitter::Metrics& textInputMetrics) {
  auto payload = jsi::Object(runtime);

  {
    auto contentSize = jsi::Object(runtime);
    contentSize.setProperty(
        runtime, "width", textInputMetrics.contentSize.width);
    contentSize.setProperty(
        runtime, "height", textInputMetrics.contentSize.height);
    payload.setProperty(runtime, "contentSize", contentSize);
  }

  return payload;
};

static jsi::Value keyPressMetricsPayload(
    jsi::Runtime& runtime,
    const TextInputEventEmitter::KeyPressMetrics& keyPressMetrics) {
  auto payload = jsi::Object(runtime);
  payload.setProperty(runtime, "eventCount", keyPressMetrics.eventCount);

  std::string key;
  if (keyPressMetrics.text.empty()) {
    key = "Backspace";
  } else {
    if (keyPressMetrics.text.front() == '\n') {
      key = "Enter";
    } else if (keyPressMetrics.text.front() == '\t') {
      key = "Tab";
    } else if (keyPressMetrics.text.front() == '\x1B') {
      key = "Escape";
    } else {
      key = keyPressMetrics.text;
    }
  }
  payload.setProperty(
      runtime, "key", jsi::String::createFromUtf8(runtime, key));
  return payload;
};

static jsi::Array stringArrayPayload(
    jsi::Runtime& runtime,
    const std::vector<std::string>& values) {
  auto array = jsi::Array(runtime, values.size());
  for (size_t i = 0; i < values.size(); i++) {
    array.setValueAtIndex(
        runtime, i, jsi::String::createFromUtf8(runtime, values[i]));
  }
  return array;
}

static jsi::Value inputSuggestionPayload(
    jsi::Runtime& runtime,
    const TextInputEventEmitter::InputSuggestionMetrics&
        inputSuggestionMetrics) {
  auto payload = jsi::Object(runtime);
  switch (inputSuggestionMetrics.kind) {
    case TextInputEventEmitter::InputSuggestionKind::Base:
      payload.setProperty(runtime, "kind", "base");
      break;
    case TextInputEventEmitter::InputSuggestionKind::SmartReply:
      payload.setProperty(runtime, "kind", "smartReply");
      payload.setProperty(
          runtime,
          "smartReply",
          jsi::String::createFromUtf8(
              runtime, inputSuggestionMetrics.smartReply));
      break;
    case TextInputEventEmitter::InputSuggestionKind::PhotoSearch:
      payload.setProperty(runtime, "kind", "photoSearch");
      payload.setProperty(
          runtime,
          "whoValues",
          stringArrayPayload(runtime, inputSuggestionMetrics.whoValues));
      payload.setProperty(
          runtime,
          "whatValues",
          stringArrayPayload(runtime, inputSuggestionMetrics.whatValues));
      payload.setProperty(
          runtime,
          "whereValues",
          stringArrayPayload(runtime, inputSuggestionMetrics.whereValues));
      payload.setProperty(
          runtime,
          "whenValues",
          stringArrayPayload(runtime, inputSuggestionMetrics.whenValues));
      break;
  }
  return payload;
}

void TextInputEventEmitter::onFocus(const Metrics& textInputMetrics) const {
  dispatchTextInputEvent("focus", textInputMetrics);
}

void TextInputEventEmitter::onBlur(const Metrics& textInputMetrics) const {
  dispatchTextInputEvent("blur", textInputMetrics);
}

void TextInputEventEmitter::onChange(const Metrics& textInputMetrics) const {
  dispatchTextInputEvent(
      "change", textInputMetrics, /* includeSelectionState */ true);
}

void TextInputEventEmitter::onChangeSync(
    const Metrics& textInputMetrics) const {
  experimental_flushSync([this, &textInputMetrics]() {
    dispatchTextInputEvent(
        "change",
        textInputMetrics,
        /* includeSelectionState */ true,
        RawEvent::Category::Discrete);
  });
}

void TextInputEventEmitter::onContentSizeChange(
    const Metrics& textInputMetrics) const {
  dispatchTextInputContentSizeChangeEvent(
      "contentSizeChange", textInputMetrics);
}

void TextInputEventEmitter::onSelectionChange(
    const Metrics& textInputMetrics) const {
  dispatchTextInputEvent("selectionChange", textInputMetrics, true);
}

void TextInputEventEmitter::onEndEditing(
    const Metrics& textInputMetrics) const {
  dispatchTextInputEvent("endEditing", textInputMetrics);
}

void TextInputEventEmitter::onSubmitEditing(
    const Metrics& textInputMetrics) const {
  dispatchTextInputEvent("submitEditing", textInputMetrics);
}

void TextInputEventEmitter::onKeyPress(
    const KeyPressMetrics& keyPressMetrics) const {
  dispatchEvent("keyPress", [keyPressMetrics](jsi::Runtime& runtime) {
    return keyPressMetricsPayload(runtime, keyPressMetrics);
  });
}

void TextInputEventEmitter::onScroll(const Metrics& textInputMetrics) const {
  dispatchEvent("scroll", [textInputMetrics](jsi::Runtime& runtime) {
    return textInputMetricsScrollPayload(runtime, textInputMetrics);
  });
}

void TextInputEventEmitter::onInsertInputSuggestion(
    const InputSuggestionMetrics& inputSuggestionMetrics) const {
  dispatchEvent(
      "insertInputSuggestion", [inputSuggestionMetrics](jsi::Runtime& runtime) {
        return inputSuggestionPayload(runtime, inputSuggestionMetrics);
      });
}

void TextInputEventEmitter::dispatchTextInputEvent(
    const std::string& name,
    const Metrics& textInputMetrics,
    bool includeSelectionState,
    RawEvent::Category category) const {
  dispatchEvent(
      name,
      [includeSelectionState, textInputMetrics](jsi::Runtime& runtime) {
        return textInputMetricsPayload(
            runtime, textInputMetrics, includeSelectionState);
      },
      category);
}

void TextInputEventEmitter::dispatchTextInputContentSizeChangeEvent(
    const std::string& name,
    const Metrics& textInputMetrics) const {
  dispatchEvent(name, [textInputMetrics](jsi::Runtime& runtime) {
    return textInputMetricsContentSizePayload(runtime, textInputMetrics);
  });
}

} // namespace facebook::react
