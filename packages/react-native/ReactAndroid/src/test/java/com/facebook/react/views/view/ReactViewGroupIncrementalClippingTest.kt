/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.view

import android.content.Context
import android.graphics.Rect
import android.view.View
import android.view.ViewGroup
import android.view.animation.AlphaAnimation
import android.widget.FrameLayout
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import java.util.Random
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.shadows.ShadowLog

/**
 * Checks that updating only the band of children a clipping rect can change ([ClippingBand])
 * attaches the same children, in the same order, as checking every child.
 */
@RunWith(RobolectricTestRunner::class)
class ReactViewGroupIncrementalClippingTest {

  private enum class Layout {
    /** One child per row. */
    ROWS,
    /** Each row flattened into a background and pieces inside it, in order of their tops. */
    SORTED_PIECES,
    /** Pieces centered in their row, so their tops aren't in order. */
    CENTERED_PIECES,
    /** A horizontal list. */
    HORIZONTAL,
  }

  /** A list in a scroll container, which updates the list's clipping rect when it scrolls. */
  private class ScrollingList(val container: ReactViewGroup, val list: ReactViewGroup) {
    val horizontal: Boolean
      get() = list.width > list.height

    fun scrollTo(position: Int) {
      if (horizontal) container.scrollTo(position, 0) else container.scrollTo(0, position)
      container.updateClippingRect()
    }
  }

