/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.assets

import android.content.Context
import android.content.res.AssetManager
import android.graphics.Typeface
import android.os.Build
import android.util.Log
import androidx.core.content.res.ResourcesCompat
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.build.ReactBuildConfig
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicReferenceArray

/**
 * Responsible for loading and caching Typeface objects.
 *
 * This will first try to load a typeface from the assets/fonts folder. If one is not found in that
 * folder, this will fallback to the best matching system typeface.
 *
 * Custom fonts support the extensions `.ttf` and `.otf` and the variants `bold`, `italic`, and
 * `bold_italic`. For example, given a font named "ExampleFontFamily", the following are supported:
 * * ExampleFontFamily.ttf (or .otf)
 * * ExampleFontFamily_bold.ttf (or .otf)
 * * ExampleFontFamily_italic.ttf (or .otf)
 * * ExampleFontFamily_bold_italic.ttf (or .otf)
 */
public class ReactFontManager {

  // Read during text layout on any thread and written by font registration from other threads.
  private val fontCache: ConcurrentHashMap<String, AssetFontFamily> = ConcurrentHashMap()
  // Font resources load on first use: reading font files at app start delays launch.
  private val customFonts: ConcurrentHashMap<String, Lazy<Typeface?>> = ConcurrentHashMap()

  /** The set of font family names that have been registered via [addCustomFont]. */
  public val customFontFamilies: Set<String>
    get() = customFonts.keys.toSet()

  public fun getTypeface(
      fontFamilyName: String,
      style: Int,
      assetManager: AssetManager?,
  ): Typeface = getTypeface(fontFamilyName, TypefaceStyle(style), assetManager)

  public fun getTypeface(
      fontFamilyName: String,
      weight: Int,
      italic: Boolean,
      assetManager: AssetManager?,
  ): Typeface = getTypeface(fontFamilyName, TypefaceStyle(weight, italic), assetManager)

  public fun getTypeface(
      fontFamilyName: String,
      style: Int,
      weight: Int,
      assetManager: AssetManager?,
  ): Typeface = getTypeface(fontFamilyName, TypefaceStyle(style, weight), assetManager)

  public fun getTypeface(
      fontFamilyName: String,
      typefaceStyle: TypefaceStyle,
      assetManager: AssetManager?,
  ): Typeface {
    val customTypeface = customFonts[fontFamilyName]?.value
    if (customTypeface != null) {
      // Apply `typefaceStyle` because custom fonts configure variants using `app:fontStyle` and
      // `app:fontWeight` in their resource XML configuration file.
      return typefaceStyle.apply(customTypeface)
    }

    val assetFontFamily = fontCache.computeIfAbsent(fontFamilyName) { AssetFontFamily() }
    val style = typefaceStyle.nearestStyle
    return assetFontFamily.getTypefaceForStyle(style)
        ?: createAssetTypeface(fontFamilyName, style, assetManager).also {
          assetFontFamily.setTypefaceForStyle(style, it)
        }
  }

  /*
   * This method allows you to load custom fonts from res/font folder as provided font family name.
   * Fonts may be one of .ttf, .otf or XML (https://developer.android.com/guide/topics/ui/look-and-feel/fonts-in-xml).
   * To support multiple font styles or weights, you must provide a font in XML format.
   *
   * ReactFontManager.getInstance().addCustomFont(this, "Srisakdi", R.font.srisakdi);
   */
  public fun addCustomFont(context: Context, fontFamily: String, fontId: Int) {
    val appContext = context.applicationContext ?: context
    customFonts[fontFamily] = lazy { ResourcesCompat.getFont(appContext, fontId) }
  }

  /**
   * Equivalent method to {@see addCustomFont(Context, String, int)} which accepts a Typeface
   * object.
   */
  public fun addCustomFont(fontFamily: String, font: Typeface?) {
    if (font != null) {
      customFonts[fontFamily] = lazyOf(font)
    }
  }

  /**
   * Add additional font family, or replace the exist one in the font memory cache.
   *
   * @see [Typeface.DEFAULT]
   * @see [Typeface.BOLD]
   * @see [Typeface.ITALIC]
   * @see [Typeface.BOLD_ITALIC]
   */
  public fun setTypeface(fontFamilyName: String, style: Int, typeface: Typeface?) {
    if (typeface != null) {
      fontCache
          .computeIfAbsent(fontFamilyName) { AssetFontFamily() }
          .setTypefaceForStyle(style, typeface)
    }
  }

