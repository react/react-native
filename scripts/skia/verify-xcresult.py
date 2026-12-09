#!/usr/bin/env python3
"""Export and verify every Skia GoogleTest attachment in an XCTest result.

Use a fresh result bundle and output folder for each invocation.
For --full-host, run from the source checkout used to build the regression host.
"""

import argparse
import importlib.util
import json
import re
import subprocess
import sys
from pathlib import Path

SPEC = importlib.util.spec_from_file_location(
    "skia_report_gate", Path(__file__).with_name("verify-test-report.py")
)
GATE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GATE)


def reports_from_manifest(manifest, directory):
    if not isinstance(manifest, list):
        raise ValueError("Expected an xcresult attachment manifest array")
    root = directory.resolve()
    reports = []
    for test in manifest:
        attachments = test.get("attachments", [])
        if isinstance(attachments, dict):
            attachments = [attachments]
        for attachment in attachments:
            # xcresulttool appends an iteration number and attachment UUID.
            name = attachment.get("suggestedHumanReadableName", "")
            if (
                not isinstance(name, str)
                or re.fullmatch(
                    r"skia-gtest(?:_\d+_[0-9A-Fa-f]{8}(?:-[0-9A-Fa-f]{4}){3}-[0-9A-Fa-f]{12})?\.xml",
                    name,
                )
                is None
            ):
                continue
            owner = test.get("testIdentifier", "")
            if not isinstance(owner, str):
                raise ValueError("Skia report has an unexpected XCTest owner")
            # Accept an optional target path prefix and optional method (), but
            # match complete class/method components, never arbitrary substrings.
            parts = owner.split("/")
            if (
                len(parts) < 2
                or parts[-2] != "RCTSkiaGoogleTests"
                or parts[-1] not in ("testSkiaRegressions", "testSkiaRegressions()")
            ):
                raise ValueError("Skia report has an unexpected XCTest owner")
            name = attachment.get("exportedFileName")
            if not isinstance(name, str) or not name:
                raise ValueError("Missing exported report name")
            report = (root / name).resolve()
            if report.parent != root or not report.is_file():
                raise ValueError(
                    "Exported report must be a file inside the output directory"
                )
            if report in reports:
                raise ValueError("Duplicate exported Skia report")
            reports.append(report)
    if not reports:
        raise ValueError(
            "No Skia GoogleTest attachment found; zero reports is not a pass"
        )
    return reports


def host_inventory(directory):
    expected = set()
    for path in directory.glob("RCTSkia*Tests.mm"):
        # The regression pod includes the XCTestCase matching each filename.
        body = re.search(
            rf"^@implementation\s+{re.escape(path.stem)}\b(.*?)^@end",
            path.read_text(encoding="utf-8"),
            re.MULTILINE | re.DOTALL,
        )
        methods = re.findall(
            r"^-\s*\(void\)\s*(test\w+)\s*\{", body[1] if body else "", re.MULTILINE
        )
        if not methods:
            raise ValueError(f"No XCTest methods found in {path.name}")
        expected.update(f"{path.stem}/{method}" for method in methods)
    if not expected:
        raise ValueError("Empty Skia XCTest source inventory")
    return expected


def verify_host(tree, expected):
    if len(tree["devices"]) != 1 or len(tree["testPlanConfigurations"]) != 1:
        raise ValueError("Full host verification requires one device and configuration")
    bundles = [
        bundle
        for plan in tree["testNodes"]
        for bundle in plan.get("children", [])
        if bundle.get("nodeType") == "Unit test bundle"
        and bundle.get("name") == "React-SkiaTests-Unit-Regression"
    ]
    if len(bundles) != 1:
        raise ValueError("Expected one Skia regression test bundle")
    pending = list(bundles[0].get("children", []))
    passed = set()
    while pending:
        node = pending.pop()
        if node.get("nodeType") == "Test Case":
            name = node["nodeIdentifier"].removesuffix("()")
            if node.get("result") != "Passed" or name in passed or node.get("children"):
                raise ValueError(f"Expected a single passing execution of {name}")
            passed.add(name)
        else:
            pending.extend(node.get("children", []))
    if passed != expected:
        raise ValueError(
            f"XCTest inventory mismatch: missing {sorted(expected - passed)}, "
            f"unexpected {sorted(passed - expected)}"
        )
    return len(passed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument(
        "--full-host",
        action="store_true",
        help="Require every Skia XCTest in this checkout to pass once on one destination",
    )
    parser.add_argument(
        "--physical-device", metavar="UDID",
        help="Require every test destination to be the specified physical iOS device",
    )
    args = parser.parse_args()
    try:
        if not args.result.is_dir():
            raise ValueError("XCTest result bundle is missing")
        args.output_dir.mkdir(parents=True, exist_ok=False)
        def test_results(section):
            return json.loads(subprocess.check_output([
                "xcrun", "xcresulttool", "get", "test-results", section,
                "--path", str(args.result),
            ]))

        summary = test_results("summary")
        if summary.get("result") != "Passed" or summary.get("failedTests") != 0:
            raise ValueError(
                f"XCTest result: {summary.get('result')}, "
                f"failed tests: {summary.get('failedTests')}"
            )
        host = {}
        if args.physical_device is not None:
            destinations = summary.get("devicesAndConfigurations")
            if not destinations or any(
                entry["device"].get("platform") != "iOS"
                or entry["device"].get("deviceId") != args.physical_device
                for entry in destinations
            ):
                raise ValueError(f"Expected physical iOS destination {args.physical_device}")
            host["physical_device"] = args.physical_device
        if args.full_host:
            expected = host_inventory(
                GATE.ROOT / "packages/react-native/React/Tests/Fabric"
            )
            host["passed_host_tests"] = verify_host(test_results("tests"), expected)
        subprocess.run(
            [
                "xcrun",
                "xcresulttool",
                "export",
                "attachments",
                "--path",
                str(args.result),
                "--output-path",
                str(args.output_dir),
            ],
            check=True,
            stdout=sys.stderr,
        )
        manifest = json.loads(
            (args.output_dir / "manifest.json").read_text(encoding="utf-8")
        )
        reports = reports_from_manifest(manifest, args.output_dir)
        results = [
            {"report": str(report), **GATE.verify(report, GATE.expected_tests("ios"))}
            for report in reports
        ]
        success = all(result["status"] == "passed" for result in results)
        print(
            json.dumps(
                {"status": "passed" if success else "failed", "reports": results, **host},
                indent=2,
            )
        )
        return 0 if success else 1
    except (
        KeyError,
        OSError,
        ValueError,
        TypeError,
        AttributeError,
        GATE.ElementTree.ParseError,
        subprocess.CalledProcessError,
    ) as error:
        print(json.dumps({"status": "failed", "error": str(error)}, indent=2))
        return 1


if __name__ == "__main__":
    sys.exit(main())
