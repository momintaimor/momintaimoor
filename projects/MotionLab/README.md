# MotionLab

[Try the live demo](https://motionlab-demo.mattekiwi5.chatgpt.site).

**A computer vision benchmark you can inspect frame by frame.** MotionLab tracks a colored training marker, overlays the measured path on a video, and scores detections against known positions in a synthetic clip. It deliberately reports “not observed” when it cannot make a confident match.

## Start here

1. Open the [live demo](https://motionlab-demo.mattekiwi5.chatgpt.site/). For offline use, first generate **Open MotionLab.html** locally with the build command below, then open it in an H.264-capable browser. The generated export is not checked in. Neither demo needs camera permission.
2. Play the clip, switch between **Tracked** and **Raw footage**, and jump to an occlusion.
3. Read the position-error chart or download the actual observations as CSV.

## Rerun the real tracker

Requires Python 3.10 or later and dependencies listed in `requirements.txt`. The generated HTML works independently. On Windows, opening **Run benchmark.cmd** installs dependencies into a local virtual environment on its first run and regenerates a benchmark in `runs/demo`; this first install needs internet. The launcher does not request camera access.

Manual setup (Windows PowerShell):

```powershell
py -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m motionlab demo --out runs/demo
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
```

On macOS/Linux, use `python3 -m venv .venv` and substitute `.venv/bin/python` for the Windows executable path.

Analyze another video (use the same configured Python in place of `python` if needed):

```sh
python -m motionlab track "path/to/video.mp4" --out runs/custom --hue 18 --tolerance 9
```

Use a bright, roughly circular marker approximately the scale of the sample target. Use `--hue` from 0–179 to adjust the OpenCV hue center. If a marker is too small, poorly lit, or resembles another object, results can degrade. Custom input stays on your machine; no ground-truth statistics are fabricated for custom video.

## What is measured

The shipped sample is one deterministic 11-second, 24 fps clip with 264 frames. OpenCV localized the marker within 20 pixels in **236/236 visible frames**, remained silent for **28/28 hidden frames**, and measured a **0.128 pixel mean center error** on visible detections. This is a controlled synthetic clip, not a claim about real-world accuracy. The position error is Euclidean distance from the correct center in pixels; recall includes visible misses; occlusion false detections are counted separately.

The CSV contains the frame number, time, detection flag, observed x/y, ranking score, and (for the benchmark) visibility/error. Missing positions stay empty. The score ranks candidates; it is not a probability.

## Structure

- `motionlab/tracking.py`: wraparound HSV segmentation, morphological cleanup, contour geometry, motion gating, ambiguity and reset policy.
- `motionlab/sample.py`: deterministic target motion, occlusions, distractors and ground truth.
- `motionlab/cli.py`: annotated output, CSV and JSON report.
- `showcase_template.html` and `build_showcase.py`: self-contained offline presentation build. After running the benchmark, use `python build_showcase.py runs/demo` with FFmpeg installed.
- `tests/`: localization, hue wraparound, ambiguity, occlusion, and real end-to-end clip scoring.

This is a prototype for controlled markers, not human pose estimation, medical diagnosis, or camera surveillance.
