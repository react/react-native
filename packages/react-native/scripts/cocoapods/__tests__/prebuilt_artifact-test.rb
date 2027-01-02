# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require "test/unit"
require "socket"
require_relative "../rncore"
require_relative "../rndependencies"
require_relative "../../../sdks/hermes-engine/hermes-utils"

class PrebuiltArtifactTests < Test::Unit::TestCase
    def with_repository(statuses)
        server = TCPServer.new("127.0.0.1", 0)
        previous = ENV["ENTERPRISE_REPOSITORY"]
        ENV["ENTERPRISE_REPOSITORY"] = "http://127.0.0.1:#{server.addr[1]}"
        thread = Thread.new do
            loop do
                socket = server.accept
                socket.gets("\r\n\r\n")
                status = statuses.length > 1 ? statuses.shift : statuses.first
                socket.write("HTTP/1.1 #{status}\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")
                socket.close
            end
        end
        yield ENV["ENTERPRISE_REPOSITORY"]
    ensure
        ENV["ENTERPRISE_REPOSITORY"] = previous
        thread&.kill&.join
        server&.close
    end

    def test_hermes_does_not_select_source_on_an_inconclusive_probe
        with_repository(["403 Forbidden"]) do
            assert_raise(RuntimeError) { hermes_source_type("0.88.1", ".") }
        end
    end

    def test_core_and_dependencies_do_not_treat_a_repository_error_as_missing
        with_repository(["403 Forbidden"]) do
            [ReactNativeCoreUtils, ReactNativeDependenciesUtils].each do |component|
                assert_raise(RuntimeError) { component.release_artifact_exists("0.88.1") }
            end
        end
    end

    def test_transient_failure_then_success_uses_prebuilt_hermes
        with_repository(["503 Service Unavailable", "200 OK"]) do
            assert_equal(HermesEngineSourceType::DOWNLOAD_PREBUILD_RELEASE_TARBALL, hermes_source_type("0.88.1", "."))
        end
    end

    def test_a_healthy_repository_is_used_after_an_inconclusive_mirror
        with_repository(["403 Forbidden", "200 OK"]) do |root|
            assert_equal("#{root}/central", ReactNativeMavenArtifact.find_available(["#{root}/mirror", "#{root}/central"]))
            assert_equal("#{root}/mirror", ReactNativeMavenArtifact.find_available(["#{root}/mirror"]))
        end
    end

    def test_a_missing_artifact_on_one_repository_does_not_hide_a_failed_probe
        with_repository(["403 Forbidden", "404 Not Found"]) do |root|
            error = assert_raise(RuntimeError) { ReactNativeMavenArtifact.find_available(["#{root}/mirror", "#{root}/central"]) }
            assert_include(error.message, "RCT_USE_RN_DEP=0, RCT_USE_PREBUILT_RNCORE=0 and RCT_BUILD_HERMES_FROM_SOURCE=true")
        end
    end

    def test_missing_artifacts_still_allow_a_source_build
        with_repository(["404 Not Found"]) do
            assert_equal(HermesEngineSourceType::BUILD_FROM_GITHUB_STABLE_BRANCH, hermes_source_type("0.88.1", "."))
            assert_false(ReactNativeCoreUtils.release_artifact_exists("0.88.1"))
            assert_false(ReactNativeDependenciesUtils.release_artifact_exists("0.88.1"))
        end
    end
end
