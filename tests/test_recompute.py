"""Run from the repository root with python -B -m unittest discover -s tests -v."""
import unittest

from recompute import read, summarize_mixed


class MixedFrameTests(unittest.TestCase):
    def setUp(self):
        self.rows = read("mixed-frames.csv")

    def test_pooled_statistics(self):
        # Aggregate individual frame times. Averaging rounded run means changes
        # the second candidate at the second decimal place.
        results = summarize_mixed(self.rows)
        expected = {
            "Before": (4, 24.58, 32.35, 4, 158),
            "After": (4, 24.24, 32.07, 7, 164),
            "Scoped": (4, 24.88, 31.20, 6, 161),
            "Final": (2, 24.38, 31.00, 3, 81),
        }
        for variant, (runs, avg, p95, slow, count) in results.items():
            self.assertEqual((runs, round(avg, 2), round(p95, 2), slow, count),
                             expected[variant])
        self.assertEqual(set(results), set(expected))

    def test_one_frame_missing_at_end(self):
        with self.assertRaisesRegex(ValueError, "sample count"):
            summarize_mixed(self.rows[:-1])

    def test_replaced_sample_with_duplicate(self):
        self.rows[1] = self.rows[0].copy()
        with self.assertRaisesRegex(ValueError, "repeated sample"):
            summarize_mixed(self.rows)

    def test_invalid_time(self):
        for value in ("nan", "inf", "-1", "0"):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, "frame time"):
                self.rows[0]["frame_ms"] = value
                summarize_mixed(self.rows)

    def test_unknown_run(self):
        self.rows[0]["run"] = "5"
        with self.assertRaisesRegex(ValueError, "unrecognized"):
            summarize_mixed(self.rows)

    def test_threshold_is_strict(self):
        for row in self.rows:
            row["frame_ms"] = str(1000 / 30)
        self.rows[0]["frame_ms"] = str(1000 / 30 + 1e-6)
        totals = summarize_mixed(self.rows)
        self.assertEqual(sum(item[3] for item in totals.values()), 1)


if __name__ == "__main__":
    unittest.main()