  private lateinit var context: Context

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    context = RuntimeEnvironment.getApplication()
  }

  @After
  fun tearDown() {
    clippingBandEnabled = true
  }

  @Test fun rows() = assertSameAttachedChildren(Layout.ROWS)

  @Test fun sortedRowPieces() = assertSameAttachedChildren(Layout.SORTED_PIECES)

  @Test fun centeredRowPieces() = assertSameAttachedChildren(Layout.CENTERED_PIECES)

  @Test fun horizontalList() = assertSameAttachedChildren(Layout.HORIZONTAL)

  @Test
  fun scrollingOnlyUpdatesTheRowsNearTheVisibleArea() {
    val scrolling = newScrollingList(horizontal = false)
    val rows = addRows(scrolling.list, 1000)
    scrolling.scrollTo(0)

    for (position in listOf(100, 150, 5_000, 4_950, 0, 99_000)) {
      scrolling.scrollTo(position)

      assertThat(attached(scrolling.list))
          .describedAs("position $position")
          .isEqualTo(rows.filter { it.bottom > position && it.top < position + 500 }.map { it.id })
      assertThat(band(scrolling.list).lastBandSize).isLessThan(20)
    }
    // The first update after adding the rows checks every child.
    assertThat(band(scrolling.list).bandUpdateCount).isEqualTo(6)
  }

  @Test
  fun rowsAddedWhileScrollingKeepTheBand() {
    val scrolling = newScrollingList(horizontal = false)
    val rows = addRows(scrolling.list, 50).toMutableList()
    scrolling.scrollTo(0)
    scrolling.scrollTo(100)

    for (step in 1..10) {
      // As a list renders more of its items, between scroll updates.
      repeat(5) {
        val row = child(rows.size + 1, 0, rows.size * ROW_SIZE, 500, (rows.size + 1) * ROW_SIZE)
        scrolling.list.addViewWithSubviewClippingEnabled(row, rows.size)
        rows.add(row)
      }
      scrolling.scrollTo(100 + step * 200)
    }

    assertThat(band(scrolling.list).bandUpdateCount).isEqualTo(11)
    val position = 100 + 10 * 200
    assertThat(attached(scrolling.list))
        .isEqualTo(rows.filter { it.bottom > position && it.top < position + 500 }.map { it.id })
  }

  /** A child kept attached by focus comes before the rows attached after a jump. */
  @Test
  fun focusedChildThenJumpForward() {
    fun run(useBand: Boolean): List<Int> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      val rows = addRows(parent, 100)
      parent.updateClippingToRect(Rect(0, 0, 500, 1000))
      parent.updateClippingToRect(Rect(0, 10, 500, 1010))
      parent.requestChildFocus(rows[3], rows[3])
      parent.updateClippingToRect(Rect(0, 5_000, 500, 6_000))
      return attached(parent)
    }
    val withoutBand = run(useBand = false)
    assertThat(run(useBand = true)).isEqualTo(withoutBand).startsWith(4)
  }

  @Test
  fun childrenNotLaidOutYetDoNotStopTheBand() {
    val parent = newClippingParent()
    addRows(parent, 100)
    // Rows that were just mounted, before their layout.
    repeat(5) {
      parent.addViewWithSubviewClippingEnabled(child(200 + it, 0, 0, 0, 0), parent.allChildrenCount)
    }
    parent.updateClippingToRect(Rect(0, 0, 500, 1000))

    parent.updateClippingToRect(Rect(0, 2_000, 500, 3_000))
    parent.updateClippingToRect(Rect(0, 2_100, 500, 3_100))

    assertThat(band(parent).bandUpdateCount).isEqualTo(2)
    assertThat(attached(parent)).isEqualTo((22..31).toList())
  }

  @Test
  fun childNotLaidOutAtTheOriginOfTheRect() {
    fun run(useBand: Boolean): List<List<Int>> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      addRows(parent, 50)
      parent.addViewWithSubviewClippingEnabled(child(100, 0, 0, 0, 0), parent.allChildrenCount)
      parent.updateClippingToRect(Rect(0, 1_000, 500, 1_500))
      parent.updateClippingToRect(Rect(0, 1_010, 500, 1_510))
      // A rect that strictly contains the origin, and so the child that isn't laid out.
      parent.updateClippingToRect(Rect(-10, -10, 500, 500))
      val atOrigin = attached(parent)
      parent.updateClippingToRect(Rect(0, 2_000, 500, 2_500))
      return listOf(atOrigin, attached(parent))
    }
    val withBand = run(useBand = true)
    assertThat(withBand).isEqualTo(run(useBand = false))
    assertThat(withBand[0]).contains(100)
  }

  @Test
  fun zeroHeightRowsKeepTheBand() {
    val parent = newClippingParent()
    // Rows separated by zero-height separators.
    var id = 1
    repeat(50) { row ->
      parent.addViewWithSubviewClippingEnabled(
          child(id++, 0, row * ROW_SIZE, 500, row * ROW_SIZE + ROW_SIZE - 1),
          parent.allChildrenCount,
      )
      parent.addViewWithSubviewClippingEnabled(
          child(id++, 0, row * ROW_SIZE + ROW_SIZE - 1, 500, row * ROW_SIZE + ROW_SIZE - 1),
          parent.allChildrenCount,
      )
    }
    parent.updateClippingToRect(Rect(0, 0, 500, 500))

    for (top in listOf(100, 1_000, 1_050)) {
      parent.updateClippingToRect(Rect(0, top, 500, top + 500))
    }

    assertThat(band(parent).bandUpdateCount).isEqualTo(3)
    assertThat(attached(parent)).contains(22, 24)
  }

  /**
   * A child attached against a clipping rect the band doesn't know of, as [ReactVirtualView] can.
   */
  @Test
  fun childAddedAgainstAnotherClippingRect() {
    fun run(useBand: Boolean): List<Int> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      addRows(parent, 100)
      parent.updateClippingToRect(checkNotNull(parent.clippingRect).apply { set(0, 0, 500, 1000) })
      parent.updateClippingToRect(checkNotNull(parent.clippingRect).apply { set(0, 10, 500, 1010) })
      // The clipping rect changes without an update, then a child is attached against it.
      checkNotNull(parent.clippingRect).set(0, 5_000, 500, 6_000)
      parent.addViewWithSubviewClippingEnabled(
          child(500, 0, 5_500, 500, 5_600),
          parent.allChildrenCount,
      )
      parent.updateClippingToRect(checkNotNull(parent.clippingRect).apply { set(0, 20, 500, 1020) })
      if (useBand) {
        assertThat(band(parent).state).isNotEqualTo(ClippingBand.State.DISABLED)
      }
      return attached(parent)
    }
    assertThat(run(useBand = true)).isEqualTo(run(useBand = false))
  }

  /** A clipping view clipped out by its parent doesn't update its children when they move. */
  @Test
  fun childLaidOutWhileItsClippingViewIsDetached() {
    fun run(useBand: Boolean): List<Int> {
      clippingBandEnabled = useBand
      val outer = newClippingParent()
      val inner = ReactViewGroup(context)
      inner.id = 999
      inner.layout(0, 0, 500, 300)
      inner.removeClippedSubviews = true
      val children =
          (0 until 20).map {
            child(it + 1, 0, if (it == 0) 0 else (it - 1) * ROW_SIZE, 500, it * ROW_SIZE)
          }
      children.forEachIndexed { i, child -> inner.addViewWithSubviewClippingEnabled(child, i) }
      outer.addViewWithSubviewClippingEnabled(inner, 0)
      outer.updateClippingToRect(Rect(0, 0, 500, 1000))
      inner.updateClippingToRect(Rect(0, 0, 500, 250))
      inner.updateClippingToRect(Rect(0, 10, 500, 260))
      // The outer view scrolls away, and the inner view's first child grows meanwhile.
      outer.updateClippingToRect(Rect(0, 5_000, 500, 6_000))
      children.forEachIndexed { i, child -> child.layout(0, i * ROW_SIZE, 500, (i + 1) * ROW_SIZE) }
      outer.updateClippingToRect(Rect(0, 0, 500, 1000))
      inner.updateClippingToRect(Rect(0, 10, 500, 260))
      return attached(inner)
    }
    assertThat(run(useBand = true)).isEqualTo(run(useBand = false))
  }

  @Test
  fun childLaidOutUnderAClippingViewWithoutParent() {
    fun run(useBand: Boolean): List<Int> {
      clippingBandEnabled = useBand
      val parent = ReactViewGroup(context)
      parent.layout(0, 0, 500, 100_000)
      parent.removeClippedSubviews = true
      val rows = addRows(parent, 20)
      parent.updateClippingToRect(Rect(0, 0, 500, 300))
      rows[15].layout(0, ROW_SIZE, 500, 2 * ROW_SIZE)
      parent.updateClippingToRect(Rect(0, 10, 500, 310))
      return attached(parent)
    }
    assertThat(run(useBand = true)).isEqualTo(run(useBand = false))
  }

  /**
   * A child added without the clipping bookkeeping makes the view check every child from then on.
   */
  @Test
  fun childAddedWithoutClippingStopsTheBand() {
    fun run(useBand: Boolean): List<List<Int>> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      addRows(parent, 100)
      parent.updateClippingToRect(Rect(0, 0, 500, 1000))
      parent.updateClippingToRect(Rect(0, 10, 500, 1010))
      parent.addView(child(500, 0, 0, 10, 10))
      return (1..5).map {
        parent.updateClippingToRect(Rect(0, it * 300, 500, it * 300 + 1000))
        attached(parent)
      }
    }
    val withoutBand = run(useBand = false)
    clippingBandEnabled = true
    val parent = newClippingParent()
    assertThat(run(useBand = true)).isEqualTo(withoutBand)
    addRows(parent, 100)
    parent.updateClippingToRect(Rect(0, 0, 500, 1000))
    parent.addView(child(500, 0, 0, 10, 10))
    parent.updateClippingToRect(Rect(0, 300, 500, 1300))
    parent.updateClippingToRect(Rect(0, 600, 500, 1600))
    assertThat(band(parent).state).isEqualTo(ClippingBand.State.DISABLED)
    assertThat(band(parent).bandUpdateCount).isEqualTo(0)
  }

  /** A child that spans the others makes the band most of the children; every child is checked. */
  @Test
  fun childSpanningTheList() {
    fun run(useBand: Boolean): Pair<List<Int>, Int> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      parent.addViewWithSubviewClippingEnabled(child(5_000, 0, 0, 500, 100_000), 0)
      repeat(100) {
        parent.addViewWithSubviewClippingEnabled(
            child(it + 1, 0, it * ROW_SIZE, 500, (it + 1) * ROW_SIZE),
            it + 1,
        )
      }
      for (top in listOf(0, 10, 3_000, 6_000, 6_010)) {
        parent.updateClippingToRect(Rect(0, top, 500, top + 1000))
      }
      return attached(parent) to (parent.clippingBandForTesting?.bandUpdateCount ?: 0)
    }
    val (withoutBand, _) = run(useBand = false)
    val (withBand, bandUpdates) = run(useBand = true)
    assertThat(withBand).isEqualTo(withoutBand)
    // Near the end, the band is the spanning child and the visible rows; elsewhere, most children.
    assertThat(bandUpdates).isLessThan(5)
  }

  @Test
  fun turningClippingOffAndOnAgain() {
    fun run(useBand: Boolean): List<List<Int>> {
      clippingBandEnabled = useBand
      val parent = newClippingParent()
      addRows(parent, 50)
      parent.updateClippingToRect(Rect(0, 0, 500, 500))
      parent.updateClippingToRect(Rect(0, 100, 500, 600))
      val before = attached(parent)
      parent.removeClippedSubviews = false
      val unclipped = attached(parent)
      if (useBand) {
        assertThat(parent.clippingBandForTesting).isNull()
      }
      parent.removeClippedSubviews = true
      parent.updateClippingToRect(Rect(0, 1_000, 500, 1_500))
      parent.updateClippingToRect(Rect(0, 1_100, 500, 1_600))
      return listOf(before, unclipped, attached(parent))
    }
    assertThat(run(useBand = true)).isEqualTo(run(useBand = false))
  }

  @Test
  fun recyclingReleasesTheBand() {
    val parent = newClippingParent()
    addRows(parent, 50)
    parent.updateClippingToRect(Rect(0, 0, 500, 500))
    assertThat(parent.clippingBandForTesting).isNotNull()

    parent.recycleView()

    assertThat(parent.clippingBandForTesting).isNull()
  }

  @Test
  fun fewChildrenAreAllChecked() {
    val parent = newClippingParent()
    addRows(parent, 10)
    parent.updateClippingToRect(Rect(0, 0, 500, 300))
    parent.updateClippingToRect(Rect(0, 100, 500, 400))

    assertThat(parent.clippingBandForTesting).isNull()
    assertThat(attached(parent)).isEqualTo((2..4).toList())
  }

  private fun assertSameAttachedChildren(layout: Layout) {
    var scrolls = 0
    var bandUpdates = 0
    var bandSizes = 0L
    var children = 0L
    for (seed in 1..8) {
      val withoutBand = runSteps(layout, seed, useBand = false)
      val withBand = runSteps(layout, seed, useBand = true)
      assertThat(withBand.attached)
          .describedAs("$layout seed $seed")
          .isEqualTo(withoutBand.attached)
      scrolls += withBand.scrolls
      bandUpdates += withBand.bandUpdates
      bandSizes += withBand.bandSizes
      children += withBand.children
    }
    // Focus, animations and excluded children make some updates check every child; the band
    // applies to most of the others, and is a small part of the children. Rows out of order widen
    // it.
    assertThat(bandUpdates)
        .describedAs("$layout band updates of $scrolls scrolls")
        .isGreaterThan(scrolls / 3)
    assertThat(bandSizes * 4).describedAs("$layout band sizes vs children").isLessThan(children)
  }

  private class Steps(
      val attached: List<List<Int>>,
      val scrolls: Int,
      val bandUpdates: Int,
      val bandSizes: Long,
      val children: Long,
  )

  /**
   * Applies random changes to a list in a scroll container: scrolls and jumps, rows added at the
   * end or anywhere, removed and laid out, excluded, focused and animating children, the list
   * moving in its container, and clipping turned off and on. Returns the ids of the attached
   * children after each change.
   */
  private fun runSteps(layout: Layout, seed: Int, useBand: Boolean): Steps {
    clippingBandEnabled = useBand
    val random = Random(seed.toLong() * 31 + layout.ordinal)
    val horizontal = layout == Layout.HORIZONTAL
    val scrolling = newScrollingList(horizontal)
    val list = scrolling.list
    val piecesPerRow =
        if (layout == Layout.SORTED_PIECES || layout == Layout.CENTERED_PIECES) 3 else 1
    var nextId = 1
    var rowCount = 0

    fun layoutPiece(view: View, row: Int, piece: Int, extra: Int = 0) {
      val start = row * ROW_SIZE
      val (pieceStart, pieceEnd) =
          when {
            piece == 0 -> start to start + ROW_SIZE + extra
            layout == Layout.SORTED_PIECES -> (start + piece * 20) to (start + piece * 20 + 15)
            // Centered: the second piece is shorter and starts after the third.
            else -> (start + if (piece == 1) 30 else 10) to (start + if (piece == 1) 60 else 90)
          }
      if (horizontal) view.layout(pieceStart, 0, pieceEnd, 500)
      else view.layout(20, pieceStart, 480, pieceEnd)
    }

    fun newPiece(row: Int, piece: Int): View {
      val view = View(context)
      view.id = nextId++
      layoutPiece(view, row, piece)
      return view
    }

    fun addRow() {
      repeat(piecesPerRow) { piece ->
        list.addViewWithSubviewClippingEnabled(newPiece(rowCount, piece), list.allChildrenCount)
      }
      rowCount++
    }

    fun randomChild(): View =
        checkNotNull(
            list.getChildAtWithSubviewClippingEnabled(random.nextInt(list.allChildrenCount))
        )

    repeat(150) { addRow() }
    val attached = mutableListOf<List<Int>>()
    var scrolls = 0
    var bandUpdates = 0
    var bandSizes = 0L
    var children = 0L
    var position = 0
    // Focus and animations last a few steps, as they do in an app.
    var clearAt = Int.MAX_VALUE
    repeat(250) { step ->
      if (step >= clearAt) {
        list.focusedChild?.let { list.clearChildFocus(it) }
        for (i in 0 until list.allChildrenCount) list
            .getChildAtWithSubviewClippingEnabled(i)
            ?.clearAnimation()
        clearAt = Int.MAX_VALUE
      }
      val bandBefore = list.clippingBandForTesting
      val bandUpdatesBefore = bandBefore?.bandUpdateCount ?: 0
      when (random.nextInt(20)) {
        in 0..8 -> {
          position = (position + random.nextInt(600) - 250).coerceIn(-200, rowCount * ROW_SIZE)
          scrolling.scrollTo(position)
          scrolls++
        }
        9 -> {
          // A jump, as scrollToIndex does.
          position = random.nextInt(rowCount * ROW_SIZE)
          scrolling.scrollTo(position)
          scrolls++
        }
        10 -> addRow()
        11 -> {
          if (random.nextBoolean()) {
            // A row anywhere, sometimes out of order.
            list.addViewWithSubviewClippingEnabled(
                newPiece(random.nextInt(rowCount + 1), 0),
                random.nextInt(list.allChildrenCount + 1),
            )
          } else {
            // A row mounted before its layout, laid out on a later step.
            val view = View(context)
            view.id = nextId++
            list.addViewWithSubviewClippingEnabled(view, list.allChildrenCount)
          }
        }
        12 ->
            if (list.allChildrenCount > 1) list.removeViewWithSubviewClippingEnabled(randomChild())
        13 -> layoutPiece(randomChild(), random.nextInt(rowCount + 1), 0)
        14 -> {
          // A row grows, as when its content changes.
          val child = randomChild()
          if (horizontal) child.layout(child.left, 0, child.right + 50, 500)
          else child.layout(20, child.top, 480, child.bottom + 50)
        }
        15 -> scrolling.container.updateClippingRect(setOf(randomChild().id))
        16 -> {
          if (list.childCount > 0) {
            val child = list.getChildAt(random.nextInt(list.childCount))
            list.requestChildFocus(child, child)
            clearAt = step + 3
          }
        }
        17 -> {
          val child =
              if (list.childCount > 0 && random.nextBoolean())
                  list.getChildAt(random.nextInt(list.childCount))
              else randomChild()
          child.startAnimation(AlphaAnimation(0f, 1f).apply { duration = 1000 })
          clearAt = step + 3
        }
        18 -> {
          // The list moves in its container without a scroll.
          if (horizontal) list.layout(random.nextInt(10), 0, 1_000_000, 500)
          else list.layout(0, random.nextInt(10), 500, 1_000_000)
        }
        else -> {
          list.removeClippedSubviews = false
          list.removeClippedSubviews = true
        }
      }
      // Turning clipping off logs a soft exception for each child it attaches. Robolectric keeps
      // every log, and thousands of steps of them run the test JVM out of memory.
      ShadowLog.clear()
      val band = list.clippingBandForTesting
      // The band never finds attached children outside it, which would mean a missed invalidation.
      assertThat(band?.state)
          .describedAs("$layout seed $seed step $step")
          .isNotEqualTo(ClippingBand.State.DISABLED)
      if (
          band != null && band.bandUpdateCount > (if (band === bandBefore) bandUpdatesBefore else 0)
      ) {
        bandUpdates++
        bandSizes += band.lastBandSize
        children += list.allChildrenCount
      }
      attached.add(attached(list))
    }
    return Steps(attached, scrolls, bandUpdates, bandSizes, children)
  }

  @Test
  fun childRemovedWhileAFirstBandIsClipped() {
    for ((from, to) in listOf(1000 to 3000, 1000 to 1700)) {
      for (removed in listOf(2, 11, 12, 20, 29)) {
        val parent = newClippingParent()
        val rows = addRows(parent, 100)
        parent.updateClippingToRect(Rect(0, from, 500, from + 500))
        parent.updateClippingToRect(Rect(0, from + 10, 500, from + 510))
        // Detaching the first attached row removes another row, as a child can when it is detached.
        val firstAttached = parent.getChildAt(0)
        parent.setOnHierarchyChangeListener(
            object : ViewGroup.OnHierarchyChangeListener {
              override fun onChildViewAdded(parentView: View, child: View) = Unit

              override fun onChildViewRemoved(parentView: View, child: View) {
                if (child === firstAttached) {
                  parent.setOnHierarchyChangeListener(null)
                  parent.removeViewWithSubviewClippingEnabled(rows[removed])
                }
              }
            }
        )

        parent.updateClippingToRect(Rect(0, to, 500, to + 500))

        // Every visible row is attached.
        assertThat(attached(parent))
            .describedAs("from $from to $to, removed $removed")
            .isEqualTo(
                rows
                    .filterIndexed { i, row ->
                      i != removed && row.bottom > to && row.top < to + 500
                    }
                    .map { it.id }
            )
      }
    }
  }

  @Test
  fun aClippingMarginChecksEveryChild() {
    val parent = newClippingParent()
    addRows(parent, 50)
    parent.updateClippingToRect(Rect(0, 0, 500, 500))
    parent.updateClippingToRect(Rect(0, 1000, 500, 1500))
    parent.clippingMargin = 200
    val updates = band(parent).bandUpdateCount

    parent.updateClippingToRect(Rect(0, 1000, 500, 1500))
    parent.updateClippingToRect(Rect(0, 2000, 500, 2500))

    // Rows within 200 px of the rect stay attached.
    assertThat(attached(parent)).isEqualTo((19..27).toList())
    assertThat(band(parent).bandUpdateCount).isEqualTo(updates)

    parent.clippingMargin = 0
    parent.updateClippingToRect(Rect(0, 3000, 500, 3500))
    parent.updateClippingToRect(Rect(0, 3100, 500, 3600))

    assertThat(attached(parent)).isEqualTo((32..36).toList())
    assertThat(band(parent).bandUpdateCount).isGreaterThan(updates)
  }

  private fun addRows(parent: ReactViewGroup, count: Int): List<View> =
      (0 until count).map { i ->
        val row = child(i + 1, 0, i * ROW_SIZE, 500, (i + 1) * ROW_SIZE)
        parent.addViewWithSubviewClippingEnabled(row, i)
        row
      }

  private fun child(id: Int, left: Int, top: Int, right: Int, bottom: Int): View {
    val view = View(context)
    view.id = id
    view.layout(left, top, right, bottom)
    return view
  }

  /** A clipping view in a parent, so that its children's layout changes update it. */
  private fun newClippingParent(): ReactViewGroup {
    val host = FrameLayout(context)
    val parent = ReactViewGroup(context)
    host.addView(parent)
    parent.layout(0, 0, 100_000, 100_000)
    parent.removeClippedSubviews = true
    return parent
  }

  private fun newScrollingList(horizontal: Boolean): ScrollingList {
    val host = FrameLayout(context)
    val container = ReactViewGroup(context)
    host.addView(container)
    container.layout(0, 0, 500, 500)
    container.removeClippedSubviews = true
    val list = ReactViewGroup(context)
    if (horizontal) list.layout(0, 0, 1_000_000, 500) else list.layout(0, 0, 500, 1_000_000)
    list.removeClippedSubviews = true
    container.addViewWithSubviewClippingEnabled(list, 0)
    return ScrollingList(container, list)
  }

  private fun band(parent: ReactViewGroup): ClippingBand =
      checkNotNull(parent.clippingBandForTesting)

  private fun attached(parent: ReactViewGroup): List<Int> =
      (0 until parent.childCount).map { parent.getChildAt(it).id }

  private companion object {
    const val ROW_SIZE = 100
  }
}
