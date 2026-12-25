# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "test/unit"
require "etc"
require_relative "../../../sdks/hermes-engine/hermes-utils.rb"

class HermesUtilsTests < Test::Unit::TestCase
    ENV_KEYS = ['HERMES_ENGINE_TARBALL_PATH', 'REACT_NATIVE_OVERRIDE_HERMES_DIR']

    def setup
        @original_env = ENV_KEYS.to_h { |key| [key, ENV[key]] }
        @tmp_dir = File.join(Etc.systmpdir, "hermes-utils-test-#{Process.pid}")
        Dir.mkdir(@tmp_dir)
        define_singleton_method(:hermes_log) { |*| }
    end

    def teardown
        @original_env.each { |key, value| ENV[key] = value }
        Dir.children(@tmp_dir).each do |folder|
            folder_path = File.join(@tmp_dir, folder)
            Dir.children(folder_path).each { |file| File.delete(File.join(folder_path, file)) }
            Dir.rmdir(folder_path)
        end
        Dir.rmdir(@tmp_dir)
    end

    def test_localPrebuiltTarball_whenPathContainsOnlyAscii_keepsThePath
        tarball_path = create_tarball("ascii")
        ENV['HERMES_ENGINE_TARBALL_PATH'] = tarball_path

        assert_equal({:http => "file://#{tarball_path}"}, podspec_source_local_prebuilt_tarball())
    end

    def test_localPrebuiltTarball_whenPathContainsSpaces_returnsEscapedFileUri
        ENV['HERMES_ENGINE_TARBALL_PATH'] = create_tarball("with space")

        assert_equal({:http => "file://#{@tmp_dir}/with%20space/hermes.tar.gz"}, podspec_source_local_prebuilt_tarball())
    end

    def test_localPrebuiltTarball_whenPathContainsUnicode_returnsEscapedFileUri
        ENV['HERMES_ENGINE_TARBALL_PATH'] = create_tarball("💻dev")

        assert_equal({:http => "file://#{@tmp_dir}/%F0%9F%92%BBdev/hermes.tar.gz"}, podspec_source_local_prebuilt_tarball())
    end

    def test_localSourceDir_whenPodsPathContainsUnicode_returnsEscapedFileUri
        artifacts_path = create_folder("💻dev")
        ENV['REACT_NATIVE_OVERRIDE_HERMES_DIR'] = create_folder("hermes")
        define_singleton_method(:artifacts_dir) { artifacts_path }
        define_singleton_method(:system) { |*| true }

        assert_equal(
            {:http => "file://#{@tmp_dir}/%F0%9F%92%BBdev/hermes-engine-from-local-source-dir.tar.gz"},
            podspec_source_build_from_local_source_dir(nil),
        )
    end

    def create_folder(name)
        path = File.join(@tmp_dir, name)
        Dir.mkdir(path)
        return path
    end

    def create_tarball(folder)
        path = File.join(create_folder(folder), "hermes.tar.gz")
        File.write(path, "")
        return path
    end
end
