# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "json"

package = JSON.parse(File.read(File.join(__dir__, "..", "package.json")))
version = package['version']

source = { :git => 'https://github.com/facebook/react-native.git' }
if version == '1000.0.0'
  # This is an unpublished version, use the latest commit hash of the react-native repo, which we’re presumably in.
  source[:commit] = `git rev-parse HEAD`.strip if system("git rev-parse --git-dir > /dev/null 2>&1")
else
  source[:tag] = "v#{version}"
end

react_native_path = ".."

skia_enabled = ENV["RCT_ENABLE_SKIA"] == "1"
header_search_path = [
  "\"$(PODS_TARGET_SRCROOT)/ReactCommon\"",
  "\"$(PODS_ROOT)/Headers/Private/Yoga\"",
  "\"$(PODS_TARGET_SRCROOT)\"",
]

header_search_path << '"$(PODS_TARGET_SRCROOT)/skia-vendor/headers"' if skia_enabled

if ENV['USE_FRAMEWORKS']
  header_search_path = header_search_path + [
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/textlayoutmanager/platform/ios\"",
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/scrollview/platform/cxx\"",
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/scrollview/platform/ios\"",
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/textinput/platform/ios\"",
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/text/platform/cxx\"",
    "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/view/platform/cxx\"",
  ]

  if ReactNativeCoreUtils.build_rncore_from_source()
    # Stable umbrellas consumed by exported component headers.
    header_search_path = header_search_path + [
      "\"$(PODS_TARGET_SRCROOT)/react/debug\"",
      "\"$(PODS_TARGET_SRCROOT)/react/renderer/components/view\"",
      "\"$(PODS_TARGET_SRCROOT)/react/renderer/core\"",
      "\"$(PODS_TARGET_SRCROOT)/react/renderer/debug\"",
      "\"$(PODS_TARGET_SRCROOT)/react/renderer/graphics\"",
      "\"$(PODS_TARGET_SRCROOT)/react/utils\"",
    ]
  end
end

