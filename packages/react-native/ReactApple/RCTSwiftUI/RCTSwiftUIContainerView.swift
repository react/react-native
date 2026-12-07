/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import SwiftUI
import UIKit

@MainActor @objc public class RCTSwiftUIContainerView: NSObject {
  private var containerViewModel = ContainerViewModel()
  private var hostingController: UIHostingController<SwiftUIContainerView>?
  private var isBatchingFilterUpdates = false
  private var pendingFilters: [SwiftUIFilter] = []

  @objc public override init() {
    super.init()
    hostingController = UIHostingController(rootView: SwiftUIContainerView(viewModel: containerViewModel))
    if #available(iOS 16.4, tvOS 16.4, *) {
      // Disable implicit safe area insets or else the view is shifted by the safe area insets
      hostingController?.safeAreaRegions = []
    }
    guard let view = hostingController?.view else {
      return
    }
    view.backgroundColor = .clear
  }

  @objc public func updateContentView(_ view: UIView) {
    containerViewModel.contentView = view
  }

  @objc public func hostingView() -> UIView? {
    return hostingController?.view
  }

  @objc public func contentView() -> UIView? {
    return containerViewModel.contentView
  }

  @objc public func beginFilterUpdates() {
    if !isBatchingFilterUpdates {
      isBatchingFilterUpdates = true
      pendingFilters = containerViewModel.filters
    }
  }

  @objc public func commitFilterUpdates() {
    guard isBatchingFilterUpdates else {
      return
    }
    isBatchingFilterUpdates = false
    if containerViewModel.filters != pendingFilters {
      containerViewModel.filters = pendingFilters
    }
    pendingFilters.removeAll()
  }

  private func appendFilter(_ filter: SwiftUIFilter) {
    if isBatchingFilterUpdates {
      pendingFilters.append(filter)
    } else {
      containerViewModel.filters.append(filter)
    }
  }

  @objc public func updateBlurRadius(_ radius: NSNumber) {
    appendFilter(.blur(radius: CGFloat(radius.floatValue)))
  }

  @objc public func updateGrayscale(_ grayscale: NSNumber) {
    appendFilter(.grayscale(amount: CGFloat(grayscale.floatValue)))
  }

  @objc public func updateDropShadow(standardDeviation: NSNumber, x: NSNumber, y: NSNumber, color: UIColor) {
    appendFilter(
      .dropShadow(
        radius: CGFloat(standardDeviation.floatValue),
        x: CGFloat(x.floatValue),
        y: CGFloat(y.floatValue),
        color: Color(color)
      )
    )
  }

  @objc public func updateSaturation(_ saturation: NSNumber) {
    appendFilter(.saturation(amount: CGFloat(saturation.floatValue)))
  }

  @objc public func updateContrast(_ contrast: NSNumber) {
    appendFilter(.contrast(amount: CGFloat(contrast.floatValue)))
  }

  @objc public func updateHueRotate(_ degrees: NSNumber) {
    appendFilter(.hueRotation(degrees: CGFloat(degrees.floatValue)))
  }

  @objc public func updateLayout(withBounds bounds: CGRect) {
    hostingController?.view.frame = bounds
    containerViewModel.contentView?.frame = bounds
  }

  @objc public func resetStyles() {
    if isBatchingFilterUpdates {
      pendingFilters.removeAll()
    } else if !containerViewModel.filters.isEmpty {
      containerViewModel.filters = []
    }
  }
}

enum SwiftUIFilter: Equatable {
  case blur(radius: CGFloat)
  case grayscale(amount: CGFloat)
  case dropShadow(radius: CGFloat, x: CGFloat, y: CGFloat, color: Color)
  case saturation(amount: CGFloat)
  case contrast(amount: CGFloat)
  case hueRotation(degrees: CGFloat)
}

class ContainerViewModel: ObservableObject {
  @Published var filters: [SwiftUIFilter] = []
  @Published var contentView: UIView?
}

struct SwiftUIContainerView: View {
  @ObservedObject var viewModel: ContainerViewModel

  var body: some View {
    if let contentView = viewModel.contentView {
      let filters = viewModel.filters
      // The view type must not depend on the filters. If it does, a change to the
      // filter types, order or count makes SwiftUI rebuild the view tree, which
      // removes the content view from the window for a moment (a focused
      // TextInput loses focus). So the first filters go into a fixed number of
      // slots, and only the filters after the last slot change the view type.
      UIViewWrapper(view: contentView)
        .modifier(FilterSlot(filter: filters.element(at: 0)))
        .modifier(FilterSlot(filter: filters.element(at: 1)))
        .modifier(FilterSlot(filter: filters.element(at: 2)))
        .modifier(FilterSlot(filter: filters.element(at: 3)))
        .modifier(OverflowFilters(filters: filters.dropFirst(4)))
    }
  }
}

// Applies one filter. Every slot applies all the modifiers, with neutral values
// for all of them except the one for its filter, so the type of a slot is the
// same for every filter.
private struct FilterSlot: ViewModifier {
  let filter: SwiftUIFilter?

  func body(content: Content) -> some View {
    var blurRadius: CGFloat = 0
    var grayscale: CGFloat = 0
    var shadowRadius: CGFloat = 0
    var shadowX: CGFloat = 0
    var shadowY: CGFloat = 0
    var shadowColor = Color.clear
    var saturation: CGFloat = 1
    var contrast: CGFloat = 1
    var hueRotationDegrees: CGFloat = 0

    switch filter {
    case let .blur(radius):
      blurRadius = radius
    case let .grayscale(amount):
      grayscale = amount
    case let .dropShadow(radius, x, y, color):
      shadowRadius = radius
      shadowX = x
      shadowY = y
      shadowColor = color
    case let .saturation(amount):
      saturation = amount
    case let .contrast(amount):
      contrast = amount
    case let .hueRotation(degrees):
      hueRotationDegrees = degrees
    case nil:
      break
    }

    return
      content
      .blur(radius: blurRadius)
      .grayscale(grayscale)
      .shadow(color: shadowColor, radius: shadowRadius, x: shadowX, y: shadowY)
      .saturation(saturation)
      .contrast(contrast)
      .hueRotation(.degrees(hueRotationDegrees))
  }
}

// Applies the filters after the last slot. These change the view type, so a
// change to them rebuilds the view tree.
private struct OverflowFilters: ViewModifier {
  let filters: ArraySlice<SwiftUIFilter>

  @ViewBuilder
  func body(content: Content) -> some View {
    if let first = filters.first {
      content
        .modifier(FilterSlot(filter: first))
        .modifier(OverflowFilters(filters: filters.dropFirst()))
    } else {
      content
    }
  }
}

extension Array {
  fileprivate func element(at index: Int) -> Element? {
    return indices.contains(index) ? self[index] : nil
  }
}

struct UIViewWrapper: UIViewRepresentable {
  let view: UIView

  func makeUIView(context: Context) -> UIView {
    return view
  }

  func updateUIView(_ uiView: UIView, context: Context) {
  }
}
