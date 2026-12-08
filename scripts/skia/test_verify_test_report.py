"""Tests for the report gate; these do not execute the Skia renderer."""

import importlib.util
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location(
    "report_gate", Path(__file__).with_name("verify-test-report.py")
)
GATE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GATE)


class ReportGateTest(unittest.TestCase):
    def check(self, xml, expected=None):
        with tempfile.TemporaryDirectory() as directory:
            report = Path(directory) / "report.xml"
            report.write_bytes(xml if isinstance(xml, bytes) else xml.encode("utf-8"))
            return GATE.verify(
                report, {"SkiaFrameTest.example"} if expected is None else expected
            )

    def report(self, attributes="", body=""):
        return (
            '<testsuites><testsuite name="SkiaFrameTest">'
            f'<testcase name="example" {attributes}>{body}</testcase>'
            "</testsuite></testsuites>"
        )

    def test_completed_case_passes(self):
        result = self.check(self.report('status="run" result="completed"'))
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["observed"], 1)

    def test_empty_report_fails(self):
        self.assertEqual(self.check("<testsuites/>")["status"], "failed")

    def test_skipped_case_fails(self):
        for attributes, body in (
            ('status="run" result="skipped"', ""),
            ('status="run" result="completed"', "<skipped/>"),
            ('status="notrun" result="suppressed"', ""),
            ("", ""),
        ):
            with self.subTest(attributes=attributes, body=body):
                self.assertEqual(
                    self.check(self.report(attributes, body))["status"], "failed"
                )

    def test_failure_and_error_fail(self):
        for tag in ("failure", "error"):
            self.assertEqual(
                self.check(self.report('status="run" result="completed"', f"<{tag}/>"))[
                    "status"
                ],
                "failed",
            )

    def test_missing_case_fails(self):
        result = self.check(
            self.report('status="run" result="completed"'),
            {"SkiaFrameTest.example", "SkiaFrameTest.missing"},
        )
        self.assertEqual(result["missing"], ["SkiaFrameTest.missing"])

    def test_unexpected_case_in_selected_suite_fails(self):
        xml = self.report('status="run" result="completed"')
        extra = '<testcase name="androidOnly" status="run" result="completed"/>'
        result = self.check(xml.replace("</testsuite>", extra + "</testsuite>"))
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["unexpected"], ["SkiaFrameTest.androidOnly"])
        self.assertEqual(result["observed"], 2)

    def test_additional_passing_suite_is_outside_inventory(self):
        xml = self.report('status="run" result="completed"')
        extra = '<testsuite name="Other"><testcase name="ok" status="run" result="completed"/></testsuite>'
        result = self.check(xml.replace("</testsuites>", extra + "</testsuites>"))
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["observed"], 1)

    def test_duplicate_case_is_rejected(self):
        xml = self.report('status="run" result="completed"')
        xml = xml.replace("</testsuite>", '<testcase name="example"/></testsuite>')
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            self.check(xml)

    def test_empty_inventory_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "empty"):
            self.check("<testsuites/>", set())

    def test_wrong_root_and_dtd_are_rejected(self):
        for xml in ("<html/>", "<!DOCTYPE testsuites><testsuites/>"):
            with self.assertRaises(ValueError):
                self.check(xml)

    def test_suite_and_environment_failures_outside_inventory_fail(self):
        passed = self.report('status="run" result="completed"')
        for tag in ("failure", "error"):
            extra_case = (
                '<testcase name="" classname="" status="run" result="completed">'
                f'<{tag} message="ad-hoc failure"/></testcase>'
            )
            for xml in (
                passed.replace("</testsuite>", extra_case + "</testsuite>"),
                passed.replace(
                    "</testsuites>",
                    '<testsuite name="NonTestSuiteFailure">'
                    + extra_case
                    + "</testsuite></testsuites>",
                ),
                passed.replace("</testsuites>", f"<{tag}/></testsuites>"),
            ):
                with self.subTest(tag=tag, xml=xml):
                    result = self.check(xml)
                    self.assertEqual(result["status"], "failed")
                    self.assertTrue(result["report_has_failures"])
                    self.assertEqual(result["missing"], [])
                    self.assertEqual(result["not_passed"], [])

    def test_nonzero_summary_failure_counts_fail(self):
        passed = self.report('status="run" result="completed"')
        for element in ("testsuites", "testsuite"):
            for attribute in ("failures", "errors"):
                for value in ("1", "2"):
                    with self.subTest(
                        element=element, attribute=attribute, value=value
                    ):
                        opening = (
                            "<testsuites>"
                            if element == "testsuites"
                            else "<testsuite name="
                        )
                        replacement = (
                            f'<testsuites {attribute}="{value}">'
                            if element == "testsuites"
                            else f'<testsuite {attribute}="{value}" name='
                        )
                        xml = passed.replace(opening, replacement, 1)
                        self.assertEqual(self.check(xml)["status"], "failed")

    def test_invalid_summary_failure_counts_are_rejected(self):
        passed = self.report('status="run" result="completed"')
        for attribute in ("failures", "errors"):
            for value in ("-1", "false", "", "1.0", " "):
                with (
                    self.subTest(attribute=attribute, value=value),
                    self.assertRaises(ValueError),
                ):
                    self.check(
                        passed.replace(
                            "<testsuites>", f'<testsuites {attribute}="{value}">'
                        )
                    )

    def test_zero_summary_counts_pass(self):
        xml = self.report('status="run" result="completed"')
        xml = xml.replace("<testsuites>", '<testsuites failures="0" errors="0">')
        self.assertEqual(self.check(xml)["status"], "passed")

    def test_alternate_xml_encodings_cannot_bypass_dtd_guard(self):
        xml = '<!DOCTYPE testsuites [<!ENTITY ok "completed">]>' + self.report(
            'status="run" result="&ok;"'
        )
        for encoding in (
            "utf-8",
            "utf-16",
            "utf-16-le",
            "utf-16-be",
            "utf-32",
            "utf-32-le",
            "utf-32-be",
        ):
            with self.subTest(encoding=encoding), self.assertRaises(ValueError):
                self.check(xml.encode(encoding))

    def test_new_suite_must_run_on_both_platforms(self):
        with tempfile.TemporaryDirectory() as directory:
            sources = Path(directory)
            suites = []
            for suite in GATE.REQUIRED_SUITES:
                (sources / f"{suite}.cpp").write_text(
                    f"TEST({suite}, example) {{}}", encoding="utf-8"
                )
                suites.append(
                    f'<testsuite name="{suite}"><testcase name="example" '
                    'status="run" result="completed"/></testsuite>'
                )
            report = "<testsuites>" + "".join(suites) + "</testsuites>"
            (sources / "SkiaResourceTest.cpp").write_text(
                "TEST(SkiaResourceTest, releasesBudget) {}", encoding="utf-8"
            )
            with patch.object(GATE, "TESTS", sources):
                for platform in ("android", "ios"):
                    with self.subTest(platform=platform):
                        result = self.check(report, GATE.expected_tests(platform))
                        self.assertEqual(result["status"], "failed")
                        self.assertEqual(result["missing"], ["SkiaResourceTest.releasesBudget"])

    def test_source_inventory_includes_new_regressions(self):
        android = GATE.expected_tests("android")
        ios = GATE.expected_tests("ios")
        self.assertEqual(
            android - ios,
            {
                "SkiaAccessibilityTest.retainedGroupOwnsTextOnEitherSideOfNativeControl",
                "SkiaFrameTest.decodedPixelsLiveUntilTheLastImageNodeIsRemoved",
                "SkiaFrameTest.cacheAdmissionCollectsReleasedHardwareTilesAcrossSurfaces",
                "SkiaFrameTest.imageRequestUpdatesKeepOneSceneNodeAndRejectLatePixels",
                "SkiaFrameTest.transformingEmbeddedAncestorPreservesNativeParent",
                "SkiaHitTest.transparentAncestorPreservesPresentedTouchTargets",
            },
        )
        self.assertTrue(ios < android)
        self.assertIn(
            "SkiaFrameTest.repeatedAnimationUpdatesPreserveFilteredRasterVersions", ios
        )
        self.assertIn(
            "SkiaFrameTest.repeatedVirtualPropsPreserveFilteredRasterVersions", ios
        )


if __name__ == "__main__":
    unittest.main()
