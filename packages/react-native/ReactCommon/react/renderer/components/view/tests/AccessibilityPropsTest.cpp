/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <functional>

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/jsi.h>

#include <react/renderer/components/view/AccessibilityPrimitives.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/core/RawProps.h>
#include <react/renderer/core/RawPropsParser.h>

namespace facebook::react {

namespace {

// AccessibilityProps is a mixin rather than a Props descendant, so it is
// parsed through ViewProps, the concrete type that inherits it.
ViewProps parse(
    const folly::dynamic& rawPropsValue,
    const ViewProps& sourceProps = ViewProps()) {
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};

  auto raw = RawProps(rawPropsValue);
  auto parser = RawPropsParser();
  parser.prepare<ViewProps>();
  raw.parse(parser);

  return {parserContext, sourceProps, raw};
}

// Parses props the way they arrive from JS on device: as JSI values rather
// than folly::dynamic.
ViewProps parseFromJsi(
    jsi::Runtime& runtime,
    const std::function<void(jsi::Object&)>& setAccessibilityState) {
  ContextContainer contextContainer{};
  PropsParserContext parserContext{-1, contextContainer};

  auto accessibilityState = jsi::Object(runtime);
  setAccessibilityState(accessibilityState);
  auto props = jsi::Object(runtime);
  props.setProperty(runtime, "accessibilityState", accessibilityState);

  auto raw = RawProps(runtime, jsi::Value(runtime, props));
  auto parser = RawPropsParser();
  parser.prepare<ViewProps>();
  raw.parse(parser);

  return {parserContext, ViewProps(), raw};
}

bool hasTrait(AccessibilityTraits traits, AccessibilityTraits expected) {
  return (traits & expected) == expected;
}

} // namespace

TEST(AccessibilityPropsTest, derives_traits_from_role) {
  auto props = parse(folly::dynamic::object("role", "button"));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
}

TEST(AccessibilityPropsTest, derives_adjustable_trait_from_slider_role) {
  auto props = parse(folly::dynamic::object("role", "slider"));

  EXPECT_TRUE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::Adjustable));
}

TEST(AccessibilityPropsTest, derives_search_field_trait_from_searchbox_role) {
  auto props = parse(folly::dynamic::object("role", "searchbox"));

  EXPECT_TRUE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::SearchField));
}

TEST(AccessibilityPropsTest, derives_traits_from_accessibility_role) {
  auto props = parse(folly::dynamic::object("accessibilityRole", "image"));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Image));
}

TEST(AccessibilityPropsTest, role_takes_precedence_over_accessibility_role) {
  auto props = parse(
      folly::dynamic::object("role", "button")("accessibilityRole", "image"));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_FALSE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Image));
}

// The selected/disabled bits used to be applied by RCTViewComponentView on top
// of the role-derived bitmask, which meant they were lost whenever the traits
// were rewritten. They are now folded in at the props layer.
TEST(AccessibilityPropsTest, folds_selected_state_into_role_traits) {
  auto props = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object("selected", true)));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_TRUE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::Selected));
}

TEST(AccessibilityPropsTest, folds_disabled_state_into_role_traits) {
  auto props = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object("disabled", true)));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_TRUE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::NotEnabled));
}

TEST(AccessibilityPropsTest, omits_state_traits_when_state_is_absent) {
  auto props = parse(folly::dynamic::object("role", "button"));

  EXPECT_FALSE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::Selected));
  EXPECT_FALSE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::NotEnabled));
}

// A recycled view is re-parsed against the previous mount's props as source.
// Clearing selected must drop the trait rather than leave it latched on.
TEST(AccessibilityPropsTest, clearing_selected_state_drops_the_trait) {
  auto selected = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object("selected", true)));
  ASSERT_TRUE(
      hasTrait(selected.accessibilityTraits, AccessibilityTraits::Selected));

  auto cleared = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object("selected", false)),
      selected);

  EXPECT_TRUE(
      hasTrait(cleared.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_FALSE(
      hasTrait(cleared.accessibilityTraits, AccessibilityTraits::Selected));
}

TEST(AccessibilityPropsTest, inherits_role_traits_when_raw_props_are_absent) {
  auto source = parse(folly::dynamic::object("role", "button"));

  auto props = parse(folly::dynamic::object("nativeID", "abc"), source);

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
}

// `selected` is tri-state. A host platform needs to tell "this component is
// selectable and currently unselected" (explicit `false`) apart from "this
// component is not selectable at all" (unset), because the two map to
// different accessibility APIs. Windows, for example, only implements
// ISelectionItemProvider for the former.
// See: github.com/facebook/react-native/issues/46988

TEST(
    AccessibilityPropsTest,
    keeps_unset_selected_distinct_from_explicit_false) {
  auto unset = parse(
      folly::dynamic::object("accessibilityState", folly::dynamic::object()));
  auto explicitlyFalse = parse(
      folly::dynamic::object(
          "accessibilityState", folly::dynamic::object("selected", false)));
  auto explicitlyTrue = parse(
      folly::dynamic::object(
          "accessibilityState", folly::dynamic::object("selected", true)));

  ASSERT_TRUE(unset.accessibilityState.has_value());
  ASSERT_TRUE(explicitlyFalse.accessibilityState.has_value());
  ASSERT_TRUE(explicitlyTrue.accessibilityState.has_value());

  EXPECT_FALSE(unset.accessibilityState->selected.has_value());
  EXPECT_EQ(explicitlyFalse.accessibilityState->selected, std::optional(false));
  EXPECT_EQ(explicitlyTrue.accessibilityState->selected, std::optional(true));
}

TEST(AccessibilityPropsTest, omitted_state_leaves_selected_unset) {
  auto props = parse(folly::dynamic::object("nativeID", "abc"));

  EXPECT_FALSE(props.accessibilityState.has_value());
}

// Props diffing drives mounting, so the two states must not compare equal —
// otherwise toggling between them would never reach the host view.
TEST(AccessibilityPropsTest, unset_and_explicitly_false_selected_differ) {
  auto unset = AccessibilityState{};
  auto explicitlyFalse = AccessibilityState{.selected = false};

  EXPECT_FALSE(unset == explicitlyFalse);
}

// Guards the silent-conversion hazard: `std::optional<bool>` is contextually
// convertible to `bool`, so a bare `if (state.selected)` still compiles but
// tests engagement rather than value. That would apply the Selected trait to
// an explicitly unselected component.
TEST(AccessibilityPropsTest, explicitly_false_selected_omits_selected_trait) {
  auto props = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object("selected", false)));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_FALSE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::Selected));
}

