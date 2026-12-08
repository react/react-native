# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

Pod::Spec.new do |s|
  s.name = 'React-SkiaTests'
  s.version = '0.0.1'
  s.summary = 'Opt-in iOS regression tests for the Skia Fabric backend'
  s.homepage = 'https://github.com/suransea/react-native'
  s.license = { :type => 'MIT', :file => 'LICENSE' }
  s.authors = 'React Native contributors'
  s.source = { :git => 'https://github.com/suransea/react-native.git', :branch => 'skia-renderer' }
  s.platforms = { :ios => '15.1' }
  s.dependency 'React-Fabric'
  s.dependency 'React-FabricComponents'
  s.dependency 'React-FabricImage'
  s.dependency 'Yoga'
  s.dependency 'RNSkiaGoogleTest', '1.18.0'
  s.pod_target_xcconfig = {
    'CLANG_CXX_LANGUAGE_STANDARD' => 'c++20',
    'GCC_PREPROCESSOR_DEFINITIONS' => '$(inherited) RN_BUILDING=1',
    'HEADER_SEARCH_PATHS' => '$(inherited) "$(PODS_TARGET_SRCROOT)/ReactCommon" "$(PODS_ROOT)/Headers/Private/Yoga"'
  }
  s.test_spec 'Regression' do |tests|
    tests.requires_app_host = true
    # Fabric's Release ABI omits debug-only virtual methods.
    tests.pod_target_xcconfig = {
      'OTHER_CPLUSPLUSFLAGS[config=Release]' => '$(inherited) -DNDEBUG'
    }
    tests.dependency 'React-RCTImage'
    tests.dependency 'React-RCTFabric'
    tests.source_files = 'ReactCommon/react/renderer/components/text/tests/Skia*Test.{cpp,h}',
                         'React/Tests/Fabric/RCTSkia*Tests.mm'
    tests.frameworks = 'XCTest', 'UIKit'
  end
end
