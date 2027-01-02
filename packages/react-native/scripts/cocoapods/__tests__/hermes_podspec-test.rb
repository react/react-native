# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "digest"
require "fileutils"
require "json"
require "open3"
require "test/unit"
require "tmpdir"

class HermesPodspecTest < Test::Unit::TestCase
    PODSPEC_RELATIVE_PATH = File.expand_path("../../../sdks/hermes-engine/hermes-engine.podspec", __dir__)
    HERMES_ENGINE_DIR = File.dirname(PODSPEC_RELATIVE_PATH)
    CREATE_DUMMY_SCRIPT_PATH = File.join(HERMES_ENGINE_DIR, "utils", "create-dummy-hermes-xcframework.sh")
    HERMES_UTILS_PATH = File.join(HERMES_ENGINE_DIR, "hermes-utils.rb")
    VERSION_PROPERTIES_PATH = File.join(HERMES_ENGINE_DIR, "version.properties")
    PACKAGE_JSON_PATH = File.expand_path("../../../package.json", __dir__)

    CLEARED_HERMES_ENV = {
        "REACT_NATIVE_OVERRIDE_HERMES_DIR" => nil,
        "HERMES_ENGINE_TARBALL_PATH" => nil,
        "HERMES_COMMIT" => nil,
        "HERMES_OVERRIDE_HERMESC_PATH" => nil,
        "RCT_BUILD_HERMES_FROM_SOURCE" => nil,
    }.freeze

    def create_fake_cmake(bin_dir)
        FileUtils.mkdir_p(bin_dir)
        cmake_path = File.join(bin_dir, "cmake")
        File.write(cmake_path, "#!/bin/sh\nexit 0\n")
        File.chmod(0755, cmake_path)
        return cmake_path
    end

    def evaluate_podspec_in_checkout(checkout_root, cmake_bin_dir:, define_executable: true)
        podspec_dir = File.join(checkout_root, "sdks", "hermes-engine")
        FileUtils.mkdir_p(File.join(podspec_dir, "utils"))
        FileUtils.cp(PODSPEC_RELATIVE_PATH, File.join(podspec_dir, "hermes-engine.podspec"))
        FileUtils.cp(HERMES_UTILS_PATH, File.join(podspec_dir, "hermes-utils.rb"))
        FileUtils.cp(VERSION_PROPERTIES_PATH, File.join(podspec_dir, "version.properties"))
        FileUtils.cp(CREATE_DUMMY_SCRIPT_PATH, File.join(podspec_dir, "utils", "create-dummy-hermes-xcframework.sh"))
        FileUtils.cp(PACKAGE_JSON_PATH, File.join(checkout_root, "package.json"))
        File.write(File.join(checkout_root, "index.js"), "")

        runner = <<~'RUBY'
            require "logger"
            require "cocoapods"
            require "pathname"

            Pod::Config.instance.installation_root = Pathname.new(ENV["TEST_CHECKOUT_ROOT"])
            if ENV["TEST_DEFINE_EXECUTABLE"] != "1"
                Pod.send(:remove_const, :Executable)
            end

            podspec_path = File.join(ENV["TEST_CHECKOUT_ROOT"], "sdks", "hermes-engine", "hermes-engine.podspec")
            Dir.chdir(File.dirname(podspec_path)) do
                spec = Pod::Specification.from_file(podspec_path)
                File.write(ENV["TEST_OUTPUT_PATH"], spec.to_pretty_json)
            end
        RUBY

        output_path = File.join(checkout_root, "hermes-engine.podspec.json")
        env = CLEARED_HERMES_ENV.merge(
            "RCT_BUILD_HERMES_FROM_SOURCE" => "true",
            "HERMES_COMMIT" => "0123456789abcdef0123456789abcdef01234567",
            "PATH" => "#{cmake_bin_dir}:#{ENV['PATH']}",
            "TEST_CHECKOUT_ROOT" => checkout_root,
            "TEST_DEFINE_EXECUTABLE" => define_executable ? "1" : "0",
            "TEST_OUTPUT_PATH" => output_path,
        )
        _, stderr, status = Open3.capture3(env, "ruby", "-e", runner)
        assert(status.success?, "Podspec evaluation failed:\n#{stderr}")
        return File.read(output_path)
    end

    def test_fromSourceSpecIsDeterministicAcrossCheckoutsAndCmakePaths
        Dir.mktmpdir do |tmpdir|
            checkout_a = File.join(tmpdir, "developer_a", "app", "node_modules", "react-native")
            checkout_b = File.join(tmpdir, "ci_runner", "workspace", "node_modules", "react-native")
            cmake_bin_a = File.join(tmpdir, "cmake_a", "bin")
            cmake_bin_b = File.join(tmpdir, "cmake_b", "bin")
            cmake_a = create_fake_cmake(cmake_bin_a)
            cmake_b = create_fake_cmake(cmake_bin_b)

            json_a = evaluate_podspec_in_checkout(checkout_a, cmake_bin_dir: cmake_bin_a)
            json_b = evaluate_podspec_in_checkout(checkout_b, cmake_bin_dir: cmake_bin_b)

            assert_equal(json_a, json_b)
            assert_equal(Digest::SHA1.hexdigest(json_a), Digest::SHA1.hexdigest(json_b))

            spec_a = JSON.parse(json_a)
            assert_equal(File.read(CREATE_DUMMY_SCRIPT_PATH).chomp, spec_a["prepare_command"])
            refute_includes(spec_a["prepare_command"], checkout_a)
            refute_includes(spec_a["prepare_command"], checkout_b)

            scripts = spec_a["script_phases"].map { |phase| phase["script"] }
            assert_equal(2, scripts.length)
            scripts.each do |script|
                refute_includes(script, cmake_a)
                refute_includes(script, cmake_b)
                refute_includes(script, checkout_a)
                refute_includes(script, checkout_b)

                _, stderr, status = Open3.capture3("/bin/bash", "-n", stdin_data: script)
                assert(status.success?, "Generated script failed bash syntax check:\n#{stderr}\n#{script}")
            end
        end
    end

    def test_fromSourceCmakeResolutionRespectsEnvAndPathFallback
        Dir.mktmpdir do |tmpdir|
            checkout = File.join(tmpdir, "node_modules", "react-native")
            fake_bin = File.join(tmpdir, "fake_bin")
            fake_cmake = create_fake_cmake(fake_bin)

            spec = JSON.parse(evaluate_podspec_in_checkout(checkout, cmake_bin_dir: fake_bin))
            first_script = spec["script_phases"].first["script"]
            resolution_snippet = first_script.lines.take_while { |line| !line.include?("build-hermesc-xcode.sh") }.join

            fake_react_native = File.join(tmpdir, "fake_rn")
            FileUtils.mkdir_p(File.join(fake_react_native, "scripts", "xcode"))
            File.write(File.join(fake_react_native, "scripts", "xcode", "with-environment.sh"), "")

            probe = "#{resolution_snippet}\nprintf '%s' \"$CMAKE_BINARY\"\n"

            # 1. Existing CMAKE_BINARY (e.g. from Pods.xcodeproj or .xcode.env) is preserved
            out, err, st = Open3.capture3(
                {"REACT_NATIVE_PATH" => fake_react_native, "CMAKE_BINARY" => "/custom/cmake"},
                "/bin/bash", "-c", probe
            )
            assert(st.success?, err)
            assert_equal("/custom/cmake", out)

            # 2. Resolves cmake from PATH when CMAKE_BINARY is unset
            out, err, st = Open3.capture3(
                {"REACT_NATIVE_PATH" => fake_react_native, "CMAKE_BINARY" => nil, "PATH" => "#{fake_bin}:/usr/bin:/bin"},
                "/bin/bash", "-c", probe
            )
            assert(st.success?, err)
            assert_equal(fake_cmake, out)

            # 3. Fails clearly when CMAKE_BINARY is unset and cmake is not on PATH
            _, err, st = Open3.capture3(
                {"REACT_NATIVE_PATH" => fake_react_native, "CMAKE_BINARY" => nil, "PATH" => ""},
                "/bin/bash", "-c", probe
            )
            refute(st.success?)
            assert_includes(err, "cmake not found")
        end
    end

    def test_fromSourceEvaluatesWithoutPodExecutable
        Dir.mktmpdir do |tmpdir|
            checkout = File.join(tmpdir, "node_modules", "react-native")
            fake_bin = File.join(tmpdir, "fake_bin")
            create_fake_cmake(fake_bin)

            spec = JSON.parse(evaluate_podspec_in_checkout(checkout, cmake_bin_dir: fake_bin, define_executable: false))
            assert_nil(spec["script_phases"])
            assert_equal(File.read(CREATE_DUMMY_SCRIPT_PATH).chomp, spec["prepare_command"])
        end
    end
end
