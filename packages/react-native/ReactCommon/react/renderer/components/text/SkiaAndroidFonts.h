/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#ifdef __ANDROID__

#include "SkiaSurface.h"
#include <fbjni/fbjni.h>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "include/core/SkData.h"
#include "include/core/SkFontMgr.h"
#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/TypefaceFontProvider.h"

namespace facebook::react::skia {

class JavaFontFile : public jni::JavaClass<JavaFontFile> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaFonts$File;";
};

// Registrations change infrequently. Each layout thread keeps its own mutable
// paragraph caches, while the immutable decoded typefaces are shared.
class AndroidFonts : public jni::JavaClass<AndroidFonts> {
  using Faces = std::vector<sk_sp<SkTypeface>>;
  struct Family {
    std::once_flag load;
    Faces faces;
  };
  using Catalog = std::unordered_map<std::string, std::shared_ptr<Family>>;
  inline static std::shared_ptr<Catalog> catalog;

  static void updateFamilies(jni::alias_ref<jclass>, jni::alias_ref<jni::JArrayClass<jstring>> names)
  {
    auto next = std::make_shared<Catalog>();
    for (size_t i = 0; i < names->size(); ++i) {
      next->emplace(names->getElement(i)->toStdString(), std::make_shared<Family>());
    }
    std::atomic_store(&catalog, std::move(next));
    notifyFontChange();
  }

  static Faces loadFiles(const std::string &name, const SkFontMgr &manager)
  {
    jni::ThreadScope thread;
    static auto files =
        javaClassStatic()->getStaticMethod<jni::JArrayClass<JavaFontFile::javaobject>(jni::alias_ref<jni::JString>)>(
            "files");
    static auto read = JavaFontFile::javaClassStatic()->getMethod<jni::JArrayByte()>("read");
    static auto index = JavaFontFile::javaClassStatic()->getMethod<jint()>("index");
    auto list = files(javaClassStatic(), jni::make_jstring(name));
    Faces faces;
    for (size_t i = 0; i < list->size(); ++i) {
      auto file = list->getElement(i);
      auto bytes = read(file);
      if (!bytes || !bytes->size())
        continue;
      auto data = SkData::MakeUninitialized(bytes->size());
      bytes->getRegion(0, bytes->size(), static_cast<jbyte *>(data->writable_data()));
      auto face = manager.makeFromData(std::move(data), index(file));
      if (face)
        faces.push_back(std::move(face));
    }
    return faces;
  }

 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaFonts;";
  static void registerNatives()
  {
    JavaFontFile::javaClassStatic();
    javaClassStatic()->registerNatives({makeNativeMethod("updateFamilies", updateFamilies)});
  }

  struct PreparedFamilies {
    std::shared_ptr<Catalog> previous;
    sk_sp<::skia::textlayout::TypefaceFontProvider> provider;
    std::unordered_set<std::string> installed;
  };

  static void
  prepare(const AttributedString &text, ::skia::textlayout::FontCollection &fonts, const SkFontMgr &systemFonts, PreparedFamilies &families)
  {
    namespace para = ::skia::textlayout;
    auto &[previous, provider, installed] = families;
    auto current = std::atomic_load(&catalog);
    if (!current)
      return;
    if (previous != current) {
      previous = current;
      installed.clear();
      provider = sk_make_sp<para::TypefaceFontProvider>();
      fonts.setAssetFontManager(provider);
      fonts.clearCaches();
    }
    for (const auto &fragment : text.getFragments()) {
      const auto &name = fragment.textAttributes.fontFamily;
      if (name.empty())
        continue;
      auto it = current->find(name);
      if (it == current->end() || !installed.insert(name).second)
        continue;
      auto &family = *it->second;
      std::call_once(family.load, [&] { family.faces = loadFiles(name, systemFonts); });
      for (const auto &face : family.faces)
        provider->registerTypeface(face, SkString(name));
      if (!family.faces.empty())
        fonts.clearCaches();
    }
  }
};

} // namespace facebook::react::skia

#endif // __ANDROID__
