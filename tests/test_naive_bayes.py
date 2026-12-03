import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "analysis"))

from gaussian_naive_bayes_verifier import score_soil_classes  # noqa: E402


class PaddyFieldThesisTests(unittest.TestCase):
    def test_documented_live_field_samples(self):
        # Field run 1 from data/sample_data.txt (47% moisture -> Tanah Sangat Subur)
        label1, p_sub1, p_kur1 = score_soil_classes(224.10, 234.55, 240.02)
        self.assertEqual(label1, "Tanah Sangat Subur")
        self.assertGreater(p_sub1, p_kur1)

        # Field run 2 from data/sample_data.txt (46% moisture -> Tanah Kurang Subur)
        label2, p_sub2, p_kur2 = score_soil_classes(28.30, 42.10, 41.05)
        self.assertEqual(label2, "Tanah Kurang Subur")
        self.assertGreater(p_kur2, p_sub2)

    def test_calibration_centroids(self):
        self.assertEqual(score_soil_classes(230.02, 288.70, 257.12)[0], "Tanah Sangat Subur")
        self.assertEqual(score_soil_classes(156.28, 183.36, 162.68)[0], "Tanah Kurang Subur")


if __name__ == "__main__":
    unittest.main()
