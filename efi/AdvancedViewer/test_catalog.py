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
            stores = root / rel / "varstores.tsv"
            questions.write_text(original)
            stores.write_text(stores.read_text().replace("\tVARSTORE\t", "\tUNKNOWN\t", 1))
            with self.assertRaises(ValueError):
                generate(root)


if __name__ == "__main__":
    unittest.main()
