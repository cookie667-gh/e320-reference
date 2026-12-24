import shutil
import tempfile
import unittest
from pathlib import Path

from catalog import generate

ROOT = Path(__file__).resolve().parents[2]


class CatalogTests(unittest.TestCase):
    def test_complete_reproducible_catalog(self):
        text, counts = generate(ROOT)
        self.assertEqual((text, counts), generate(ROOT))
        self.assertEqual(sum(counts.values()), 439)
        self.assertEqual(sum(v for (bank, _), v in counts.items() if bank), 368)
        self.assertIn("Options unavailable.", text)
        self.assertIn("SUPPRESS_IF", text)
        self.assertIn("GRAY_OUT_IF", text)
        self.assertIn("DISABLE_IF", text)
        self.assertIn("ADMIN", text)
        self.assertIn("[unknown]", text)
        option_table = text.split("STATIC CONST OPTION Options[] = {\n", 1)[1].split("\n};", 1)[0]
        self.assertEqual(len(option_table.splitlines()), 900)
        self.assertIn('{0, L"0 (0x00) | English", L""}', option_table)
        self.assertIn('{3, L"3 (0x03) | 日本語", L""}', option_table)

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
            self.assertEqual(sum(v for (bank, _), v in counts.items() if bank), 367)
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
