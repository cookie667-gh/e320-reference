import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


EFI = Path(__file__).resolve().parents[1]
EDK2 = os.environ.get("E320_EDK2")
INVALID_LANGUAGE = "0x8000000000000020"


@unittest.skipUnless(EDK2, "set E320_EDK2 to the pinned EDK II checkout")
class HiiLanguagesHostTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        binary = Path(temp.name) / "hii-language-host"
        headers = Path(EDK2) / "MdePkg" / "Include"
        subprocess.run(
            [os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
             "-Wno-unused-parameter", "-fshort-wchar", "-ffunction-sections", "-fdata-sections",
             "-Wl,--gc-sections", "-DINSPECTOR_HII_LANGUAGES=1", "-I", headers,
             "-I", headers / "X64", EFI / "HiiLanguages.c", EFI / "Memory.c",
             EFI / "tests" / "HiiLanguagesHost.c", "-o", binary],
            check=True,
        )
        result = subprocess.run([binary], check=True, text=True, capture_output=True)
        cls.reports = {record["case"]: record["string_languages"]
                       for record in map(json.loads, result.stdout.splitlines())}

    def row(self, case):
        return self.reports[case][0]

    def test_success_and_retry(self):
        self.assertEqual(self.row("simple")["codes"], ["en-US"])
        self.assertEqual(self.row("simple")["state"], "complete")
        self.assertEqual(self.row("retry")["codes"][1:], ["es", "ja"])
        self.assertEqual(self.row("retry")["codes"][0].split("-")[:2], ["en", "x"])
        codes = self.row("secondary-retry")["secondary"][0]["codes"]
        self.assertEqual(codes[0].split("-")[:2], ["en", "x"])
        self.assertEqual(codes[1], "ja")

    def test_invalid_primary_data_never_reaches_secondary(self):
        for case, reason in {
            "unterminated": "missing-nul", "bad-code": "invalid-language-code",
            "invalid-required": "invalid-required-size", "oversize": "invalid-required-size",
            "inconsistent-success": "inconsistent-success-size", "retry-limit": "retry-limit",
            "too-many": "language-count-limit", "capacity-violation": "write-past-capacity",
            "retry-shrank": "inconsistent-success-size", "data-after-nul": "data-after-nul",
        }.items():
            with self.subTest(case=case):
                row = self.row(case)
                self.assertEqual((row["state"], row["reason"]), ("error", reason))
                self.assertIsNone(row["codes"])
                self.assertEqual(row["secondary"], [])

    def test_secondary_boundaries_and_documented_invalid_language(self):
        row = self.row("secondary")
        self.assertEqual(row["state"], "complete")
        self.assertEqual(row["codes"], ["en-US", "fr-FR", "ja-JP"])
        self.assertEqual([item["primary"] for item in row["secondary"]], ["en-US", "ja-JP"])
        self.assertEqual(row["secondary"][0]["codes"], ["fr-FR"])
        self.assertEqual(row["secondary"][1]["status"]["code"], INVALID_LANGUAGE)
        self.assertIsNone(row["secondary"][1]["codes"])
        self.assertEqual(self.row("invalid-language")["reason"], "primary-boundaries-unverified")
        self.assertEqual(self.row("ambiguous-primary")["reason"], "primary-language-ambiguous")
        self.assertEqual(self.row("secondary-empty")["secondary"][0]["codes"], [])

    def test_secondary_errors_discard_secondary_output(self):
        for case, reason in {
            "secondary-mismatch": "secondary-list-inconsistent",
            "secondary-unterminated": "missing-nul",
            "secondary-missing": "secondary-method-unavailable",
        }.items():
            with self.subTest(case=case):
                row = self.row(case)
                self.assertEqual((row["state"], row["reason"]), ("partial", reason))
                self.assertTrue(row["codes"])
                self.assertTrue(all(item["codes"] is None for item in row["secondary"]))

    def test_owner_membership_and_protocol_guards(self):
        for case, presence, reason in [
            ("missing", False, "protocol-absent-on-owner"),
            ("unknown-owner", None, "owner-unverified"),
            ("missing-type", True, "strings-membership-unverified"),
            ("non-executable", True, "language-interface-unreadable"),
        ]:
            with self.subTest(case=case):
                row = self.row(case)
                self.assertEqual((row["protocol_present"], row["reason"]), (presence, reason))
                self.assertIsNone(row["codes"])
                self.assertEqual(row["get_languages_status"]["code"], "0x8000000000000013")

    def test_single_handle_failure_isolated(self):
        first, second = self.reports["error-then-good"]
        self.assertEqual((first["id"], first["state"], first["codes"]), (0, "error", None))
        self.assertEqual((second["id"], second["state"], second["codes"]), (1, "complete", ["ja-JP"]))
        self.assertEqual(len(self.reports), 25)


if __name__ == "__main__":
    unittest.main()
