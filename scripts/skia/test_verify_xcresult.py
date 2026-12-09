"""Synthetic attachment-gate tests, not iOS execution evidence."""

import importlib.util
import io
import json
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch
from xml.etree import ElementTree

SPEC = importlib.util.spec_from_file_location(
    "xcresult_gate", Path(__file__).with_name("verify-xcresult.py")
)
GATE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GATE)


class AttachmentGateTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / "report.xml").write_text("<testsuites/>", encoding="utf-8")

    def manifest(
        self, name="report.xml", owner="RCTSkiaGoogleTests/testSkiaRegressions()"
    ):
        return [
            {
                "testIdentifier": owner,
                "attachments": [
                    {
                        "suggestedHumanReadableName": "skia-gtest.xml",
                        "exportedFileName": name,
                    }
                ],
            }
        ]

    def test_full_host_requires_each_source_method_to_pass_once(self):
        (self.root / "RCTSkiaExampleTests.mm").write_text(
            "@implementation Helper\n- (void)testHelper {}\n@end\n"
            "@implementation RCTSkiaExampleTests\n- (void)testRender\n{}\n@end\n"
        )
        expected = GATE.host_inventory(self.root)
        name = "RCTSkiaExampleTests/testRender"
        self.assertEqual(expected, {name})
        case = {"nodeType": "Test Case", "result": "Passed", "nodeIdentifier": name}
        bundle = {"nodeType": "Unit test bundle", "name": "React-SkiaTests-Unit-Regression"}
        tree = {
            "devices": [{}],
            "testPlanConfigurations": [{}],
            "testNodes": [{"children": [bundle]}],
        }
        bundle["children"] = [case]
        self.assertEqual(GATE.verify_host(tree, expected), 1)
        for cases in (
            [], [case, case], [dict(case, result="Skipped")],
            [dict(case, nodeIdentifier="Other/testRender")],
            [dict(case, children=[case])],
        ):
            with self.subTest(cases=cases), self.assertRaises(ValueError):
                bundle["children"] = cases
                GATE.verify_host(tree, expected)

    def test_accepts_expected_owner_and_report(self):
        self.assertEqual(
            GATE.reports_from_manifest(self.manifest(), self.root),
            [(self.root / "report.xml").resolve()],
        )

    def test_xcode_export_name_with_iteration_and_uuid_passes(self):
        manifest = self.manifest()
        manifest[0]["attachments"][0]["suggestedHumanReadableName"] = (
            "skia-gtest_0_91742335-B184-4410-BB67-D9231192F02B.xml"
        )
        self.assertEqual(
            GATE.reports_from_manifest(manifest, self.root),
            [(self.root / "report.xml").resolve()],
        )

    def test_unrelated_xml_attachment_name_fails(self):
        for name in ("skia-gtest-other.xml", "skia-gtest_0_invalid.xml", "other.xml"):
            manifest = self.manifest()
            manifest[0]["attachments"][0]["suggestedHumanReadableName"] = name
            with self.subTest(name=name), self.assertRaises(ValueError):
                GATE.reports_from_manifest(manifest, self.root)

    def test_empty_and_unrelated_attachments_fail(self):
        for manifest in ([], [{"attachments": []}]):
            with self.assertRaisesRegex(ValueError, "No Skia"):
                GATE.reports_from_manifest(manifest, self.root)

    def test_unexpected_owner_fails(self):
        with self.assertRaisesRegex(ValueError, "owner"):
            GATE.reports_from_manifest(self.manifest(owner="Other/test"), self.root)

    def test_owner_prefix_and_suffix_collisions_fail(self):
        for owner in (
            "NotRCTSkiaGoogleTests/testSkiaRegressions()",
            "RCTSkiaGoogleTests/testSkiaRegressionsDifferent()",
            "RCTSkiaGoogleTests/testSkiaRegressions()/Other",
            "Target/NotRCTSkiaGoogleTests/testSkiaRegressions()",
            None,
        ):
            with self.subTest(owner=owner), self.assertRaisesRegex(ValueError, "owner"):
                GATE.reports_from_manifest(self.manifest(owner=owner), self.root)

    def test_expected_owner_with_target_prefix_or_without_parentheses_passes(self):
        for owner in (
            "RCTSkiaGoogleTests/testSkiaRegressions",
            "React-SkiaTests-Unit-Regression/RCTSkiaGoogleTests/testSkiaRegressions()",
            "React-SkiaTests-Unit-Regression/RCTSkiaGoogleTests/testSkiaRegressions",
        ):
            with self.subTest(owner=owner):
                self.assertEqual(
                    GATE.reports_from_manifest(self.manifest(owner=owner), self.root),
                    [(self.root / "report.xml").resolve()],
                )

    def test_missing_file_and_path_escape_fail(self):
        for name in ("missing.xml", "../report.xml", "/outside.xml"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                GATE.reports_from_manifest(self.manifest(name), self.root)

    def test_duplicate_attachment_fails(self):
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            GATE.reports_from_manifest(self.manifest() * 2, self.root)

    def invoke_main(
        self, missing=False, reuse=False, failure=False, invalid_encoding=False, summary=None, options=()
    ):
        bundle = self.root / "synthetic.xcresult"
        bundle.mkdir()
        output = self.root / "export"
        if reuse:
            output.mkdir()

        def export(command, check, stdout):
            self.assertTrue(check)
            self.assertIs(stdout, GATE.sys.stderr)
            self.assertEqual(
                command[:4], ["xcrun", "xcresulttool", "export", "attachments"]
            )
            (output / "manifest.json").write_text(json.dumps(self.manifest()))
            inventory = sorted(GATE.GATE.expected_tests("ios"))
            if missing:
                inventory.pop()
            xml = ElementTree.Element("testsuites")
            for name in inventory:
                suite, case = name.split(".", 1)
                group = ElementTree.SubElement(xml, "testsuite", name=suite)
                ElementTree.SubElement(
                    group, "testcase", name=case, status="run", result="completed"
                )
            if failure:
                group = ElementTree.SubElement(
                    xml, "testsuite", name="NonTestSuiteFailure"
                )
                case = ElementTree.SubElement(
                    group,
                    "testcase",
                    name="",
                    classname="",
                    status="run",
                    result="completed",
                )
                ElementTree.SubElement(
                    case, "failure", message="environment teardown failed"
                )
            ElementTree.ElementTree(xml).write(
                output / "report.xml",
                encoding="utf-16" if invalid_encoding else "utf-8",
            )

        stdout = io.StringIO()
        with (
            patch.object(
                GATE.sys, "argv", ["gate", str(bundle), "--output-dir", str(output), *options]
            ),
            patch.object(GATE.subprocess, "run", side_effect=export) as runner,
            patch.object(
                GATE.subprocess, "check_output",
                return_value=json.dumps(
                    {"result": "Passed", "failedTests": 0} if summary is None else summary
                ).encode(),
            ),
            redirect_stdout(stdout),
        ):
            status = GATE.main()
        return status, json.loads(stdout.getvalue()), runner.call_count

    def test_main_verifies_entire_source_inventory(self):
        status, result, calls = self.invoke_main()
        self.assertEqual((status, result["status"], calls), (0, "passed", 1))
        self.assertEqual(
            result["reports"][0]["observed"], len(GATE.GATE.expected_tests("ios"))
        )

    def test_main_rejects_unsuccessful_bundle_before_export(self):
        for summary in (
            {"result": "Failed", "failedTests": 1},
            {"result": "unknown", "failedTests": 0},
            {"result": "Passed", "failedTests": 1},
            {},
        ):
            with self.subTest(summary=summary), tempfile.TemporaryDirectory() as path:
                with patch.object(self, "root", Path(path)):
                    status, result, exports = self.invoke_main(summary=summary)
                self.assertEqual((status, result["status"], exports), (1, "failed", 0))

    def test_physical_device_checks_every_result_destination(self):
        target = {"deviceId": "phone", "platform": "iOS"}
        simulator = {"deviceId": "phone", "platform": "iOS Simulator"}
        other = {"deviceId": "other", "platform": "iOS"}
        for devices, accepted in (
            ([target], True), ([simulator], False), ([target, other], False), ([], False)
        ):
            with self.subTest(devices=devices), tempfile.TemporaryDirectory() as path:
                summary = {
                    "result": "Passed", "failedTests": 0,
                    "devicesAndConfigurations": [{"device": d} for d in devices],
                }
                with patch.object(self, "root", Path(path)):
                    status, result, exports = self.invoke_main(
                        summary=summary, options=("--physical-device", "phone")
                    )
                self.assertEqual((status, exports), (0, 1) if accepted else (1, 0))
                self.assertEqual(result.get("physical_device"), "phone" if accepted else None)

    def test_main_rejects_incomplete_source_inventory(self):
        status, result, calls = self.invoke_main(missing=True)
        self.assertEqual((status, result["status"], calls), (1, "failed", 1))
        self.assertEqual(len(result["reports"][0]["missing"]), 1)

    def test_main_rejects_failure_outside_source_inventory(self):
        status, result, calls = self.invoke_main(failure=True)
        self.assertEqual((status, result["status"], calls), (1, "failed", 1))
        self.assertTrue(result["reports"][0]["report_has_failures"])

    def test_main_reports_invalid_encoding_as_failure(self):
        status, result, calls = self.invoke_main(invalid_encoding=True)
        self.assertEqual((status, result["status"], calls), (1, "failed", 1))
        self.assertIn("error", result)

    def test_main_rejects_reused_output_before_export(self):
        status, result, calls = self.invoke_main(reuse=True)
        self.assertEqual((status, result["status"], calls), (1, "failed", 0))

    def test_invalid_manifest_type_fails(self):
        with self.assertRaises(ValueError):
            GATE.reports_from_manifest({}, self.root)


if __name__ == "__main__":
    unittest.main()
