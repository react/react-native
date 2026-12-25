# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "json"

package = JSON.parse(File.read(File.join(__dir__, "..", "..", "..", "..", "package.json")))
version = package['version']

source = { :git => 'https://github.com/facebook/react-native.git' }
if version == '1000.0.0'
  # This is an unpublished version, use the latest commit hash of the react-native repo, which we’re presumably in.
  source[:commit] = `git rev-parse HEAD`.strip if system("git rev-parse --git-dir > /dev/null 2>&1")
else
  source[:tag] = "v#{version}"
end

header_search_paths = [
  "\"$(PODS_ROOT)/Headers/Private/Yoga\"",
]

if ENV['USE_FRAMEWORKS']
  header_search_paths << "\"$(PODS_TARGET_SRCROOT)/../../..\"" # this is needed to allow the defaultsnativemodule to access its own files
end

Pod::Spec.new do |s|
  s.name                   = "React-defaultsnativemodule"
  s.version                = version
  s.summary                = "React Native Default native modules"
  s.homepage               = "https://reactnative.dev/"
  s.license                = package["license"]
  s.author                 = "Meta Platforms, Inc. and its affiliates"
  s.platforms              = min_supported_versions
  s.source                 = source
  s.source_files           = podspec_sources("*.{cpp,h}", "*.h")
  s.header_dir             = "react/nativemodule/defaults"
  s.pod_target_xcconfig    = { "CLANG_CXX_LANGUAGE_STANDARD" => rct_cxx_language_standard(),
                               "HEADER_SEARCH_PATHS" => header_search_paths.join(' '),
                               "OTHER_CFLAGS" => "$(inherited)",
                               "DEFINES_MODULE" => "YES" }

  resolve_use_frameworks(s, header_mappings_dir: "../..", module_name: "React_defaultsnativemodule")

  s.dependency "Yoga"
  s.dependency "React-jsi"
  s.dependency "React-jsiexecutor"
  depend_on_js_engine(s)
  add_rn_third_party_dependencies(s)
  add_rncore_dependency(s)

  s.dependency "React-domnativemodule"
  s.dependency "React-microtasksnativemodule"
  s.dependency "React-idlecallbacksnativemodule"
  s.dependency "React-intersectionobservernativemodule"
  s.dependency "React-mutationobservernativemodule"
  s.dependency "React-resizeobservernativemodule"
  s.dependency "React-viewtransitionnativemodule"
  s.dependency "React-webperformancenativemodule"
  s.dependency "React-Fabric/animated"
  s.dependency "React-cxxstableapi"
  add_dependency(s, "React-Fabric")
  add_dependency(s, "React-RCTFBReactNativeSpec")
  add_dependency(s, "React-featureflags")
  add_dependency(s, "React-featureflagsnativemodule")
  add_dependency(s, "React-utils", :additional_framework_paths => ["react/utils/platform/ios"])

  mark_as_react_native_build(s)
end
