/**
 * This source code is licensed under the MIT license found in the LICENSE file in the root
 * directory of this source tree.
 */
package com.facebook.react.fabric;

import android.content.Context;
import android.content.res.Resources;
import android.util.TypedValue;
import androidx.annotation.Nullable;
import androidx.core.content.res.FontResourcesParserCompat;
import com.facebook.proguard.annotations.DoNotStrip;
import com.facebook.react.common.annotations.FrameworkAPI;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;
import org.xmlpull.v1.XmlPullParserException;

/** Font file sources corresponding to ReactFontManager's resource and asset families. */
@DoNotStrip
@FrameworkAPI
public final class SkiaFonts {
  private static final String[] SUFFIXES = {"", "_bold", "_italic", "_bold_italic"};
  private static final Map<String, ResourceFont> registered = new HashMap<>();
  private static @Nullable Context application;
  private static Set<String> assets = Collections.emptySet();

  private SkiaFonts() {}

  private static final class ResourceFont {
    final Resources resources;
    final int id;

    ResourceFont(Resources resources, int id) {
      this.resources = resources;
      this.id = id;
    }
  }

  static synchronized void initialize(Context context) {
    if (application == context) return;
    application = context;
    try {
      String[] names = context.getAssets().list("fonts");
      assets = names == null ? Collections.emptySet() : new HashSet<>(Arrays.asList(names));
    } catch (IOException ignored) {
      assets = Collections.emptySet();
    }
    invalidateFamilies();
  }

  public static synchronized void register(String family, Resources resources, int id) {
    ResourceFont old = registered.get(family);
    if (old != null && old.resources == resources && old.id == id) return;
    registered.put(family, new ResourceFont(resources, id));
    if (application != null) invalidateFamilies();
  }

  public static synchronized void removeResource(String family) {
    if (registered.remove(family) != null && application != null) invalidateFamilies();
  }

  @DoNotStrip
  private static final class File {
    final @Nullable Resources resources;
    final int resourceId;
    final @Nullable String assetName;
    final int collectionIndex;

    File(@Nullable Resources resources, int id, @Nullable String asset, int index) {
      this.resources = resources;
      resourceId = id;
      assetName = asset;
      collectionIndex = index;
    }

    @DoNotStrip
    private int index() {
      return collectionIndex;
    }

    @DoNotStrip
    private @Nullable byte[] read() {
      Context app = application;
      if (app == null) return null;
      try (InputStream input =
          resources != null
              ? resources.openRawResource(resourceId)
              : app.getAssets().open("fonts/" + assetName)) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[16384];
        int count;
        while ((count = input.read(buffer)) != -1) out.write(buffer, 0, count);
        return out.toByteArray();
      } catch (IOException | Resources.NotFoundException ignored) {
        return null;
      }
    }
  }

  @DoNotStrip
  private static synchronized File[] files(String family) {
    java.util.ArrayList<File> result = new java.util.ArrayList<>();
    ResourceFont res = registered.get(family);
    if (res != null) {
      TypedValue value = new TypedValue();
      res.resources.getValue(res.id, value, true);
      if (value.string != null && value.string.toString().endsWith(".xml")) {
        try (android.content.res.XmlResourceParser xml = res.resources.getXml(res.id)) {
          FontResourcesParserCompat.FamilyResourceEntry entry =
              FontResourcesParserCompat.parse(xml, res.resources);
          if (entry instanceof FontResourcesParserCompat.FontFamilyFilesResourceEntry) {
            for (FontResourcesParserCompat.FontFileResourceEntry f :
                ((FontResourcesParserCompat.FontFamilyFilesResourceEntry) entry).getEntries()) {
              if (f.getResourceId() != 0)
                result.add(new File(res.resources, f.getResourceId(), null, f.getTtcIndex()));
            }
          }
        } catch (IOException | XmlPullParserException | Resources.NotFoundException ignored) {
          // Leave unavailable sources to the platform fallback font manager.
        }
      } else {
        result.add(new File(res.resources, res.id, null, 0));
      }
    } else {
      for (String suffix : SUFFIXES) {
        for (String ext : new String[] {".ttf", ".otf"}) {
          String name = family + suffix + ext;
          if (assets.contains(name)) {
            result.add(new File(null, 0, name, 0));
            break;
          }
        }
      }
    }
    return result.toArray(new File[0]);
  }

  private static void invalidateFamilies() {
    Set<String> names = new HashSet<>(registered.keySet());
    for (String asset : assets) {
      if (!asset.endsWith(".ttf") && !asset.endsWith(".otf")) continue;
      String name = asset.substring(0, asset.length() - 4);
      names.add(name);
      for (int i = SUFFIXES.length - 1; i > 0; i--) {
        if (name.endsWith(SUFFIXES[i])) {
          names.add(name.substring(0, name.length() - SUFFIXES[i].length()));
          break;
        }
      }
    }
    updateFamilies(names.toArray(new String[0]));
  }

  private static native void updateFamilies(String[] names);
}
