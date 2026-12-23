import json
import os
from pathlib import Path
import tempfile
import unittest
from uuid import UUID

from hii import ADVANCED, LANGUAGES, analyze_report, parse_list, project_advanced, summarize

REPO = Path(__file__).resolve().parents[2]


def number(value, size=2):
    return value.to_bytes(size, "little")


def package(kind, payload=b""):
    return number(len(payload) + 4, 3) + bytes([kind]) + payload


def package_list(*items):
    body = b"".join(items) + package(0xDF)
    return UUID(ADVANCED).bytes_le + number(len(body) + 20, 4) + body


def ifr(code, payload=b"", scope=False):
    return bytes([code, len(payload) + 2 + (0x80 if scope else 0)]) + payload


def string_package(lang, text="Hällo"):
    language = lang.encode() + b"\0"
    header = number(46 + len(language), 4)
    return package(4, header * 2 + bytes(32) + number(1) + language
                   + b"\x14" + text.encode("utf-16le") + b"\0\0" + b"\0")


def form_package():
    close = ifr(0x29)
    root = ifr(0x0E, UUID(ADVANCED).bytes_le + number(1) + number(0) + b"\0", True)
    store = ifr(0x24, UUID(ADVANCED).bytes_le + number(1) + number(8) + b"Setup\0")
    form = ifr(1, number(1) * 2, True)
    outer = ifr(0x0A, scope=True) + ifr(0x42, b"\x01", True) + ifr(0x17) + close
    inner = ifr(0x19, scope=True) + ifr(0x40, number(1))
    question = ifr(5, number(1) + number(0) + number(1) + number(1) + number(3) + b"\0", True)
    default = ifr(0x5B, number(0) + b"\x00\x02")
    return package(2, root + store + form + outer + inner + question + default + close * 5)


class HiiTests(unittest.TestCase):
    def fixture(self):
        return package_list(form_package(), *(string_package(lang) for lang in LANGUAGES))

    def test_scoped_ifr_and_viewer_projection(self):
        capture = parse_list(self.fixture())
        viewer = project_advanced(capture)
        self.assertEqual(viewer["formset"]["guid"], ADVANCED)
        self.assertEqual(viewer["forms"][0]["statement_ids"], ["Q0001"])
        outer, inner = viewer["conditions"]
        self.assertEqual(outer["kind"], "SUPPRESS_IF")
        self.assertEqual(outer["body_node_ids"], [inner["node_id"]])
        self.assertEqual(inner["condition_ids"], [outer["id"]])
        self.assertEqual(len(outer["expression"]["instructions"]), 2)
        self.assertEqual(inner["expression"]["instructions"][0]["question_id"], "Q0001")
        self.assertEqual(viewer["questions"][0]["storage"]["byte_offset"], "0x0003")
        self.assertIsNone(viewer["questions"][0]["current_value"])
        self.assertEqual(viewer["defaults"][0]["value"], {"type": "uint8", "hex": "0x02"})
        self.assertEqual(json.loads(json.dumps(viewer)), viewer)

    def test_lengths_and_missing_end_package(self):
        valid = self.fixture()
        for malformed in (valid[:19], valid[:-1], valid[:20] + b"\xff\xff\xff" + valid[23:],
                          valid[:16] + number(len(valid[:-4]), 4) + valid[20:-4]):
            with self.subTest(length=len(malformed)), self.assertRaises(ValueError):
                parse_list(malformed)

    def test_invalid_ifr_keeps_other_packages(self):
        for ifr_payload in (b"\x01", b"\x01\x00", b"\x01\x83\x00", b"\x29\x02"):
            with self.subTest(payload=ifr_payload):
                listed = parse_list(package_list(package(2, ifr_payload), string_package("en-US")))["packages"]
                self.assertEqual(listed[0]["state"], "malformed")
                self.assertEqual(listed[1]["strings"]["0x0001"], "Hällo")

    def test_unknown_opcode_and_partial_string_block(self):
        raw = package_list(package(2, ifr(0xEF, b"\x31")), string_package("ja-JP"))
        data = bytearray(raw)
        index = data.index(b"ja-JP\0") + 6
        data[index] = 0x10  # Unsupported SCSU block.
        first, second, _ = parse_list(bytes(data))["packages"]
        self.assertEqual(first["ifr_nodes"][0]["raw_hex"], "ef0331")
        self.assertEqual(second["language"], "ja-JP")
        self.assertEqual(second["state"], "partial")

    def test_string_package_truncation(self):
        raw = package_list(package(4, b"\0" * 46 + b"\0\0"))
        self.assertEqual(parse_list(raw)["packages"][0]["state"], "malformed")

    def test_missing_protocol_no_fabricated_capture(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            (path / "report.json").write_text(json.dumps({
                "schema": "e320.inspector.report", "version": 1, "profile": "passive",
                "hii": {"database_status": {"message": "Not Found"}, "lists": [],
                        "capture_policy": "blocked-pending-export-callback-audit"},
            }))
            self.assertEqual(analyze_report(path, path / "decoded"), [])
            self.assertEqual(json.loads((path / "decoded/hii-inspection.json").read_text())["package_lists"], [])

    def test_local_capture_pipeline_and_comparison(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            (path / "HII-0000.bin").write_bytes(self.fixture())
            (path / "report.json").write_text(json.dumps({
                "schema": "e320.inspector.report", "version": 1, "profile": "synthetic-test",
                "hii": {"lists": [{"id": 0, "file": "HII-0000.bin"}, {"id": 1, "file": "HII-0001.bin"}]},
            }))
            inventories = analyze_report(path, path / "decoded", REPO / "results/advanced-viewer-v1.json")
            self.assertEqual(inventories[0]["advanced_viewer"], "HII-0000-advanced.json")
            self.assertFalse(inventories[0]["reference_equal_fields"]["forms"])
            self.assertIn("error", inventories[1])

    @unittest.skipUnless(os.environ.get("E320_ADVANCED_PE"), "optional existing Advanced PE fixture")
    def test_existing_advanced_package_bytes_match_offline_model(self):
        reference = json.loads((REPO / "results/advanced-viewer-v1.json").read_text())
        data = Path(os.environ["E320_ADVANCED_PE"]).read_bytes()
        packages = reference["string_packages"] + [reference["forms_package"]]
        chunks = [data[int(p["pe"], 16):int(p["pe"], 16) + p["length"]] for p in packages]
        snapshot = project_advanced(parse_list(package_list(*chunks)))
        self.assertEqual(summarize(snapshot), summarize(reference))
        self.assertEqual(snapshot["strings"], reference["strings"])
        self.assertTrue(all(q["current_value"] is None for q in snapshot["questions"]))


if __name__ == "__main__":
    unittest.main()
