# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

perfetto_config = get_perfetto_config()

Pod::Spec.new do |spec|
  spec.name = "perfetto"
  spec.version = perfetto_config[:version]
  spec.license = { :type => "Apache-2.0" }
  spec.homepage = "https://perfetto.dev"
  spec.summary = "The Perfetto Tracing SDK, a C++ library to record app traces that the Perfetto UI opens."
  spec.authors = "The Android Open Source Project"
  spec.source = {
    :git => perfetto_config[:git],
    :tag => "v#{perfetto_config[:version]}"
  }
  spec.pod_target_xcconfig = {
    "CLANG_CXX_LANGUAGE_STANDARD" => rct_cxx_language_standard(),
    "GCC_WARN_INHIBIT_ALL_WARNINGS" => "YES" # Disable warnings because we don't control this library
  }
  spec.platforms = min_supported_versions
  spec.libraries = "c++"
  spec.source_files = ["sdk/perfetto.h", "sdk/perfetto.cc"]
  spec.public_header_files = "sdk/perfetto.h"
end
