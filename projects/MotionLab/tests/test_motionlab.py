import tempfile
import unittest
from pathlib import Path
import cv2
import numpy as np
from motionlab.tracking import Config, Tracker
from motionlab.sample import generate, FRAMES
from motionlab.cli import track, score_run


class TrackingTests(unittest.TestCase):
    def frame(self, centers=(), radius=14, color=(19,162,249)):
        f = np.zeros((170,270,3), dtype=np.uint8)
        for center in centers:
            cv2.circle(f,center,radius,color,-1)
        return f

    def test_localizes_center(self):
        d = Tracker().step(self.frame([(134,80)]))
        self.assertAlmostEqual(d.x, 134, places=2)
        self.assertAlmostEqual(d.y, 80, places=2)

    def test_long_occlusion_reacquires_far_away(self):
        t = Tracker(Config(reset_after=3))
        self.assertIsNotNone(t.step(self.frame([(30,40)])))
        self.assertTrue(all(t.step(self.frame()) is None for _ in range(3)))
        self.assertAlmostEqual(t.step(self.frame([(222,130)])).x,222,places=2)

    def test_competing_markers_abstain(self):
        self.assertIsNone(Tracker().step(self.frame([(30,50),(200,120)])))

    def test_rejects_small_distractor(self):
        self.assertIsNone(Tracker().step(self.frame([(80,60)],radius=4)))

    def test_hue_wraps(self):
        hsv = np.asarray([[[179, 255, 255]]], dtype=np.uint8)
        color = tuple(map(int,cv2.cvtColor(hsv, cv2.COLOR_HSV2BGR)[0,0]))
        self.assertIsNotNone(Tracker(Config(hue=2,tolerance=4)).step(self.frame([(60,70)],color=color)))

    def test_ground_truth_requires_same_frames(self):
        with self.assertRaises(ValueError):
            score_run([{"frame":1}],{})

    def test_no_output_overwrites_source(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaisesRegex(ValueError,"cannot be the same"):
                track(Path(folder)/'tracked.mp4',folder)

    def test_benchmark_runs_end_to_end(self):
        with tempfile.TemporaryDirectory() as folder:
            src, truth = generate(folder)
            r = track(src, folder, truth_path=truth)
            self.assertEqual(r["frames"], FRAMES)
            self.assertEqual(r["localized"], r["visible_frames"])
            self.assertEqual(r["occluded_false_detections"], 0)
            self.assertLess(r["mean_error_px"], .5)
            self.assertTrue((Path(folder) / "observations.csv").is_file())
            self.assertTrue((Path(folder) / "tracked.mp4").stat().st_size > 1000)


if __name__ == "__main__":
    unittest.main()
