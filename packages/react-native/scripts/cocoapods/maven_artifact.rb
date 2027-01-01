# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

require 'open3'

module ReactNativeMavenArtifact
    # Cache only conclusive HEAD responses for the duration of pod install.
    @available = {}

    def self.find_available(urls)
        errors = []
        urls.each do |url|
            next if url.empty? || url.match?(%r{/1000\.0\.0(?:-SNAPSHOT)?/})

            unless @available.key?(url)
                code, status = Open3.capture2(
                    'curl', '--silent', '--head', '--location', '--output', File::NULL,
                    '--write-out', '%{http_code}', '--retry', '2', '--retry-all-errors',
                    '--retry-max-time', '20', '--connect-timeout', '5', '--max-time', '15', '--', url
                )
                unless status.success? && ['200', '404', '410'].include?(code)
                    errors << (status.success? ? "HTTP #{code}" : "curl exit #{status.exitstatus}")
                    next
                end
                @available[url] = code == '200'
            end
            return url if @available[url]
        end

        unless errors.empty?
            raise "Could not determine prebuilt artifact availability (#{errors.join(', ')}). Check Maven repository access and retry pod install. To build from source, set RCT_USE_RN_DEP=0, RCT_USE_PREBUILT_RNCORE=0 and RCT_BUILD_HERMES_FROM_SOURCE=true."
        end
        nil
    end
end