TEST(AccessibilityPropsTest, unset_selected_omits_selected_trait) {
  auto props = parse(
      folly::dynamic::object("role", "button")(
          "accessibilityState", folly::dynamic::object()));

  EXPECT_TRUE(hasTrait(props.accessibilityTraits, AccessibilityTraits::Button));
  EXPECT_FALSE(
      hasTrait(props.accessibilityTraits, AccessibilityTraits::Selected));
}

// JS may pass `null` (or a value of the wrong type) for any of the boolean
// accessibilityState fields. Such a value must be ignored on its own rather
// than failing the whole conversion, which would drop the sibling fields too.
TEST(AccessibilityPropsTest, null_bool_state_fields_are_ignored) {
  auto props = parse(
      folly::dynamic::object(
          "accessibilityState",
          folly::dynamic::object("selected", nullptr)("disabled", true)(
              "busy", nullptr)("expanded", nullptr)("checked", true)));

  ASSERT_TRUE(props.accessibilityState.has_value());
  EXPECT_FALSE(props.accessibilityState->selected.has_value());
  EXPECT_TRUE(props.accessibilityState->disabled);
  EXPECT_FALSE(props.accessibilityState->busy);
  EXPECT_FALSE(props.accessibilityState->expanded.has_value());
  EXPECT_EQ(props.accessibilityState->checked, AccessibilityState::Checked);
}

TEST(AccessibilityPropsTest, null_disabled_keeps_other_state_fields) {
  auto props = parse(
      folly::dynamic::object(
          "accessibilityState",
          folly::dynamic::object("disabled", nullptr)("selected", true)(
              "busy", true)("expanded", false)));

  ASSERT_TRUE(props.accessibilityState.has_value());
  EXPECT_FALSE(props.accessibilityState->disabled);
  EXPECT_EQ(props.accessibilityState->selected, std::optional(true));
  EXPECT_TRUE(props.accessibilityState->busy);
  EXPECT_EQ(props.accessibilityState->expanded, std::optional(false));
}

TEST(AccessibilityPropsTest, wrongly_typed_bool_state_fields_are_ignored) {
  auto props = parse(
      folly::dynamic::object(
          "accessibilityState",
          folly::dynamic::object("selected", "yes")("disabled", 1)(
              "busy", "true")("expanded", 0)("checked", "mixed")));

  ASSERT_TRUE(props.accessibilityState.has_value());
  EXPECT_FALSE(props.accessibilityState->selected.has_value());
  EXPECT_FALSE(props.accessibilityState->disabled);
  EXPECT_FALSE(props.accessibilityState->busy);
  EXPECT_FALSE(props.accessibilityState->expanded.has_value());
  EXPECT_EQ(props.accessibilityState->checked, AccessibilityState::Mixed);
}

// An `undefined` field (e.g. `disabled: props.disabled` with no prop passed)
// is dropped during the JSI conversion and never reaches the parser, so it
// behaves like an omitted field.
TEST(AccessibilityPropsTest, jsi_undefined_bool_state_field_is_omitted) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto props = parseFromJsi(*runtime, [&](jsi::Object& state) {
    state.setProperty(*runtime, "disabled", jsi::Value::undefined());
    state.setProperty(*runtime, "selected", true);
  });

  ASSERT_TRUE(props.accessibilityState.has_value());
  EXPECT_FALSE(props.accessibilityState->disabled);
  EXPECT_EQ(props.accessibilityState->selected, std::optional(true));
}

TEST(AccessibilityPropsTest, jsi_null_bool_state_field_keeps_siblings) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto props = parseFromJsi(*runtime, [&](jsi::Object& state) {
    state.setProperty(*runtime, "disabled", jsi::Value::null());
    state.setProperty(*runtime, "selected", true);
  });

  ASSERT_TRUE(props.accessibilityState.has_value());
  EXPECT_FALSE(props.accessibilityState->disabled);
  EXPECT_EQ(props.accessibilityState->selected, std::optional(true));
}

} // namespace facebook::react
