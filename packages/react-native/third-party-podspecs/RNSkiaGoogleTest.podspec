# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

Pod::Spec.new do |s|
  s.name = 'RNSkiaGoogleTest'
  s.version = '1.18.0'
  s.summary = 'GoogleTest for the opt-in mobile Skia regression runner'
  s.homepage = 'https://github.com/google/googletest'
  s.license = { :type => 'BSD-3-Clause', :file => 'LICENSE' }
  s.authors = 'Google'
  s.source = { :git => 'https://github.com/google/googletest.git', :tag => "v#{s.version}" }
  s.platforms = { :ios => '15.1' }
  s.source_files = 'googletest/include/gtest/**/*.h', 'googletest/src/gtest-all.cc'
  s.public_header_files = 'googletest/include/gtest/**/*.h'
  s.header_mappings_dir = 'googletest/include'
  s.preserve_paths = 'googletest/src/**/*'
  s.pod_target_xcconfig = {
    'CLANG_CXX_LANGUAGE_STANDARD' => 'c++20',
    'HEADER_SEARCH_PATHS' => '"$(PODS_TARGET_SRCROOT)/googletest" "$(PODS_TARGET_SRCROOT)/googletest/include"'
  }
end