  /** Responsible for normalizing style and numeric weight for backward compatibility. */
  public class TypefaceStyle {
    private val italic: Boolean
    private val weight: Int

    public constructor(weight: Int, italic: Boolean) {
      this.italic = italic
      this.weight = if (weight == ReactConstants.UNSET) NORMAL else weight
    }

    /**
     * If `weight` is supplied, it will be combined with the italic bit from `style`. Otherwise, any
     * existing weight bit in `style` will be used.
     */
    @JvmOverloads
    public constructor(style: Int, weight: Int = ReactConstants.UNSET) {
      val fixedStyle = if (style == ReactConstants.UNSET) Typeface.NORMAL else style
      italic = (fixedStyle and Typeface.ITALIC) != 0
      this.weight =
          if (weight == ReactConstants.UNSET)
              (if ((fixedStyle and Typeface.BOLD) != 0) BOLD else NORMAL)
          else weight
    }

    public val nearestStyle: Int
      get() =
          if (weight < BOLD) {
            if (italic) Typeface.ITALIC else Typeface.NORMAL
          } else {
            if (italic) Typeface.BOLD_ITALIC else Typeface.BOLD
          }

    public fun apply(typeface: Typeface?): Typeface {
      if (typeface == null || typeface === Typeface.DEFAULT) {
        val key = (weight shl 1) or (if (italic) 1 else 0)
        return defaultTypefaceCache.computeIfAbsent(key) {
          if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) {
            Typeface.create(Typeface.DEFAULT, nearestStyle)
          } else {
            Typeface.create(Typeface.DEFAULT, weight, italic)
          }
        }
      }
      return if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) {
        Typeface.create(typeface, nearestStyle)
      } else {
        Typeface.create(typeface, weight, italic)
      }
    }

    public companion object {
      public const val BOLD: Int = 700
      public const val NORMAL: Int = 400
      private val defaultTypefaceCache: ConcurrentHashMap<Int, Typeface> = ConcurrentHashMap()
    }
  }

  public companion object {

    // NOTE: Indices in `EXTENSIONS` correspond to the `TypeFace` style constants.
    private val EXTENSIONS = arrayOf("", "_bold", "_italic", "_bold_italic")
    private val FILE_EXTENSIONS = arrayOf(".ttf", ".otf")
    private const val FONTS_ASSET_PATH = "fonts/"
    // Android's default font family.
    private const val DEFAULT_FAMILY = "sans-serif"

    private val _instance = ReactFontManager()

    @JvmStatic public fun getInstance(): ReactFontManager = _instance

    private fun createAssetTypeface(
        fontFamilyName: String,
        style: Int,
        assetManager: AssetManager?,
    ): Typeface {
      if (assetManager != null) {
        val extension = EXTENSIONS[style]
        for (fileExtension in FILE_EXTENSIONS) {
          val fileName = "$FONTS_ASSET_PATH$fontFamilyName$extension$fileExtension"
          try {
            return Typeface.createFromAsset(assetManager, fileName)
          } catch (e: RuntimeException) {
            // If the typeface asset does not exist, try another extension.
            continue
          }
        }
      }

      val typeface = Typeface.create(fontFamilyName, style)
      // Like RCTLogInfo on iOS, only log in debug builds.
      if (ReactBuildConfig.DEBUG) {
        // Typeface.create returns the default typeface for unknown family names.
        if (fontFamilyName != DEFAULT_FAMILY && typeface == Typeface.defaultFromStyle(style)) {
          Log.i(ReactConstants.TAG, "Unrecognized font family '$fontFamilyName'")
        }
      }
      return typeface
    }
  }

  /** Responsible for caching typefaces for each custom font family. */
  private class AssetFontFamily {
    private val typefaces: AtomicReferenceArray<Typeface?> = AtomicReferenceArray(4)

    fun getTypefaceForStyle(style: Int): Typeface? =
        if (style in 0 until 4) typefaces.get(style) else null

    fun setTypefaceForStyle(style: Int, typeface: Typeface?) {
      if (style in 0 until 4) {
        typefaces.set(style, typeface)
      }
    }
  }
}
