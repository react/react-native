#!/usr/bin/env python3
"""Reject missing, skipped, or failed Skia tests in a GoogleTest XML report.

This checks execution coverage, not the platform, GPU backend, or build identity.
The caller must retain its build and invocation evidence alongside the report.
"""

import argparse
import json
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[2]
TESTS = ROOT / "packages/react-native/ReactCommon/react/renderer/components/text/tests"
REQUIRED_SUITES = {
    "SkiaFrameTest", "SkiaHitTest", "SkiaParagraphTest", "SkiaAccessibilityTest"
}
TEST_PATTERN = re.compile(r"\bTEST(?:_F)?\s*\(\s*(Skia\w+Test)\s*,\s*(\w+)\s*\)")


def expected_tests(platform):
    expected = set()
    for path in sorted(TESTS.glob("Skia*Test.cpp")):
        cases = TEST_PATTERN.findall(path.read_text(encoding="utf-8"))
        if not cases:
            raise ValueError(f"No GoogleTest cases found in {path.name}")
        expected.update(f"{suite}.{test}" for suite, test in cases)
    # Explicit exclusions, not a general C++ preprocessor. New platform-only
    # cases fail closed until this list is updated alongside their tests.
    if platform == "ios":
        expected -= {
            "SkiaAccessibilityTest.retainedGroupOwnsTextOnEitherSideOfNativeControl",
            "SkiaFrameTest.imageRequestUpdatesKeepOneSceneNodeAndRejectLatePixels",
            "SkiaFrameTest.decodedPixelsLiveUntilTheLastImageNodeIsRemoved",
            "SkiaFrameTest.cacheAdmissionCollectsReleasedHardwareTilesAcrossSurfaces",
            "SkiaFrameTest.transformingEmbeddedAncestorPreservesNativeParent",
            "SkiaHitTest.transparentAncestorPreservesPresentedTouchTargets",
        }
    if not REQUIRED_SUITES.issubset(name.split(".", 1)[0] for name in expected):
        raise ValueError("Source inventory must cover all four Skia regression suites")
    return expected


def verify(report, expected):
    if not expected:
        raise ValueError("Expected test inventory is empty")
    max_bytes = 16 * 1024 * 1024
    with Path(report).open("rb") as stream:
        data = stream.read(max_bytes + 1)
    if len(data) > max_bytes:
        raise ValueError("Test report exceeds 16 MiB")
    # GoogleTest emits UTF-8. Reject alternate encodings before checking XML
    # declarations, including BOM-less UTF-16 that otherwise decodes as NULs.
    text = data.decode("utf-8-sig")
    if "\u0000" in text:
        raise ValueError("Test report must use UTF-8 XML")
    if "<!DOCTYPE" in text.upper() or "<!ENTITY" in text.upper():
        raise ValueError("DTD/entity declarations are not supported")
    root = ElementTree.fromstring(text)
    if root.tag not in ("testsuites", "testsuite"):
        raise ValueError("Expected a GoogleTest testsuites/testsuite XML report")
    # Suite/environment failures can be emitted as unnamed test cases outside
    # the source inventory. They must fail the gate even if every named case ran.
    report_has_failures = any(node.tag in ("failure", "error") for node in root.iter())
    for node in root.iter():
        if node.tag not in ("testsuites", "testsuite"):
            continue
        for attribute in ("failures", "errors"):
            value = node.get(attribute)
            if value is not None:
                if re.fullmatch(r"[0-9]+", value) is None:
                    raise ValueError(f"Invalid {attribute} count: {value!r}")
                report_has_failures |= int(value) != 0
    seen = {}
    for suite in root.iter("testsuite"):
        for test in suite.findall("testcase"):
            name = (
                f"{test.get('classname', suite.get('name', ''))}.{test.get('name', '')}"
            )
            if name in seen:
                raise ValueError(f"Duplicate test result: {name}")
            seen[name] = test
    suites = {name.split(".", 1)[0] for name in expected}
    observed = {name for name in seen if name.split(".", 1)[0] in suites}
    missing = sorted(expected - observed)
    unexpected = sorted(observed - expected)
    failed = []
    for name in sorted(expected & seen.keys()):
        test = seen[name]
        if (
            test.get("status") != "run"
            or test.get("result") != "completed"
            or any(
                test.find(tag) is not None for tag in ("failure", "error", "skipped")
            )
        ):
            failed.append(name)
    return {
        "status": "passed"
        if not missing and not unexpected and not failed and not report_has_failures
        else "failed",
        "report_has_failures": report_has_failures,
        "expected": len(expected),
        "observed": len(observed),
        "unexpected": unexpected,
        "missing": missing,
        "not_passed": failed,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--platform", required=True, choices=("ios", "android"))
    args = parser.parse_args()
    try:
        expected = expected_tests(args.platform)
        result = verify(args.report, expected)
        result["platform_requested"] = args.platform
    except (OSError, ValueError, ElementTree.ParseError) as error:
        result = {"status": "failed", "error": str(error)}
    print(json.dumps(result, indent=2))
    return 0 if result["status"] == "passed" else 1


if __name__ == "__main__":
    sys.exit(main())
