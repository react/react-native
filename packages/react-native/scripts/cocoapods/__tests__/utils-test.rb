# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "test/unit"
require_relative "../utils.rb"
require_relative "../rncore.rb"
require_relative "./test_utils/PodMock.rb"
require_relative "./test_utils/InstallerMock.rb"
require_relative "./test_utils/EnvironmentMock.rb"
require_relative "./test_utils/SysctlCheckerMock.rb"
require_relative "./test_utils/FileMock.rb"
require_relative "./test_utils/systemUtils.rb"
require_relative "./test_utils/PathnameMock.rb"
require_relative "./test_utils/TargetDefinitionMock.rb"
require_relative "./test_utils/XcodeprojMock.rb"
require_relative "./test_utils/XcodebuildMock.rb"
require_relative "./test_utils/SpecMock.rb"
require_relative "./test_utils/InstallerMock.rb"

class UtilsTests < Test::Unit::TestCase
    def setup
        @base_path = "~/app/ios"
        Pathname.pwd!(@base_path)
    end

    def teardown
        FileMock.reset()
        Pod::UI.reset()
        Pathname.reset()
        Pod::Config.reset()
        SysctlChecker.reset()
        Environment.reset()
        Xcodeproj::Plist.reset()
        XcodebuildMock.reset()
        ReactNativeCoreUtils.class_variable_set(:@@build_from_source, true)
        ENV['RCT_NEW_ARCH_ENABLED'] = '0'
        ENV['USE_FRAMEWORKS'] = nil
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = nil
        ENV['RCT_REMOVE_LEGACY_COMPONENT_INTEROP'] = nil
        ENV['RN_STRICT_API'] = nil
        ENV['RN_ALLOW_FRAMEWORKS'] = nil
        ENV['RCT_ENABLE_PERFETTO'] = nil
        system_reset_commands
        $RN_PLATFORMS = nil
    end

    # ===================== #
    # TEST - localFileUri   #
    # ===================== #

    def test_localFileUri_whenPathContainsUnicode_returnsEscapedFileUri
        # Arrange
        path = "/tmp/rn-unicode/💻dev/React-Core-prebuilt.tar.gz"

        # Act
        result = ReactNativePodsUtils.local_file_uri(path)

        # Assert
        assert_equal("file:///tmp/rn-unicode/%F0%9F%92%BBdev/React-Core-prebuilt.tar.gz", result)
    end

    def test_localFileUri_whenPathContainsSpaces_returnsEscapedFileUri
        # Arrange
        path = "/tmp/rn space/React Core.tar.gz"

        # Act
        result = ReactNativePodsUtils.local_file_uri(path)

        # Assert
        assert_equal("file:///tmp/rn%20space/React%20Core.tar.gz", result)
    end

    def test_localFileUri_whenPathContainsOnlyAscii_returnsFileUri
        # Arrange
        path = "/tmp/rn-ascii/React-Core-prebuilt.tar.gz"

        # Act
        result = ReactNativePodsUtils.local_file_uri(path)

        # Assert
        assert_equal("file:///tmp/rn-ascii/React-Core-prebuilt.tar.gz", result)
    end

    def test_localFileUri_whenPathContainsUnicode_withoutEscapingUriFileBuildRaises
        # Arrange
        path = "/tmp/rn-unicode/💻dev/React-Core-prebuilt.tar.gz"

        # Act & Assert
        assert_raise(URI::InvalidComponentError) do
            URI::File.build(path: path).to_s
        end
    end

    # ======================= #
    # TEST - warnIfNotOnArm64 #
    # ======================= #

    def test_warnIfNotOnArm64_whenSysctlReturnsNot1_printsNothing
        # Arrange
        SysctlChecker.set_call_sysctl_arm64_return_value(23)
        Environment.set_ruby_platform("something")

        # Act
        ReactNativePodsUtils.warn_if_not_on_arm64()

        # Assert
        assert_equal([], Pod::UI.collected_messages)
        assert_equal([], Pod::UI.collected_warns)

    end

    def test_warnIfNotOnArm64_whenSysctlReturns1AndRubyIncludeArm64_printsNothing
        # Arrange
        SysctlChecker.set_call_sysctl_arm64_return_value(1)
        Environment.set_ruby_platform("arm64-darwin21")

        # Act
        ReactNativePodsUtils.warn_if_not_on_arm64()

        # Assert
        assert_equal([], Pod::UI.collected_messages)
        assert_equal([], Pod::UI.collected_warns)
    end

    def test_warnIfNotOnArm64_whenSysctlReturns1AndRubyNotIncludeArm64_warns
        # Arrange
        SysctlChecker.set_call_sysctl_arm64_return_value(1)
        Environment.set_ruby_platform("something else")

        # Act
        ReactNativePodsUtils.warn_if_not_on_arm64()

        # Assert
        assert_equal([], Pod::UI.collected_messages)
        assert_equal([
            'Do not use "pod install" from inside Rosetta2 (x86_64 emulation on arm64).',
            ' - Emulated x86_64 is slower than native arm64',
            ' - May result in mixed architectures in rubygems (eg: ffi_c.bundle files may be x86_64 with an arm64 interpreter)',
            'Run "env /usr/bin/arch -arm64 /bin/bash --login" then try again.',
        ], Pod::UI.collected_warns)
    end

    # ====================== #
    # TEST - getDefaultFlags #
    # ====================== #
    def test_getDefaultFlag_whenOldArchitecture()
        # Arrange
        ENV['RCT_NEW_ARCH_ENABLED'] = '0'

        # Act
        flags = ReactNativePodsUtils.get_default_flags()

        # Assert
        assert_equal({
            :fabric_enabled => false,
            :hermes_enabled => true,
        }, flags)
    end

    def test_getDefaultFlag_whenNewArchitecture()
        # Arrange
        ENV['RCT_NEW_ARCH_ENABLED'] = '1'

        # Act
        flags = ReactNativePodsUtils.get_default_flags()

        # Assert
        assert_equal({
            :fabric_enabled => true,
            :hermes_enabled => true,
        }, flags)
    end

    # ============== #
    # TEST - has_pod #
    # ============== #
    def test_hasPod_whenInstallerDoesNotHavePod_returnFalse
        # Arrange
        installer = InstallerMock.new(PodsProjectMock.new([], {"other_pod" => {}}))

        # Act
        result = ReactNativePodsUtils.has_pod(installer, "some_pod")

        # Assert
        assert_equal(false, result)

    end

    def test_hasPod_whenInstallerHasPod_returnTrue
        # Arrange
        installer = InstallerMock.new(PodsProjectMock.new([], {"some_pod" => {}}))

        # Act
        result = ReactNativePodsUtils.has_pod(installer, "some_pod")

        # Assert
        assert_equal(true, result)
    end

    # ======================================================== #
    # Test -  Set GCC Preprocessor Definition for React-hermes #
    # ======================================================== #

    def test_SetGCCPreprocessorDefinitionForHermes_itSetsThePreprocessorForDebug
        # Arrange
        react_hermes_name = "React-hermes"
        react_core_name = "React-Core"
        hermes_engine_name = "hermes-engine"

        react_hermes_debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        react_hermes_release_config = BuildConfigurationMock.new("Release", {}, is_debug: false)
        react_hermes_debug_config_rename = BuildConfigurationMock.new("Development", {}, is_debug: true)
        react_hermes_release_config_rename = BuildConfigurationMock.new("Production", {}, is_debug: false)
        react_hermes_target = TargetMock.new(react_hermes_name, [react_hermes_debug_config, react_hermes_release_config, react_hermes_debug_config_rename, react_hermes_release_config_rename])

        react_core_debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        react_core_release_config = BuildConfigurationMock.new("Release", {}, is_debug: false)
        react_core_debug_config_rename = BuildConfigurationMock.new("Development", {}, is_debug: true)
        react_core_release_config_rename = BuildConfigurationMock.new("Production", {}, is_debug: false)
        react_core_target = TargetMock.new(react_core_name, [react_core_debug_config, react_core_release_config, react_core_debug_config_rename, react_core_release_config_rename])

        hermes_engine_debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        hermes_engine_release_config = BuildConfigurationMock.new("Release", {}, is_debug: false)
        hermes_engine_debug_config_rename = BuildConfigurationMock.new("Development", {}, is_debug: true)
        hermes_engine_release_config_rename = BuildConfigurationMock.new("Production", {}, is_debug: false)
        hermes_engine_target = TargetMock.new(hermes_engine_name, [hermes_engine_debug_config, hermes_engine_release_config, hermes_engine_debug_config_rename, hermes_engine_release_config_rename])

        installer = InstallerMock.new(
          :pod_target_installation_results => {
            react_hermes_name => TargetInstallationResultMock.new(react_hermes_target, react_hermes_target),
            react_core_name => TargetInstallationResultMock.new(react_core_target, react_core_target),
            hermes_engine_name => TargetInstallationResultMock.new(hermes_engine_target, hermes_engine_target),
          }
        )

        # Act
        ReactNativePodsUtils.set_gcc_preprocessor_definition_for_React_hermes(installer)

        # Assert
        build_setting = "GCC_PREPROCESSOR_DEFINITIONS"
        expected_value = "$(inherited) HERMES_ENABLE_DEBUGGER=1"
        assert_equal(expected_value, react_hermes_debug_config.build_settings[build_setting])
        assert_nil(react_hermes_release_config.build_settings[build_setting])
        assert_equal(expected_value, react_hermes_debug_config_rename.build_settings[build_setting])
        assert_nil(react_hermes_release_config_rename.build_settings[build_setting])

        assert_nil(react_core_debug_config.build_settings[build_setting])
        assert_nil(react_core_release_config.build_settings[build_setting])
        assert_nil(react_core_debug_config_rename.build_settings[build_setting])
        assert_nil(react_core_release_config_rename.build_settings[build_setting])

        assert_equal(expected_value, hermes_engine_debug_config.build_settings[build_setting])
        assert_nil(hermes_engine_release_config.build_settings[build_setting])
        assert_equal(expected_value, hermes_engine_debug_config_rename.build_settings[build_setting])
        assert_nil(hermes_engine_release_config_rename.build_settings[build_setting])
    end

    # ================= #
    # Test - Fix Config #
    # ================= #

    def test_fixLibrarySearchPath_whenThereIsNoSearchPaths_doNothing
        # Arrange
        buildConfig = BuildConfigurationMock.new("Debug")

        # Act
        ReactNativePodsUtils.fix_library_search_path(buildConfig)

        # Assert
        assert_nil(buildConfig.build_settings["LIBRARY_SEARCH_PATHS"])
    end

    def test_fixLibrarySearchPath_whenThereAreSearchPathsAndSwiftUnescaped_removesSwift5_5
        # Arrange
        buildConfig = BuildConfigurationMock.new("Debug", {"LIBRARY_SEARCH_PATHS" => [
            "$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)",
            "\"$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)\"",
            "$(SDKROOT)/usr/lib/swift"
        ]})

        # Act
        ReactNativePodsUtils.fix_library_search_path(buildConfig)

        # Assert
        assert_equal(["$(SDKROOT)/usr/lib/swift"], buildConfig.build_settings["LIBRARY_SEARCH_PATHS"])
    end

    def test_fixLibrarySearchPath_whenThereAreSearchPathsAndSwiftEscaped_removesSwift5_5
        # Arrange
        buildConfig = BuildConfigurationMock.new("Debug", {"LIBRARY_SEARCH_PATHS" => [
            "$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)",
            "\"$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)\"",
            "another/path",
            "\"$(SDKROOT)/usr/lib/swift\""
        ]})

        # Act
        ReactNativePodsUtils.fix_library_search_path(buildConfig)

        # Assert
        assert_equal(["another/path", "\"$(SDKROOT)/usr/lib/swift\""], buildConfig.build_settings["LIBRARY_SEARCH_PATHS"])
    end

    def test_fixLibrarySearchPath_whenThereAreSearchPathsAndNoSwift_removesSwift5_5AndAddsSwiftAsFirst
        # Arrange
        buildConfig = BuildConfigurationMock.new("Debug", {"LIBRARY_SEARCH_PATHS" => [
            "another/path"
        ]})

        # Act
        ReactNativePodsUtils.fix_library_search_path(buildConfig)

        # Assert
        assert_equal(["$(SDKROOT)/usr/lib/swift", "another/path"], buildConfig.build_settings["LIBRARY_SEARCH_PATHS"])
    end

    # ============================== #
    # Test - Fix Library Search Path #
    # ============================== #

    def test_fixLibrarySearchPaths_correctlySetsTheSearchPathsForAllProjects
        first_target = prepare_target("FirstTarget")
        second_target = prepare_target("SecondTarget")
        third_target = prepare_target("ThirdTarget")
        user_project_mock = UserProjectMock.new("/a/path", [
                prepare_config("Debug"),
                prepare_config("Release"),
            ],
            :native_targets => [
                first_target,
                second_target
            ]
        )
        pods_projects_mock = PodsProjectMock.new([], {"hermes-engine" => {}}, :native_targets => [
            third_target
        ])
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.fix_library_search_paths(installer)

        # Assert
        user_project_mock.build_configurations.each do |config|
            assert_equal([
                "$(SDKROOT)/usr/lib/swift", "another/path"
            ], config.build_settings["LIBRARY_SEARCH_PATHS"])
        end

        user_project_mock.native_targets.each do |target|
            target.build_configurations.each do |config|
                assert_equal([
                    "$(SDKROOT)/usr/lib/swift", "another/path"
                ], config.build_settings["LIBRARY_SEARCH_PATHS"])
            end
        end

        pods_projects_mock.native_targets.each do |target|
            target.build_configurations.each do |config|
                assert_equal([
                    "$(SDKROOT)/usr/lib/swift", "another/path"
                ], config.build_settings["LIBRARY_SEARCH_PATHS"])
            end
        end

        assert_equal(1, user_project_mock.save_invocation_count)
        assert_equal(1, pods_projects_mock.save_invocation_count)
    end

    # ===================================== #
    # Test - Apply Xcode14 React-Core patch #
    # ===================================== #

    def test_turnOffResourceBundleReactCore_correctlyAppliesPatch
        # Arrange
        react_core_target = TargetMock.new('React-Core')
        react_core_target_native_target = react_core_target
        react_core_debug_config = prepare_Code_Signing_build_configuration("Debug", "YES")
        react_core_release_config = prepare_Code_Signing_build_configuration("Release", "YES")

        hermes_engine_target = TargetMock.new('hermes-engine')
        hermes_engine_target_native_target = hermes_engine_target
        hermes_engine_debug_config = prepare_Code_Signing_build_configuration("Debug", "NO")
        hermes_engine_release_config = prepare_Code_Signing_build_configuration("Release", "NO")

        assets_target = TargetMock.new('assets')
        assets_target_native_target = assets_target
        assets_debug_config = prepare_Code_Signing_build_configuration("Debug", "YES")
        assets_release_config = prepare_Code_Signing_build_configuration("Release", "YES")

        installer = InstallerMock.new(pod_target_installation_results: {
            'React-Core':
                TargetInstallationResultMock.new(
                    react_core_target,
                    react_core_target_native_target,
                    [TargetMock.new('React-Core',[react_core_debug_config, react_core_release_config])]
                ),
            'hermes-engine':
                TargetInstallationResultMock.new(
                    hermes_engine_target,
                    hermes_engine_target_native_target,
                    [TargetMock.new('hermes-engine',[hermes_engine_debug_config, hermes_engine_release_config])]
                ),
            'assets':
                TargetInstallationResultMock.new(
                    assets_target,
                    assets_target_native_target,
                    [TargetMock.new('assets',[assets_debug_config, assets_release_config])]
                ),
        })

        # Act
        ReactNativePodsUtils.turn_off_resource_bundle_react_core(installer)

        # Assert
        # these must have changed
        assert_equal("NO", react_core_debug_config.build_settings["CODE_SIGNING_ALLOWED"])
        assert_equal("NO", react_core_release_config.build_settings["CODE_SIGNING_ALLOWED"])
        # these needs to stay the same
        assert_equal("NO", hermes_engine_debug_config.build_settings["CODE_SIGNING_ALLOWED"])
        assert_equal("NO", hermes_engine_release_config.build_settings["CODE_SIGNING_ALLOWED"])
        assert_equal("YES", assets_debug_config.build_settings["CODE_SIGNING_ALLOWED"])
        assert_equal("YES", assets_release_config.build_settings["CODE_SIGNING_ALLOWED"])
    end

    def test_updateOSDeploymentTarget_updatesNativeAndResourceBundleTargets
        minimum = Helpers::Constants.min_ios_version_supported
        higher_version = (minimum.to_f + 1).to_s
        native_target = TargetMock.new('ExamplePod', [
            BuildConfigurationMock.new('Debug', {'IPHONEOS_DEPLOYMENT_TARGET' => '9.0'}),
            BuildConfigurationMock.new('Release', {'IPHONEOS_DEPLOYMENT_TARGET' => higher_version}),
        ])
        resource_bundle = TargetMock.new('ExampleResources', [
            BuildConfigurationMock.new('Debug', {'IPHONEOS_DEPLOYMENT_TARGET' => '9.0'}),
            BuildConfigurationMock.new('Release', {'IPHONEOS_DEPLOYMENT_TARGET' => '12.4'}),
        ])
        other_resource_bundle = TargetMock.new('OtherResources', [
            BuildConfigurationMock.new('Debug'),
            BuildConfigurationMock.new('Release', {'IPHONEOS_DEPLOYMENT_TARGET' => higher_version}),
        ])
        installer = InstallerMock.new(pod_target_installation_results: {
            'ExamplePod' => TargetInstallationResultMock.new(
                native_target, native_target, [resource_bundle, other_resource_bundle]
            ),
        })

        ReactNativePodsUtils.updateOSDeploymentTarget(installer)

        [
            [native_target, [minimum, higher_version]],
            [resource_bundle, [minimum, minimum]],
            [other_resource_bundle, [minimum, higher_version]],
        ].each do |target, expected_versions|
            assert_equal(expected_versions, target.build_configurations.map do |config|
                config.build_settings['IPHONEOS_DEPLOYMENT_TARGET']
            end, target.name)
        end
    end

    # ================================= #
    # Test - Apply Mac Catalyst Patches #
    # ================================= #

    def test_applyMacCatalystPatches_correctlyAppliesNecessaryPatches
        first_target = prepare_target("FirstTarget")
        second_target = prepare_target("SecondTarget")
        third_target = prepare_target("ThirdTarget", "com.apple.product-type.bundle")
        user_project_mock = UserProjectMock.new("/a/path", [
                prepare_config("Debug"),
                prepare_config("Release"),
            ],
            :native_targets => [
                first_target,
                second_target
            ]
        )
        pods_projects_mock = PodsProjectMock.new([third_target], {"hermes-engine" => {}}, :native_targets => [])
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.apply_mac_catalyst_patches(installer)

        # Assert
        first_target.build_configurations.each do |config|
          assert_nil(config.build_settings["CODE_SIGN_IDENTITY[sdk=macosx*]"])
        end

        second_target.build_configurations.each do |config|
          assert_nil(config.build_settings["CODE_SIGN_IDENTITY[sdk=macosx*]"])
        end

        third_target.build_configurations.each do |config|
          assert_equal("-", config.build_settings["CODE_SIGN_IDENTITY[sdk=macosx*]"])
        end

        user_project_mock.native_targets.each do |target|
            target.build_configurations.each do |config|
                assert_equal("YES", config.build_settings["DEAD_CODE_STRIPPING"])
                assert_equal("YES", config.build_settings["PRESERVE_DEAD_CODE_INITS_AND_TERMS"])
                assert_equal(["$(SDKROOT)/usr/lib/swift", "$(SDKROOT)/System/iOSSupport/usr/lib/swift", "$(inherited)"], config.build_settings["LIBRARY_SEARCH_PATHS"])
            end
        end

        assert_equal(1, user_project_mock.save_invocation_count)
    end

    # ============================================ #
    # Test - Set legacy interop removal flags      #
    # ============================================ #

    def legacy_interop_installer_mock(user_project_mock)
        return InstallerMock.new(
            PodsProjectMock.new([], {"hermes-engine" => {}}),
            [AggregatedProjectMock.new(user_project_mock)]
        )
    end

    def assert_legacy_interop_flags(user_project_mock, module_interop:, component_interop:)
        user_project_mock.build_configurations.each do |config|
            ["OTHER_CFLAGS", "OTHER_CPLUSPLUSFLAGS"].each do |key|
                setting = config.build_settings[key]
                assert_equal(module_interop, setting.include?("-DRCT_REMOVE_LEGACY_MODULE_INTEROP=1"))
                assert_equal(component_interop, setting.include?("-DRCT_REMOVE_LEGACY_COMPONENT_INTEROP=1"))
            end
        end
    end

    def test_setLegacyInteropRemovalFlags_whenFlagsAreUnset_doesNotAddFlags
        # Arrange
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)

        # Act
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Assert
        assert_legacy_interop_flags(user_project_mock, module_interop: false, component_interop: false)
        assert_equal([], Pod::UI.collected_warns)
    end

    def test_setLegacyInteropRemovalFlags_whenModuleInteropIsEnabled_addsOnlyThatFlag
        # Arrange
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)

        # Act
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Assert
        assert_legacy_interop_flags(user_project_mock, module_interop: true, component_interop: false)
    end

    def test_setLegacyInteropRemovalFlags_whenComponentInteropIsEnabled_addsOnlyThatFlag
        # Arrange
        ENV['RCT_REMOVE_LEGACY_COMPONENT_INTEROP'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)

        # Act
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Assert
        assert_legacy_interop_flags(user_project_mock, module_interop: false, component_interop: true)
    end

    def test_setLegacyInteropRemovalFlags_whenBothAreEnabled_addsBothFlags
        # Arrange
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = '1'
        ENV['RCT_REMOVE_LEGACY_COMPONENT_INTEROP'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)

        # Act
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Assert
        assert_legacy_interop_flags(user_project_mock, module_interop: true, component_interop: true)
        assert_equal([], Pod::UI.collected_warns)
    end

    def test_setLegacyInteropRemovalFlags_whenDisabled_removesPreviouslyAddedFlags
        # Arrange
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = '1'
        ENV['RCT_REMOVE_LEGACY_COMPONENT_INTEROP'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Act
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = '0'
        ENV['RCT_REMOVE_LEGACY_COMPONENT_INTEROP'] = '0'
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: true)

        # Assert
        assert_legacy_interop_flags(user_project_mock, module_interop: false, component_interop: false)
    end

    def test_setLegacyInteropRemovalFlags_whenEnabledWithPrebuiltRNCore_warns
        # Arrange
        ENV['RCT_REMOVE_LEGACY_MODULE_INTEROP'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        installer = legacy_interop_installer_mock(user_project_mock)

        # Act
        ReactNativePodsUtils.set_legacy_interop_removal_flags(installer, build_rncore_from_source: false)

        # Assert
        assert_equal(1, Pod::UI.collected_warns.length)
        assert(Pod::UI.collected_warns.first.include?("RCT_REMOVE_LEGACY_MODULE_INTEROP=1"))
        assert(Pod::UI.collected_warns.first.include?("RCT_USE_PREBUILT_RNCORE=0"))
    end

    # ==================================== #
    # Test - Set strict C++ API flags      #
    # ==================================== #

    def strict_cxx_api_installer_mock(user_project_mock, pods_project_mock)
        return InstallerMock.new(pods_project_mock, [AggregatedProjectMock.new(user_project_mock)])
    end

    def strict_cxx_api_pods_project_mock
        return PodsProjectMock.new([], {"hermes-engine" => {}}, "test/path-pod.xcodeproj", [
            BuildConfigurationMock.new("Debug"),
            BuildConfigurationMock.new("Release"),
        ])
    end

    def assert_strict_cxx_api_flags(project_mock, strict:, allow_frameworks:)
        project_mock.build_configurations.each do |config|
            ["OTHER_CFLAGS", "OTHER_CPLUSPLUSFLAGS"].each do |key|
                setting = config.build_settings[key]
                assert_equal(strict, setting.include?("-DRN_STRICT_API"))
                assert_equal(allow_frameworks, setting.include?("-DRN_ALLOW_FRAMEWORKS"))
            end
        end
    end

    def run_set_strict_cxx_api_flags
        user_project_mock = prepare_empty_user_project_mock()
        pods_project_mock = strict_cxx_api_pods_project_mock()
        ReactNativePodsUtils.set_strict_cxx_api_flags(
            strict_cxx_api_installer_mock(user_project_mock, pods_project_mock)
        )
        return [user_project_mock, pods_project_mock]
    end

    def test_setStrictCxxApiFlags_whenUnset_addsNothing
        run_set_strict_cxx_api_flags().each do |project_mock|
            assert_strict_cxx_api_flags(project_mock, strict: false, allow_frameworks: false)
        end
    end

    def test_setStrictCxxApiFlags_whenStrictEnabled_addsRnStrictApiToUserAndPodsProjects
        ENV['RN_STRICT_API'] = '1'
        run_set_strict_cxx_api_flags().each do |project_mock|
            assert_strict_cxx_api_flags(project_mock, strict: true, allow_frameworks: false)
        end
    end

    def test_setStrictCxxApiFlags_whenAllowFrameworksEnabled_addsRnAllowFrameworksToUserAndPodsProjects
        ENV['RN_ALLOW_FRAMEWORKS'] = '1'
        run_set_strict_cxx_api_flags().each do |project_mock|
            assert_strict_cxx_api_flags(project_mock, strict: false, allow_frameworks: true)
        end
    end

    def test_setStrictCxxApiFlags_whenDisabled_removesPreviouslyAddedFlags
        # Arrange
        ENV['RN_STRICT_API'] = '1'
        ENV['RN_ALLOW_FRAMEWORKS'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        pods_project_mock = strict_cxx_api_pods_project_mock()
        installer = strict_cxx_api_installer_mock(user_project_mock, pods_project_mock)
        ReactNativePodsUtils.set_strict_cxx_api_flags(installer)

        # Act
        ENV['RN_STRICT_API'] = '0'
        ENV['RN_ALLOW_FRAMEWORKS'] = '0'
        ReactNativePodsUtils.set_strict_cxx_api_flags(installer)

        # Assert
        assert_strict_cxx_api_flags(user_project_mock, strict: false, allow_frameworks: false)
        assert_strict_cxx_api_flags(pods_project_mock, strict: false, allow_frameworks: false)
    end

    # ==================================== #
    # Test - Perfetto                      #
    # ==================================== #

    def test_perfettoConfigurationError_whenBuildingFromSourceWithHermes_returnsNil
        assert_nil(ReactNativePodsUtils.perfetto_configuration_error(
            build_rncore_from_source: true, hermes_enabled: true, use_frameworks: nil
        ))
    end

    def test_perfettoConfigurationError_whenUsingPrebuiltRNCore_asksToBuildFromSource
        error = ReactNativePodsUtils.perfetto_configuration_error(
            build_rncore_from_source: false, hermes_enabled: true, use_frameworks: nil
        )

        assert(error.include?("RCT_USE_PREBUILT_RNCORE=0"))
    end

    def test_perfettoConfigurationError_whenHermesIsDisabled_requiresHermes
        error = ReactNativePodsUtils.perfetto_configuration_error(
            build_rncore_from_source: true, hermes_enabled: false, use_frameworks: nil
        )

        assert(error.include?("requires Hermes"))
    end

    def test_perfettoConfigurationError_whenUsingFrameworks_rejectsFrameworks
        ["static", "dynamic"].each do |linkage|
            error = ReactNativePodsUtils.perfetto_configuration_error(
                build_rncore_from_source: true, hermes_enabled: true, use_frameworks: linkage
            )

            assert(error.include?("use_frameworks!"))
        end
    end

    def assert_perfetto_flag(project_mock, enabled:)
        project_mock.build_configurations.each do |config|
            ["OTHER_CFLAGS", "OTHER_CPLUSPLUSFLAGS"].each do |key|
                assert_equal(enabled, config.build_settings[key].include?("-DWITH_PERFETTO=1"))
            end
        end
    end

    def test_setPerfettoFlags_whenUnset_addsNothing
        # Arrange
        user_project_mock = prepare_empty_user_project_mock()
        pods_project_mock = strict_cxx_api_pods_project_mock()

        # Act
        ReactNativePodsUtils.set_perfetto_flags(strict_cxx_api_installer_mock(user_project_mock, pods_project_mock))

        # Assert
        assert_perfetto_flag(user_project_mock, enabled: false)
        assert_perfetto_flag(pods_project_mock, enabled: false)
    end

    def test_setPerfettoFlags_whenEnabled_addsFlagToUserAndPodsProjects
        # Arrange
        ENV['RCT_ENABLE_PERFETTO'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        pods_project_mock = strict_cxx_api_pods_project_mock()

        # Act
        ReactNativePodsUtils.set_perfetto_flags(strict_cxx_api_installer_mock(user_project_mock, pods_project_mock))

        # Assert
        assert_perfetto_flag(user_project_mock, enabled: true)
        assert_perfetto_flag(pods_project_mock, enabled: true)
    end

    def test_setPerfettoFlags_whenEnabled_addsPerfettoHeadersToPodsProject
        # Arrange
        ENV['RCT_ENABLE_PERFETTO'] = '1'
        pods_project_mock = strict_cxx_api_pods_project_mock()

        # Act
        ReactNativePodsUtils.set_perfetto_flags(strict_cxx_api_installer_mock(prepare_empty_user_project_mock(), pods_project_mock))

        # Assert
        pods_project_mock.build_configurations.each do |config|
            assert_equal("$(inherited) \"${PODS_ROOT}/Headers/Public/perfetto\"", config.build_settings["HEADER_SEARCH_PATHS"])
        end
    end

    def test_setPerfettoFlags_whenDisabled_removesPreviouslyAddedFlag
        # Arrange
        ENV['RCT_ENABLE_PERFETTO'] = '1'
        user_project_mock = prepare_empty_user_project_mock()
        pods_project_mock = strict_cxx_api_pods_project_mock()
        installer = strict_cxx_api_installer_mock(user_project_mock, pods_project_mock)
        ReactNativePodsUtils.set_perfetto_flags(installer)

        # Act
        ENV['RCT_ENABLE_PERFETTO'] = '0'
        ReactNativePodsUtils.set_perfetto_flags(installer)

        # Assert
        assert_perfetto_flag(user_project_mock, enabled: false)
        assert_perfetto_flag(pods_project_mock, enabled: false)
    end

    # ==================================== #
    # Test - Set build setting             #
    # ==================================== #

    def test_setBuildSetting_addTheUserSetting
        # Arrange
        react_native_path = "react_native/node_modules"
        user_project_mock = prepare_empty_user_project_mock()
        pods_projects_mock = PodsProjectMock.new([], {"hermes-engine" => {}})
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.set_build_setting(installer, build_setting: "TEST_SETTING", value: ["Test"])

        # Assert
        user_project_mock.build_configurations.each do |config|
            assert_equal(["Test"], config.build_settings["TEST_SETTING"])
        end

        assert_equal(1, user_project_mock.save_invocation_count)
        assert_equal(1, pods_projects_mock.save_invocation_count)
        assert_equal(["Setting TEST_SETTING build settings"], Pod::UI.collected_messages)
    end

    # ==================================== #
    # Test - Set build setting (Debug)     #
    # ==================================== #

    def test_setBuildSettingDebug_addTheUserSetting
        # Arrange
        react_native_path = "react_native/node_modules"
        user_project_mock = prepare_empty_user_project_mock()
        pods_projects_mock = PodsProjectMock.new([], {"hermes-engine" => {}})
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.set_build_setting(installer, build_setting: "TEST_SETTING", value: ["Test"], config_name: "Debug")

        # Assert
        user_project_mock.build_configurations.each do |config|
            if config.name == "Debug" then
                assert_equal(["Test"], config.build_settings["TEST_SETTING"])
            end
        end

        assert_equal(1, user_project_mock.save_invocation_count)
        assert_equal(1, pods_projects_mock.save_invocation_count)
        assert_equal(["Setting TEST_SETTING build settings"], Pod::UI.collected_messages)
    end

    # =================================== #
    # Test - Prepare React Native Project #
    # =================================== #
    def test_createXcodeEnvIfMissing_whenTheyArePresent_doNothing
        # Arrange
        FileMock.mocked_existing_files("/.xcode.env")
        FileMock.mocked_existing_files("/.xcode.env.local")
        # Act
        ReactNativePodsUtils.create_xcode_env_if_missing(file_manager: FileMock)
        # Assert
        assert_equal(["/.xcode.env", "/.xcode.env.local"], FileMock.exist_invocation_params)
        assert_equal([], $collected_commands)
    end

    def test_createXcodeEnvIfMissing_whenTheyAreNotPresent_createsThem
        # Arrange

        # Act
        ReactNativePodsUtils.create_xcode_env_if_missing(file_manager: FileMock)
        # Assert
        assert_equal(["/.xcode.env", "/.xcode.env.local"], FileMock.exist_invocation_params)
        assert_equal("echo 'export NODE_BINARY=$(command -v node)' > /.xcode.env", $collected_commands[0])
    end

    # ============================ #
    # Test - Detect Use Frameworks #
    # ============================ #
    def test_detectUseFrameworks_whenEnvAlreadySet_DoesNothing
        # Arrange
        ENV['USE_FRAMEWORKS'] = 'static'
        target_definition = TargetDefinitionMock.new('something')

        # Act
        ReactNativePodsUtils.detect_use_frameworks(target_definition)

        # Assert
        assert_equal([], Pod::UI.collected_messages)
    end

    def test_detectUseFrameworks_whenEnvNotSetAndNotUsed_setEnvVarToNil
        # Arrange
        target_definition = TargetDefinitionMock.new('static library')

        # Act
        ReactNativePodsUtils.detect_use_frameworks(target_definition)

        # Assert
        assert_equal(["Framework build type is static library"], Pod::UI.collected_messages)
        assert_nil(ENV['USE_FRAMEWORKS'])
    end

    def test_detectUseFrameworks_whenEnvNotSetAndStaticFrameworks_setEnvVarToStatic
        # Arrange
        target_definition = TargetDefinitionMock.new('static framework')

        # Act
        ReactNativePodsUtils.detect_use_frameworks(target_definition)

        # Assert
        assert_equal(["Framework build type is static framework"], Pod::UI.collected_messages)
        assert_equal('static', ENV['USE_FRAMEWORKS'])
    end

    def test_detectUseFrameworks_whenEnvNotSetAndDynamicFrameworks_setEnvVarToDynamic
        # Arrange
        target_definition = TargetDefinitionMock.new('dynamic framework')

        # Act
        ReactNativePodsUtils.detect_use_frameworks(target_definition)

        # Assert
        assert_equal(["Framework build type is dynamic framework"], Pod::UI.collected_messages)
        assert_equal('dynamic', ENV['USE_FRAMEWORKS'])
    end

    # ============================ #
    # Test - Update Search Paths   #
    # ============================ #
    def test_updateSearchPaths_whenUseFrameworks_addsSearchPaths
        # Arrange
        ENV['USE_FRAMEWORKS'] = 'static'
        first_target = prepare_target("FirstTarget")
        second_target = prepare_target("SecondTarget", nil, [
            DependencyMock.new("RCT-Folly"),
            DependencyMock.new("ReactCodegen"),
            DependencyMock.new("ReactCommon"),
            DependencyMock.new("React-RCTFabric"),
            DependencyMock.new("React-ImageManager"),
        ])
        third_target = prepare_target("ThirdTarget", "com.apple.product-type.bundle")
        user_project_mock = UserProjectMock.new("/a/path", [
                prepare_config("Debug"),
                prepare_config("Release"),
            ],
            :native_targets => [
                first_target,
                second_target
            ]
        )
        pods_projects_mock = PodsProjectMock.new(
            [third_target],
            {"hermes-engine" => {}},
            "test/path-pod.xcodeproj",
            [prepare_config("Debug"), prepare_config("Release")]
        )
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.update_search_paths(installer)

        # Assert
        user_project_mock.build_configurations.each do |config|
            received_search_path = config.build_settings["HEADER_SEARCH_PATHS"]
            expected_search_path = "$(inherited) ${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon/ReactCommon.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon/ReactCommon.framework/Headers/react/nativemodule/core ${PODS_CONFIGURATION_BUILD_DIR}/React-runtimeexecutor/React_runtimeexecutor.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-runtimeexecutor/React_runtimeexecutor.framework/Headers/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-Samples/ReactCommon_Samples.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-Samples/ReactCommon_Samples.framework/Headers/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx ${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/scrollview/platform/cxx ${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/scrollview/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-callinvoker/React_callinvoker.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-cxxreact/React_cxxreact.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-debug/React_debug.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-rendererdebug/React_rendererdebug.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-timing/React_timing.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-utils/React_utils.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-FabricComponents/React_FabricComponents.framework/Headers/react/renderer/textlayoutmanager/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/React-FabricComponents/React_FabricComponents.framework/Headers/react/renderer/components/text/platform/cxx ${PODS_CONFIGURATION_BUILD_DIR}/React-FabricComponents/React_FabricComponents.framework/Headers/react/renderer/components/textinput/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/React-FabricComponents/React_FabricComponents.framework/Headers/react/renderer/components/switch/iosswitch ${PODS_CONFIGURATION_BUILD_DIR}/React-NativeModulesApple/React_NativeModulesApple.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-bridging/React_bridging.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-graphics/React_graphics.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-graphics/React_graphics.framework/Headers/react/renderer/graphics/platform/ios ${PODS_CONFIGURATION_BUILD_DIR}/React-featureflags/React_featureflags.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-renderercss/React_renderercss.framework/Headers ${PODS_CONFIGURATION_BUILD_DIR}/React-cxxstableapi/React_cxxstableapi.framework/Headers"
            assert_equal(expected_search_path, received_search_path)
        end

        pods_projects_mock.build_configurations.each do |config|
            received_search_paths = Shellwords.shellsplit(config.build_settings["HEADER_SEARCH_PATHS"])
            assert_false(received_search_paths.include?("${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers"))
        end

        installer.target_installation_results.pod_target_installation_results.each do |pod_name, target_installation_result|
            if pod_name == "SecondTarget"
                target_installation_result.native_target.build_configurations.each do |config|
                    received_search_path = config.build_settings["HEADER_SEARCH_PATHS"]
                    expected_Search_path = "$(inherited) \"$(PODS_ROOT)/RCT-Folly\" \"$(PODS_ROOT)/DoubleConversion\" \"$(PODS_ROOT)/fast_float/include\" \"$(PODS_ROOT)/fmt/include\" \"$(PODS_ROOT)/boost\" \"${PODS_CONFIGURATION_BUILD_DIR}/ReactCodegen/ReactCodegen.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon/ReactCommon.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon/ReactCommon.framework/Headers/react/nativemodule/core\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-runtimeexecutor/React_runtimeexecutor.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-runtimeexecutor/React_runtimeexecutor.framework/Headers/platform/ios\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric/RCTFabric.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-FabricImage/React_FabricImage.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Graphics/React_graphics.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Graphics/React_graphics.framework/Headers/react/renderer/graphics/platform/ios\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/imagemanager/platform/ios\""
                    assert_equal(expected_Search_path, received_search_path)
                end
            else
                target_installation_result.native_target.build_configurations.each do |config|
                    assert_nil(config.build_settings["HEADER_SEARCH_PATHS"])
                end
            end
        end
    end

    def test_updateSearchPaths_whenNotUseFrameworks_addsSearchPaths
        # Arrange
        first_target = prepare_target("FirstTarget")
        second_target = prepare_target("SecondTarget")
        third_target = prepare_target("ThirdTarget", "com.apple.product-type.bundle")
        user_project_mock = UserProjectMock.new("/a/path", [
                prepare_config("Debug"),
                prepare_config("Release"),
            ],
            :native_targets => [
                first_target,
                second_target
            ]
        )
        pods_projects_mock = PodsProjectMock.new([third_target], {"hermes-engine" => {}})
        installer = InstallerMock.new(pods_projects_mock, [
            AggregatedProjectMock.new(user_project_mock)
        ])

        # Act
        ReactNativePodsUtils.update_search_paths(installer)

        # Assert
        user_project_mock.build_configurations.each do |config|
            assert_nil(config.build_settings["HEADER_SEARCH_PATHS"])
        end
    end

    # ====================================== #
    # Test - Add Search Path If Not Included #
    # ====================================== #
    # Tests for string input
    def test_add_search_path_if_not_included_adds_new_path_to_string
        current_paths = "/path/to/headers /another/path"
        new_path = "/new/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal("/path/to/headers /another/path /new/path", result)
    end

    def test_add_search_path_if_not_included_does_not_add_existing_path_to_string
        current_paths = "/path/to/headers /another/path"
        new_path = "/another/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal("/path/to/headers /another/path", result)
    end

    def test_add_search_path_if_not_included_adds_path_that_is_prefix_of_existing_path
        current_paths = "/path/to/headers/platform/ios"
        new_path = "/path/to/headers"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal("/path/to/headers/platform/ios /path/to/headers", result)
    end

    def test_add_search_path_if_not_included_does_not_duplicate_quoted_path_with_spaces
        current_paths = '"/path/with spaces/headers" /another/path'
        new_path = '"/path/with spaces/headers"'
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(current_paths, result)
    end

    def test_add_search_path_if_not_included_does_not_add_existing_path_with_leading_space_to_string
        current_paths = " /path/with/leading/space /another/path"
        new_path = "/path/with/leading/space"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal("/path/with/leading/space /another/path", result)
    end

    def test_add_search_path_if_not_included_handles_path_with_spaces_in_string
        current_paths = "/path/to/headers /another/path"
        new_path = '"/path/with spaces/lib"'
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal('/path/to/headers /another/path "/path/with spaces/lib"', result)
    end

    # Tests for array input
    def test_add_search_path_if_not_included_adds_new_path_to_array
        current_paths = ["/path/to/headers", "/another/path"]
        new_path = "/new/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(["/path/to/headers", "/another/path", "/new/path"], result)
    end

    def test_add_search_path_if_not_included_does_not_add_existing_path_to_array
        current_paths = ["/path/to/headers", "/another/path"]
        new_path = "/another/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(["/path/to/headers", "/another/path"], result)
    end

    def test_add_search_path_if_not_included_strips_leading_and_trailing_spaces_in_array
        current_paths = ["/path/to/headers", " /another/path"]
        new_path = "/another/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(["/path/to/headers", "/another/path"], result)
    end

    def test_add_search_path_if_not_included_handles_path_with_spaces_in_array
        current_paths = [" /path/to/headers  ", "/another/path"]
        new_path = '"/path/with spaces/lib"'
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(["/path/to/headers", "/another/path", '"/path/with spaces/lib"'], result)
    end

    def test_add_search_path_if_not_included_adds_to_empty_array
        current_paths = []
        new_path = "/new/path"
        result = ReactNativePodsUtils.add_search_path_if_not_included(current_paths, new_path)
        assert_equal(["/new/path"], result)
    end

    # =============================================== #
    # Test - Create Header Search Path For Frameworks #
    # =============================================== #
    def test_creatHeaderSearchPathForFrameworks_whenNoPlatformsAndNoExtraPath_createsPlainSearchPath
        result = ReactNativePodsUtils.create_header_search_path_for_frameworks("PODS_CONFIGURATION_BUILD_DIR", "React-RCTFabric", "RCTFabric", [])

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric/RCTFabric.framework/Headers"
        ], result)
    end

    def test_creatHeaderSearchPathForFrameworks_whenNoPlatformsAndExtraPath_createsPlainSearchPath
        result = ReactNativePodsUtils.create_header_search_path_for_frameworks("PODS_CONFIGURATION_BUILD_DIR", "React-Fabric", "React_Fabric", ["react/renderer/components/view/platform/cxx"])

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx",
        ], result)
    end

    def test_creatHeaderSearchPathForFrameworks_whenEmptyPlatformsAndExtraPath_createsPlainSearchPath
        $RN_PLATFORMS = []

        result = ReactNativePodsUtils.create_header_search_path_for_frameworks("PODS_CONFIGURATION_BUILD_DIR", "React-Fabric", "React_Fabric", ["react/renderer/components/view/platform/cxx"])

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx",
        ], result)
    end

    def test_creatHeaderSearchPathForFrameworks_whenOnlyOnePlatformsAndExtraPath_createsPlainSearchPath
        $RN_PLATFORMS = ['iOS']

        result = ReactNativePodsUtils.create_header_search_path_for_frameworks("PODS_CONFIGURATION_BUILD_DIR", "React-Fabric", "React_Fabric", ["react/renderer/components/view/platform/cxx"])

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx",
        ], result)
    end

    def test_creatHeaderSearchPathForFrameworks_whenMultiplePlatformsAndExtraPath_createsPlainSearchPath
        $RN_PLATFORMS = ["iOS", "macOS"]

        result = ReactNativePodsUtils.create_header_search_path_for_frameworks(
            "PODS_CONFIGURATION_BUILD_DIR",
            "React-Fabric",
            "React_Fabric",
            [
                "react/renderer/components/view/platform/cxx",
                "react/renderer/components/view/platform/ios"
            ]
        )

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-iOS/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-iOS/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-iOS/React_Fabric.framework/Headers/react/renderer/components/view/platform/ios",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-macOS/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-macOS/React_Fabric.framework/Headers/react/renderer/components/view/platform/cxx",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-macOS/React_Fabric.framework/Headers/react/renderer/components/view/platform/ios",
        ], result)
    end

    def test_createHeaderSearchPathsForStableUmbrellas_whenBuildingFromSource_addsOwningFrameworks
        result = ReactNativePodsUtils.create_header_search_paths_for_stable_umbrellas("PODS_CONFIGURATION_BUILD_DIR")

        assert_equal([
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-callinvoker/React_callinvoker.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-cxxreact/React_cxxreact.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-debug/React_debug.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-rendererdebug/React_rendererdebug.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-timing/React_timing.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-utils/React_utils.framework/Headers",
        ], result)
    end

    def test_createHeaderSearchPathsForStableUmbrellas_whenUsingPrebuiltCore_addsNothing
        ReactNativeCoreUtils.class_variable_set(:@@build_from_source, false)

        result = ReactNativePodsUtils.create_header_search_paths_for_stable_umbrellas("PODS_CONFIGURATION_BUILD_DIR")

        assert_equal([], result)
    end

    def test_setStableUmbrellaSearchPaths_addsOwningFrameworkPathToDependentTarget
        target = prepare_target("Consumer", nil, [DependencyMock.new("React-Fabric")])
        target_installation_result = TargetInstallationResultMock.new(target, target)

        ReactNativePodsUtils.set_stable_umbrella_search_paths(target_installation_result)

        target.build_configurations.each do |config|
            assert_equal(
                '$(inherited) "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers"',
                config.build_settings["HEADER_SEARCH_PATHS"]
            )
        end
    end

    def test_setStableUmbrellaSearchPaths_addsOwningFrameworkPathToTransitivelyDependentTarget
        dependency = Struct.new(:name, :target)
        fabric_target = prepare_target("React-Fabric")
        intermediate_target = prepare_target(
            "Intermediate",
            nil,
            [dependency.new("React-Fabric", fabric_target)]
        )
        consumer_target = prepare_target(
            "Consumer",
            nil,
            [dependency.new("Intermediate", intermediate_target)]
        )
        target_installation_result = TargetInstallationResultMock.new(consumer_target, consumer_target)

        ReactNativePodsUtils.set_stable_umbrella_search_paths(target_installation_result)

        consumer_target.build_configurations.each do |config|
            assert_equal(
                '$(inherited) "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers"',
                config.build_settings["HEADER_SEARCH_PATHS"]
            )
        end
    end

    def test_setStableUmbrellaSearchPaths_doesNotAddOwningFrameworkPathToUnrelatedTarget
        target = prepare_target("React-Fabric")
        target_installation_result = TargetInstallationResultMock.new(target, target)

        ReactNativePodsUtils.set_stable_umbrella_search_paths(target_installation_result)

        target.build_configurations.each do |config|
            assert_nil(config.build_settings["HEADER_SEARCH_PATHS"])
        end
    end

    def test_setStableUmbrellaSearchPaths_whenUsingPrebuiltCore_addsNothing
        ReactNativeCoreUtils.class_variable_set(:@@build_from_source, false)
        target = prepare_target("Consumer", nil, [DependencyMock.new("React-Fabric")])
        target_installation_result = TargetInstallationResultMock.new(target, target)

        ReactNativePodsUtils.set_stable_umbrella_search_paths(target_installation_result)

        target.build_configurations.each do |config|
            assert_nil(config.build_settings["HEADER_SEARCH_PATHS"])
        end
    end

    # ================================= #
    # TEST - Add RN_BUILDING definition #
    # ================================= #
    def test_addRNBuildingDefinition_whenNoDefinitions_addsThem
        spec = SpecMock.new

        ReactNativePodsUtils.add_rn_building_definition(spec)

        assert_equal({"GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) RN_BUILDING=1"}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addRNBuildingDefinition_whenOtherDefinitions_addsThemPreservingTheOthers
        spec = SpecMock.new
        spec.pod_target_xcconfig["GCC_PREPROCESSOR_DEFINITIONS"] = "$(inherited) SOME_FLAG=1"
        spec.pod_target_xcconfig["CLANG_CXX_LANGUAGE_STANDARD"] = "c++20"

        ReactNativePodsUtils.add_rn_building_definition(spec)

        assert_equal({
            "GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) SOME_FLAG=1 RN_BUILDING=1",
            "CLANG_CXX_LANGUAGE_STANDARD" => "c++20"
        }, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addRNBuildingDefinition_whenDefinitionsAreAnArray_joinsThem
        spec = SpecMock.new
        spec.pod_target_xcconfig["GCC_PREPROCESSOR_DEFINITIONS"] = ["$(inherited)", "SOME_FLAG=1"]

        ReactNativePodsUtils.add_rn_building_definition(spec)

        assert_equal({"GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) SOME_FLAG=1 RN_BUILDING=1"}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addRNBuildingDefinition_whenCalledTwice_addsItOnce
        spec = SpecMock.new

        ReactNativePodsUtils.add_rn_building_definition(spec)
        ReactNativePodsUtils.add_rn_building_definition(spec)

        assert_equal({"GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) RN_BUILDING=1"}, spec.to_hash["pod_target_xcconfig"])
    end

    # ===================== #
    # TEST - Add Dependency #
    # ===================== #
    def test_addDependency_whenNoHeaderSearchPathAndNoVersion_addsThem
        spec = SpecMock.new

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric")

        assert_equal([{:dependency_name => "React-Fabric"}], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" =>  "\"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\""}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependency_whenNoHeaderSearchPathAndVersion_addsThem
        spec = SpecMock.new

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric", :additional_paths => [], :version => '1000.0.0')

        assert_equal([{:dependency_name => "React-Fabric", "version" => '1000.0.0'}], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" =>  "\"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\""}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependency_whenHeaderSearchPathAndVersion_addsThemMaintainingTheSearchPaths
        spec = SpecMock.new
        spec.pod_target_xcconfig["HEADER_SEARCH_PATHS"] = "\"$(PODS_ROOT)/RCT-Folly\""

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric", :additional_paths => [], :version => '1000.0.0')

        assert_equal([{:dependency_name => "React-Fabric", "version" => '1000.0.0'}], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" =>  "\"$(PODS_ROOT)/RCT-Folly\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\""}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependencies_whenHeaderSearchPathAndVersion_addsThemMaintainingTheSearchPaths
        spec = SpecMock.new
        spec.pod_target_xcconfig["HEADER_SEARCH_PATHS"] = "\"$(PODS_ROOT)/RCT-Folly\""

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric", :additional_paths => [], :version => '1000.0.0')
        ReactNativePodsUtils.add_dependency(spec, "React-RCTFabric", "PODS_CONFIGURATION_BUILD_DIR", "RCTFabric", :additional_paths => [])

        assert_equal([{:dependency_name => "React-Fabric", "version" => '1000.0.0'}, {:dependency_name => "React-RCTFabric" }], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" =>  "\"$(PODS_ROOT)/RCT-Folly\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric/RCTFabric.framework/Headers\""}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependencies_whenHeaderSearchPathAndVersionWithAdditionalPaths_addsThemMaintainingTheSearchPaths
        spec = SpecMock.new
        spec.pod_target_xcconfig["HEADER_SEARCH_PATHS"] = "\"$(PODS_ROOT)/RCT-Folly\""

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric", :additional_paths => [], :version => '1000.0.0')
        ReactNativePodsUtils.add_dependency(spec, "React-RCTFabric", "PODS_CONFIGURATION_BUILD_DIR", "RCTFabric", :additional_paths => ["react/renderer/components/view/platform/ios"])

        assert_equal([{:dependency_name => "React-Fabric", "version" => '1000.0.0'}, {:dependency_name => "React-RCTFabric" }], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" =>  "\"$(PODS_ROOT)/RCT-Folly\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric/React_Fabric.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric/RCTFabric.framework/Headers\" \"${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric/RCTFabric.framework/Headers/react/renderer/components/view/platform/ios\""}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependencies_whenHeaderSearchPathAndVersionWithAdditionalPathsAndPlatforms_addsThemMaintainingTheSearchPaths
        spec = SpecMock.new
        spec.pod_target_xcconfig["HEADER_SEARCH_PATHS"] = "\"$(PODS_ROOT)/RCT-Folly\""
        $RN_PLATFORMS = ['iOS', 'macOS']

        ReactNativePodsUtils.add_dependency(spec, "React-Fabric", "PODS_CONFIGURATION_BUILD_DIR", "React_Fabric", :additional_paths => [], :version => '1000.0.0')
        ReactNativePodsUtils.add_dependency(spec, "React-RCTFabric", "PODS_CONFIGURATION_BUILD_DIR", "RCTFabric", :additional_paths => ["react/renderer/components/view/platform/ios"])

        expected_search_paths = [
            "$(PODS_ROOT)/RCT-Folly",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-iOS/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric-iOS/RCTFabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric-iOS/RCTFabric.framework/Headers/react/renderer/components/view/platform/ios",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-Fabric-macOS/React_Fabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric-macOS/RCTFabric.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/React-RCTFabric-macOS/RCTFabric.framework/Headers/react/renderer/components/view/platform/ios"
        ]
        .map { |sp| return "\"#{sp}\"" }
        .join(" ")

        assert_equal([{:dependency_name => "React-Fabric", "version" => '1000.0.0'}, {:dependency_name => "React-RCTFabric" }], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" => expected_search_paths}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_addDependencies_whenSubspecsAndHeaderSearchPathAndVersionWithAdditionalPathsAndPlatforms_addsThemMaintainingTheSearchPaths
        spec = SpecMock.new
        spec.pod_target_xcconfig["HEADER_SEARCH_PATHS"] = "\"$(PODS_ROOT)/RCT-Folly\""
        $RN_PLATFORMS = ['iOS', 'macOS']

        ReactNativePodsUtils.add_dependency(spec, "ReactCommon", "PODS_CONFIGURATION_BUILD_DIR", "ReactCommon", :additional_paths => ["react/nativemodule/core"], :subspec_dependency => 'turbomodule/core')

        expected_search_paths = [
            "$(PODS_ROOT)/RCT-Folly",
            "${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-iOS/ReactCommon.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-iOS/ReactCommon.framework/Headers/react/nativemodule/core",
            "${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-macOS/ReactCommon.framework/Headers",
            "${PODS_CONFIGURATION_BUILD_DIR}/ReactCommon-macOS/ReactCommon.framework/Headers/react/nativemodule/core",
        ]
        .map { |sp| return "\"#{sp}\"" }
        .join(" ")

        assert_equal([{:dependency_name => "ReactCommon/turbomodule/core"}], spec.dependencies)
        assert_equal({"HEADER_SEARCH_PATHS" => expected_search_paths}, spec.to_hash["pod_target_xcconfig"])
    end

    def test_add_flag_to_map_with_inheritance_whenUsedWithBuildConfigBuildSettings
        # Arrange
        empty_config = BuildConfigurationMock.new("EmptyConfig")
        initialized_config = BuildConfigurationMock.new("InitializedConfig", {
            "OTHER_CPLUSPLUSFLAGS" => "INIT_FLAG"
        })
        twiceProcessed_config = BuildConfigurationMock.new("TwiceProcessedConfig");
        test_flag = " -DTEST_FLAG=1"

        # Act
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(empty_config.build_settings, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(initialized_config.build_settings, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_config.build_settings, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_config.build_settings, "OTHER_CPLUSPLUSFLAGS", test_flag)

        # Assert
        assert_equal("$(inherited)" + test_flag, empty_config.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) INIT_FLAG" + test_flag, initialized_config.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited)" + test_flag, twiceProcessed_config.build_settings["OTHER_CPLUSPLUSFLAGS"])
    end

    def test_add_flag_to_map_with_inheritance_whenUsedWithXCConfigAttributes
        # Arrange
        empty_xcconfig = XCConfigMock.new("EmptyConfig")
        initialized_xcconfig = XCConfigMock.new("InitializedConfig", attributes: {
            "OTHER_CPLUSPLUSFLAGS" => "INIT_FLAG"
        })
        twiceProcessed_xcconfig = XCConfigMock.new("TwiceProcessedConfig");
        test_flag = " -DTEST_FLAG=1"

        # Act
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(empty_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(initialized_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)

        # Assert
        assert_equal("$(inherited)" + test_flag, empty_xcconfig.attributes["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) INIT_FLAG" + test_flag, initialized_xcconfig.attributes["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited)" + test_flag, twiceProcessed_xcconfig.attributes["OTHER_CPLUSPLUSFLAGS"])
    end

    def test_add_flag_to_map_with_inheritance_whenUsedWithArrayAttributes
        # Arrange
        initialized_xcconfig = XCConfigMock.new("InitializedConfig", attributes: {
            "OTHER_CPLUSPLUSFLAGS" => ["INIT_FLAG"]
        })
        twiceProcessed_xcconfig = XCConfigMock.new("TwiceProcessedConfig", attributes: {
            "OTHER_CPLUSPLUSFLAGS" => []
        })
        test_flag = " -DTEST_FLAG=1"

        # Act
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(initialized_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)
        ReactNativePodsUtils.add_flag_to_map_with_inheritance(twiceProcessed_xcconfig.attributes, "OTHER_CPLUSPLUSFLAGS", test_flag)

        # Assert
        assert_equal(["$(inherited)", "INIT_FLAG", test_flag], initialized_xcconfig.attributes["OTHER_CPLUSPLUSFLAGS"])
        assert_equal(["$(inherited)", test_flag], twiceProcessed_xcconfig.attributes["OTHER_CPLUSPLUSFLAGS"])
    end

    def test_add_ndebug_flag_to_pods_in_release
        # Arrange
        xcconfig = XCConfigMock.new("Config")
        default_debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        default_release_config = BuildConfigurationMock.new("Release", {}, is_debug: false)
        custom_debug_config1 = BuildConfigurationMock.new("CustomDebug", {}, is_debug: true)
        custom_debug_config2 = BuildConfigurationMock.new("Custom", {}, is_debug: true)
        custom_release_config1 = BuildConfigurationMock.new("CustomRelease", {}, is_debug: false)
        custom_release_config2 = BuildConfigurationMock.new("Production", {}, is_debug: false)
        custom_release_config3 = BuildConfigurationMock.new("Main", {}, is_debug: false)

        installer = prepare_installer_for_cpp_flags(
            [ xcconfig ],
            {
                "Default" => [ default_debug_config, default_release_config ],
                "Custom1" => [ custom_debug_config1, custom_release_config1 ],
                "Custom2" => [ custom_debug_config2, custom_release_config2 ],
                "Custom3" => [ custom_release_config3 ],
            }
        )
        # Act
        ReactNativePodsUtils.add_ndebug_flag_to_pods_in_release(installer)

        # Assert
        assert_equal(nil, default_debug_config.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) -DNDEBUG", default_release_config.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal(nil, custom_debug_config1.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) -DNDEBUG", custom_release_config1.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal(nil, custom_debug_config2.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) -DNDEBUG", custom_release_config2.build_settings["OTHER_CPLUSPLUSFLAGS"])
        assert_equal("$(inherited) -DNDEBUG", custom_release_config3.build_settings["OTHER_CPLUSPLUSFLAGS"])
    end

    # ============================================= #
    # Test - set_hermes_cmake_binary_build_setting  #
    # ============================================= #

    def test_setHermesCmakeBinaryBuildSetting_whenFromSource_setsBuildSettingAndSaves
        phase_struct = Struct.new(:name)
        hermes_target = TargetMock.new("hermes-engine")
        hermes_target.define_singleton_method(:shell_script_build_phases) do
            [
                phase_struct.new("[CP-User] [RN] [1] Build Hermesc"),
                phase_struct.new("[CP-User] [RN] [2] Build Hermes"),
            ]
        end

        debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        release_config = BuildConfigurationMock.new("Release", {}, is_debug: false)
        pods_project = PodsProjectMock.new([], {}, "test/path-pod.xcodeproj", [debug_config, release_config])
        installer = InstallerMock.new(
            pods_project,
            [],
            :pod_target_installation_results => {
                "hermes-engine" => TargetInstallationResultMock.new(hermes_target, hermes_target),
            }
        )

        which_called_with = nil
        Pod::Executable.define_singleton_method(:which!) do |binary|
            which_called_with = binary
            "/custom/mise/bin/cmake"
        end

        begin
            ReactNativePodsUtils.set_hermes_cmake_binary_build_setting(installer)
        ensure
            Pod::Executable.singleton_class.remove_method(:which!)
        end

        assert_equal("cmake", which_called_with)
        assert_equal("/custom/mise/bin/cmake", debug_config.build_settings["CMAKE_BINARY"])
        assert_equal("/custom/mise/bin/cmake", release_config.build_settings["CMAKE_BINARY"])
        assert_equal(1, pods_project.save_invocation_count)
    end

    def test_setHermesCmakeBinaryBuildSetting_whenPrebuilt_clearsStaleBuildSetting
        phase_struct = Struct.new(:name)
        hermes_target = TargetMock.new("hermes-engine")
        hermes_target.define_singleton_method(:shell_script_build_phases) do
            [phase_struct.new("[CP-User] [Hermes] Replace Hermes for the right configuration, if needed")]
        end

        debug_config = BuildConfigurationMock.new("Debug", {"CMAKE_BINARY" => "/old/cmake"}, is_debug: true)
        release_config = BuildConfigurationMock.new("Release", {"CMAKE_BINARY" => "/old/cmake"}, is_debug: false)
        pods_project = PodsProjectMock.new([], {}, "test/path-pod.xcodeproj", [debug_config, release_config])
        installer = InstallerMock.new(
            pods_project,
            [],
            :pod_target_installation_results => {
                "hermes-engine" => TargetInstallationResultMock.new(hermes_target, hermes_target),
            }
        )

        ReactNativePodsUtils.set_hermes_cmake_binary_build_setting(installer)

        assert_false(debug_config.build_settings.key?("CMAKE_BINARY"))
        assert_false(release_config.build_settings.key?("CMAKE_BINARY"))
        assert_equal(1, pods_project.save_invocation_count)
    end

    def test_setHermesCmakeBinaryBuildSetting_whenHermesMissingAndUnset_doesNotSave
        debug_config = BuildConfigurationMock.new("Debug", {}, is_debug: true)
        pods_project = PodsProjectMock.new([], {}, "test/path-pod.xcodeproj", [debug_config])
        installer = InstallerMock.new(pods_project, [])

        ReactNativePodsUtils.set_hermes_cmake_binary_build_setting(installer)

        assert_false(debug_config.build_settings.key?("CMAKE_BINARY"))
        assert_equal(0, pods_project.save_invocation_count)
    end
end

# ===== #
# UTILS #
# ===== #

def prepare_empty_user_project_mock
    return UserProjectMock.new("/a/path", [
        BuildConfigurationMock.new("Debug"),
        BuildConfigurationMock.new("Release"),
    ])
end

def prepare_user_project_mock_with_plists
    return UserProjectMock.new(:files => [
        PBXFileRefMock.new("Info.plist"),
        PBXFileRefMock.new("Extension-Info.plist"),
    ])
end

def prepare_config(config_name, extra_config = {})
    config = {"LIBRARY_SEARCH_PATHS" => [
        "$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)",
        "\"$(TOOLCHAIN_DIR)/usr/lib/swift-5.0/$(PLATFORM_NAME)\"",
        "another/path",
    ]}.merge(extra_config)

    return BuildConfigurationMock.new(config_name, config)
end

def prepare_target(name, product_type = nil, dependencies = [])
  return TargetMock.new(name, [
      prepare_config("Debug"),
      prepare_config("Release")
  ], product_type, dependencies)
end

def prepare_Code_Signing_build_configuration(name, param)
    return BuildConfigurationMock.new(name, {
        "CODE_SIGNING_ALLOWED" => param
    })
end

def prepare_pod_target_installation_results_mock(name, configs)
    target = TargetMock.new(name, configs)
    return TargetInstallationResultMock.new(target, target)
end

def prepare_installer_for_cpp_flags(xcconfigs, build_configs)
    xcconfigs_map = {}
    xcconfigs.each do |config|
        xcconfigs_map[config.name.to_s] = config
    end

    pod_target_installation_results_map = {}
    user_build_configuration_map = {}
    build_configs.each do |name, build_configs|
        pod_target_installation_results_map[name.to_s] = prepare_pod_target_installation_results_mock(
            name.to_s, build_configs
        )
        build_configs.each do |config|
            user_build_configuration_map[config.name] = config
        end
    end

    return InstallerMock.new(
        PodsProjectMock.new,
        [
            AggregatedProjectMock.new(:xcconfigs => xcconfigs_map, :base_path => "a/path/", :user_build_configurations => user_build_configuration_map)
        ],
        :pod_target_installation_results => pod_target_installation_results_map
    )
end
