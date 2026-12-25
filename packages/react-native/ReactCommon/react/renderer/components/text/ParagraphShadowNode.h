/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/RendererCore.h>
#include <React/View.h>
#include <react/renderer/components/text/BaseTextShadowNode.h>
#include <react/renderer/components/text/ParagraphEventEmitter.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/text/ParagraphState.h>
#include <react/renderer/components/text/TextLayoutLinesProvider.h>
#include <react/renderer/textlayoutmanager/TextLayoutManager.h>
#include <react/renderer/textlayoutmanager/TextLayoutManagerExtended.h>

namespace facebook::react {

extern const char ParagraphComponentName[];

/*
 * `ShadowNode` for <Paragraph> component, represents <View>-like component
 * containing and displaying text. Text content is represented as nested <Text>
 * and <RawText> components.
 */
class ParagraphShadowNode
    : public ConcreteViewShadowNode<ParagraphComponentName, ParagraphProps, ParagraphEventEmitter, ParagraphState>,
      public BaseTextShadowNode,
      public TextLayoutLinesProvider {
 public:
  using ConcreteViewShadowNode::ConcreteViewShadowNode;

  ParagraphShadowNode(
      const ShadowNodeFragment &fragment,
      const ShadowNodeFamily::Shared &family,
      ShadowNodeTraits traits);

  ParagraphShadowNode(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment);

  static ShadowNodeTraits BaseTraits();

  /*
   * Associates a shared TextLayoutManager with the node.
   * `ParagraphShadowNode` uses the manager to measure text content
   * and construct `ParagraphState` objects.
   */
  void setTextLayoutManager(std::shared_ptr<const TextLayoutManager> textLayoutManager);

#pragma mark - LayoutableShadowNode

  void layout(LayoutContext layoutContext) override;

  Size measureContent(const LayoutContext &layoutContext, const LayoutConstraints &layoutConstraints) const override;

  Float baseline(const LayoutContext &layoutContext, Size size) const override;

  /*
   * The lines of the last layout, measured when the paragraph has an
   * `onTextLayout` handler. Null otherwise, and in a revision with new props
   * or children until it is laid out.
   */
  std::shared_ptr<const LinesMeasurements> getLinesMeasurements() const override
  {
    return linesMeasurements_;
  }

  /*
   * Internal representation of the nested content of the node in a format
   * suitable for future processing.
   */
  class Content final {
   public:
    AttributedString attributedString;
    ParagraphAttributes paragraphAttributes;
    Attachments attachments;
  };

 protected:
  bool mayPaintOutsideOwnFrame() const override
  {
    return mayPaintOutsideOwnFrame_;
  }

  bool shouldNewRevisionDirtyMeasurement(const ShadowNode &sourceShadowNode, const ShadowNodeFragment &fragment)
      const override;

 private:
  void initialize() noexcept;
  /*
   * Builds (if needed) and returns a reference to a `Content` object.
   */
  const Content &getContent(const LayoutContext &layoutContext) const;

  /*
   * Drops the content and the layouts measured for it if the content was built
   * for another font size multiplier or layout direction (it may have been
   * carried over from a previous revision).
   */
  void dropContentBuiltForAnotherContext(const LayoutContext &layoutContext) const;

  LayoutDirection resolvedLayoutDirection() const;

  /*
   * Builds and returns a `Content` object with given `layoutConstraints`.
   */
  Content getContentWithMeasuredAttachments(
      const LayoutContext &layoutContext,
      const LayoutConstraints &layoutConstraints) const;

  /*
   * Creates a `State` object (with `AttributedText` and
   * `TextLayoutManager`) if needed.
   */
  template <typename ParagraphStateT>
  void updateStateIfNeeded(const Content &content, const MeasuredPreparedTextLayout &layout);

  /*
   * Creates a `State` object (with `AttributedText`, `TextLayoutManager` and,
   * outside of Android, the size of the content frame) if needed.
   */
  void updateStateIfNeeded(const Content &content);

  /**
   * Returns any previously prepared layout, generated for measurement, which
   * may be used, given the currently assigned layout to the ShadowNode and
   * the current pixel density
   */
  const MeasuredPreparedTextLayout *findUsableLayout(Float pointScaleFactor);

  /**
   * Returns the final measure of the content frame, before layout rounding
   */
  Size rawContentSize();

  std::shared_ptr<const TextLayoutManager> textLayoutManager_;

  /*
   * Cached content of the subtree started from the node.
   */
  mutable std::optional<Content> content_{};

  /*
   * Whether the text may paint outside the paragraph's frame, from the last
   * layout. See `mayContentPaintOutsideFrame`.
   */
  bool mayPaintOutsideOwnFrame_{false};

  static bool mayContentPaintOutsideFrame(const Content &content);

  /*
   * Intermediate layout results generated during measurement, that may be
   * reused by the platform. Layouts are immutable once measured, so a clone
   * shares them instead of copying them (on Android, copying one creates a
   * JNI global reference).
   */
  mutable std::vector<std::shared_ptr<const MeasuredPreparedTextLayout>> measuredLayouts_;

  std::shared_ptr<const LinesMeasurements> linesMeasurements_;
};

} // namespace facebook::react