Pod::Spec.new do |s|
  s.name                   = "React-FabricComponents"
  s.version                = version
  s.summary                = "Fabric Components for React Native."
  s.homepage               = "https://reactnative.dev/"
  s.license                = package["license"]
  s.author                 = "Meta Platforms, Inc. and its affiliates"
  if skia_enabled
    s.ios.vendored_frameworks = %w[skia skparagraph skshaper skunicode_core skunicode_libgrapheme].map { |lib| "skia-vendor/ios/lib#{lib}.xcframework" }
    s.ios.frameworks = %w[CoreText CoreGraphics CoreFoundation Metal MetalKit ImageIO CoreVideo]
  end
  s.platforms              = min_supported_versions
  s.source                 = source
  s.source_files           = podspec_sources("dummyFile.cpp", "")
  s.pod_target_xcconfig = { "CLANG_CXX_LANGUAGE_STANDARD" => rct_cxx_language_standard(),
                            "DEFINES_MODULE" => "YES",
                            "HEADER_SEARCH_PATHS" => header_search_path.join(" "),
                          }

  resolve_use_frameworks(s, header_mappings_dir: "./", module_name: "React_FabricComponents")

  s.dependency "React-jsiexecutor"
  s.dependency "RCTRequired"
  s.dependency "RCTTypeSafety"
  s.dependency "ReactCommon/turbomodule/core"
  s.dependency "React-jsi"
  s.dependency "React-logger"
  s.dependency "React-Core"
  s.dependency "React-debug"
  s.dependency "React-cxxstableapi"
  s.dependency "React-featureflags"
  s.dependency "React-utils"
  s.dependency "React-runtimescheduler"
  s.dependency "React-cxxreact"
  s.dependency "Yoga"

  add_dependency(s, "React-RCTFBReactNativeSpec")
  add_dependency(s, "React-FabricImage") if skia_enabled
  add_dependency(s, "React-rendererdebug")
  add_dependency(s, "React-graphics", :additional_framework_paths => ["react/renderer/graphics/platform/ios"])
  add_dependency(s, "React-ImageManager", :additional_framework_paths => ["react/renderer/imagemanager/platform/ios"])
  add_dependency(s, "React-Fabric", :additional_framework_paths => [
    "react/renderer/components/scrollview/platform/cxx",
    "react/renderer/components/scrollview/platform/ios",
    "react/renderer/components/view/platform/cxx"
  ])

  depend_on_js_engine(s)
  add_rn_third_party_dependencies(s)
  add_rncore_dependency(s)

  s.subspec "components" do |ss|

    ss.subspec "inputaccessory" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/inputaccessory/**/*.{m,mm,cpp,h}", "react/renderer/components/inputaccessory/**/*.h")
      sss.exclude_files        = "react/renderer/components/inputaccessory/tests"
      sss.header_dir           = "react/renderer/components/inputaccessory"
    end

    ss.subspec "modal" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/modal/*.{m,mm,cpp,h}", "react/renderer/components/modal/*.h")
      sss.exclude_files        = "react/renderer/components/modal/tests"
      sss.header_dir           = "react/renderer/components/modal"
    end

    ss.subspec "safeareaview" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/safeareaview/**/*.{m,mm,cpp,h}", "react/renderer/components/safeareaview/**/*.h")
      # Exclude tests to avoid conflicts with the react-native-safe-area-context package
      sss.exclude_files        = "react/renderer/components/safeareaview/tests"
      sss.header_dir           = "react/renderer/components/safeareaview"
    end

    ss.subspec "text" do |sss|
      text_dir = "react/renderer/components/text"
      sources = ["#{text_dir}/*.{m,mm,cpp,h}", "#{text_dir}/platform/cxx/**/*.{m,mm,cpp,h}"]
      excluded = ["#{text_dir}/SkiaAndroidFonts.h"]
      if skia_enabled
        sources << "#{text_dir}/platform/skia/*.{cpp,h}"
        sss.private_header_files = "#{text_dir}/platform/skia/*.h"
      else
        excluded.concat(["#{text_dir}/SkiaSurface.cpp", "#{text_dir}/SkiaCanvas.cpp", "#{text_dir}/SkiaRasterLedger.cpp", "#{text_dir}/SkiaImagePixels.cpp", "#{text_dir}/SkiaRenderRecord.cpp"])
        sources << "#{text_dir}/platform/native/SkiaSurfaceFallback.cpp"
      end
      sss.exclude_files = excluded
      sss.source_files = podspec_sources(sources, ["#{text_dir}/*.h", "#{text_dir}/platform/cxx/**/*.h"])
      sss.header_dir           = "react/renderer/components/text"
    end

    ss.subspec "iostextinput" do |sss|
      sss.source_files         = podspec_sources(["react/renderer/components/textinput/*.{m,mm,cpp,h}",
                                  "react/renderer/components/textinput/platform/ios/**/*.{m,mm,cpp,h}"],
                                  ["react/renderer/components/textinput/*.h",
                                  "react/renderer/components/textinput/platform/ios/**/*.h"])
      sss.header_dir           = "react/renderer/components/iostextinput"
    end

    ss.subspec "switch" do |sss|
      sss.source_files         = podspec_sources(
                                  ["react/renderer/components/switch/iosswitch/**/*.{m,mm,cpp,h}"],
                                  ["react/renderer/components/switch/iosswitch/**/*.h"])
      sss.exclude_files        = "react/renderer/components/switch/iosswitch/**/MacOS*.{m,mm,cpp,h}"
      sss.header_dir           = "react/renderer/components/switch/"
    end

    ss.subspec "textinput" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/textinput/*.{m,mm,cpp,h}", "react/renderer/components/textinput/**/*.h")
      sss.header_dir           = "react/renderer/components/textinput"
    end

    ss.subspec "unimplementedview" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/unimplementedview/**/*.{m,mm,cpp,h}", "react/renderer/components/unimplementedview/**/*.h")
      sss.exclude_files        = "react/renderer/components/unimplementedview/tests"
      sss.header_dir           = "react/renderer/components/unimplementedview"
    end

    ss.subspec "virtualview" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/virtualview/**/*.{m,mm,cpp,h}", "react/renderer/components/virtualview/**/*.h")
      sss.exclude_files        = "react/renderer/components/virtualview/tests"
      sss.header_dir           = "react/renderer/components/virtualview"
    end

    # Legacy header paths for backwards compat
    ss.subspec "rncore" do |sss|
      sss.source_files         = podspec_sources("react/renderer/components/rncore/**/*.h", "react/renderer/components/rncore/**/*.h")
      sss.header_dir           = "react/renderer/components/rncore"
    end
  end

  s.subspec "textlayoutmanager" do |ss|
    ss.dependency             "React-Fabric"
    ss.source_files         = podspec_sources(["react/renderer/textlayoutmanager/platform/ios/**/*.{m,mm,cpp,h}",
                                "react/renderer/textlayoutmanager/*.{m,mm,cpp,h}"],
                                ["react/renderer/textlayoutmanager/platform/ios/**/*.h",
                                "react/renderer/textlayoutmanager/*.{h}"])
    ss.exclude_files        = "react/renderer/textlayoutmanager/tests",
                              "react/renderer/textlayoutmanager/platform/android",
                              "react/renderer/textlayoutmanager/platform/cxx"
    ss.header_dir           = "react/renderer/textlayoutmanager"
  end

  mark_as_react_native_build(s)
end
