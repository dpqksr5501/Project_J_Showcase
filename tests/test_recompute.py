"""Run from the repository root with python -B -m unittest discover -s tests -v."""
import unittest

from recompute import omission_means, read, summarize_mixed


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

    def test_whole_run_omissions(self):
        before, after = omission_means(self.rows)
        self.assertEqual([round(v, 2) for v in before], [24.76, 24.99, 24.86, 23.74])
        self.assertEqual([round(v, 2) for v in after], [23.99, 24.00, 24.18, 24.82])
        self.assertEqual(sum(a > b for b in before for a in after), 5)
        self.assertAlmostEqual(after[3] - before[3], 1.07617, places=4)

    def test_omission_weights_frames_and_ignores_other_conditions(self):
        for r in self.rows:
            if r["variant"] == "Before":
                r["frame_ms"] = r["run"]
            elif r["variant"] == "After":
                r["frame_ms"] = "2"
            else:
                r["frame_ms"] = "1000"
        before, after = omission_means(self.rows)
        # Remove the first 40 samples. The next three runs have unequal sizes.
        self.assertAlmostEqual(before[0], (2 * 42 + 3 * 40 + 4 * 36) / 118)
        self.assertEqual(after, [2] * 4)

    def test_one_frame_missing_at_end(self):
        with self.assertRaisesRegex(ValueError, "sample count"):
            summarize_mixed(self.rows[:-1])
        with self.assertRaisesRegex(ValueError, "sample count"):
            omission_means(self.rows[:-1])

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
