import json
import shutil
import tempfile
import unittest
from pathlib import Path

from catalog import constant_result, generate, suppressed, suppression_ranges

ROOT = Path(__file__).resolve().parents[2]


class CatalogTests(unittest.TestCase):
    def test_complete_reproducible_catalog(self):
        text, counts = generate(ROOT)
        self.assertEqual((text, counts), generate(ROOT))
        self.assertEqual(sum(counts.values()), 418)
        self.assertEqual(sum(v for (bank, _), v in counts.items() if bank), 347)
        self.assertNotIn("Q271E ONE_OF", text)
        self.assertIn("SUPPRESS_IF", text)
        self.assertIn("GRAY_OUT_IF", text)
        self.assertIn("DISABLE_IF", text)
        self.assertIn("ADMIN", text)
        self.assertIn("[unknown]", text)
        option_table = text.split("STATIC CONST OPTION Options[] = {\n", 1)[1].split("\n};", 1)[0]
        self.assertEqual(len(option_table.splitlines()), 895)
        self.assertIn('{0, L"0 (0x00) | English", L"", 0}', option_table)
        self.assertIn('{3, L"3 (0x03) | 日本語", L"", 0}', option_table)

        self.assertIn('L"HDD Configuration", 15, 1,', text)
        self.assertIn('L"HDD Configuration / Software Feature Mask Configuration", 55, 15,', text)
        self.assertIn("empty title token", text)
        self.assertIn("constant false", text)
        self.assertNotIn("Q000D ONE_OF", text)
        self.assertNotIn("Q0177 ONE_OF", text)
        self.assertIn("Q001C ONE_OF", text)
        self.assertIn("(Q000D == 0) [unknown]", text)

    def test_only_complete_constant_expressions_are_folded(self):
        def uint(value):
            return {"op": "UINT64", "operand": {"type": "uint64", "hex": f"0x{value:016X}"}}

        def evaluate(*instructions):
            return constant_result({"encoding": "postfix", "instructions": instructions})

        self.assertIs(evaluate(uint(1)), True)
        self.assertIs(evaluate(uint(0)), False)
        self.assertIs(evaluate(uint(1), uint(0), {"op": "EQUAL"}), False)
        self.assertIs(evaluate(uint(1), uint(1), {"op": "EQUAL"}), True)
        self.assertIsNone(evaluate(uint(1), {"op": "QUESTION_REF1"}, {"op": "OR"}))
        self.assertIsNone(evaluate(uint(1), {"op": "SECURITY"}))
        self.assertIsNone(evaluate(uint(1), uint(1)))
        self.assertIsNone(evaluate(uint(1), {"op": "EQUAL"}))
        self.assertIsNone(evaluate(uint(2)))
        self.assertIsNone(evaluate({"op": "UINT64"}))

    def test_nested_and_overlapping_ranges_are_bounded_by_form(self):
        rows = []
        model = {"conditions": [], "ifr_nodes": []}
        for pe, start, end, op in ((0x12, 0x16, 0x2A, "TRUE"), (0x18, 0x1C, 0x22, "FALSE"),
                                   (0x20, 0x24, 0x30, "TRUE"), (0x32, 0x36, 0x3A, "QUESTION_REF1")):
            pe, start, end = [f"0x{offset:X}" for offset in (pe, start, end)]
            rows.append({"kind": "SUPPRESS_IF", "form": "0x0001", "pe": pe, "body_pe": start, "end_pe": end})
            model["conditions"].append({"id": "ifr:" + pe, "kind": "SUPPRESS_IF", "form_id": "0x0001",
                                        "expression": {"encoding": "postfix", "instructions": [{"op": op}]},
                                        "body_node_ids": ["ifr:" + start]})
            model["ifr_nodes"].extend([{"id": "ifr:" + pe, "end_id": "ifr:" + end},
                                       {"id": "ifr:" + start, "pe_offset": start}])
        forms = [{"id": "0x0001", "pe": "0x10", "end_pe": "0x40"}]
        intervals, verdicts = suppression_ranges(rows, model, forms)
        self.assertTrue(all(suppressed(intervals, "0x0001", x) for x in range(0x16, 0x30)))
        self.assertFalse(any(suppressed(intervals, "0x0001", x) for x in (0x15, 0x30, 0x36)))
        self.assertFalse(suppressed(intervals, "0x0002", 0x24))
        self.assertIs(verdicts["0x18"], False)
        self.assertIsNone(verdicts["0x32"])
        rows[0]["end_pe"] = "0x2B"
        with self.assertRaisesRegex(ValueError, "bounds"):
            suppression_ranges(rows, model, forms)

    def test_option_scope_filters_without_removing_question(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            rel = Path("artifacts/e320-advanced-ifr/v0.1")
            shutil.copytree(ROOT / rel, root / rel)
            (root / "results").mkdir()
            model_path = root / "results/advanced-viewer-v1.json"
            model = json.loads((ROOT / "results/advanced-viewer-v1.json").read_text())
            condition = next(c for c in model["conditions"] if c["id"] == "ifr:0x2CD62")
            node = next(n for n in model["ifr_nodes"] if n["id"] == condition["id"])
            condition.update(id="ifr:0x2CD27", body_node_ids=["ifr:0x2CD28"])
            node.update(id=condition["id"], end_id="ifr:0x2CD36")
            model_path.write_text(json.dumps(model))
            conditions = root / rel / "conditions.tsv"
            old = "0x0001\t0x2CD62\tSUPPRESS_IF\t0x2CD96\t0x2CCE2\t0x2CD64\t0x2CD6E"
            new = "0x0001\t0x2CD27\tSUPPRESS_IF\t0x2CD36\t0x2CCE2\t0x2CD64\t0x2CD28"
            conditions.write_text(conditions.read_text().replace(old, new))
            text, _ = generate(root)
            self.assertNotIn("0 (0x00) | English", text)
            self.assertIn("3 (0x03) | 日本語", text)
            self.assertIn("Q2714 ONE_OF", text)
            self.assertIn("Statically hidden options: 1.", text)

    def test_rejects_bad_offset_target_and_type(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            rel = Path("artifacts/e320-advanced-ifr/v0.1")
            shutil.copytree(ROOT / rel, root / rel)
            (root / "results").mkdir()
            shutil.copyfile(ROOT / "results/advanced-viewer-v1.json", root / "results/advanced-viewer-v1.json")
            questions = root / rel / "questions.tsv"
            original = questions.read_text()
            for old, new in (("0x02CC", "0xFFFF"), ("\t0x0002\t", "\t0xFEFE\t")):
                questions.write_text(original.replace(old, new))
                with self.assertRaises(ValueError):
                    generate(root)
            questions.write_text(original.replace("\tONE_OF\t", "\tOPAQUE\t", 1))
            text, counts = generate(root)
            self.assertIn("Q2714 OPAQUE", text)
            self.assertEqual(sum(v for (bank, _), v in counts.items() if bank), 346)
            questions.write_text(original)
            options = root / rel / "options.tsv"
            original_options = options.read_text()
            options.write_text(original_options.replace("English\t0x00\t0x00\t0", "English\t0x00\t0x00\t1", 1))
            with self.assertRaisesRegex(ValueError, "option differs"):
                generate(root)
            options.write_text(original_options.replace("\tEnglish\t", "\t\t", 1))
            self.assertIn('0 (0x00) | [empty option title]', generate(root)[0])
            options.write_text(original_options)
            stores = root / rel / "varstores.tsv"
            questions.write_text(original)
            stores.write_text(stores.read_text().replace("\tVARSTORE\t", "\tUNKNOWN\t", 1))
            with self.assertRaises(ValueError):
                generate(root)


if __name__ == "__main__":
    unittest.main()
