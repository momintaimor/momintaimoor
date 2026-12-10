"""Analyze a video or regenerate MotionLab's benchmark."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import mean, median
import cv2
from .sample import generate
from .tracking import Config, Tracker

BASE_FIELDS = ["frame", "time_s", "detected", "x", "y", "score"]


def score_run(rows, truth):
    frames = {r["frame"] for r in rows}
    if set(truth) != frames:
        raise ValueError("Ground truth must have exactly one row per analyzed frame.")
    errors = []
    visible = hidden = hits = false_hits = 0
    for r in rows:
        ref = truth[r["frame"]]
        shown = ref["visible"] == "1"
        if shown:
            visible += 1
            if r["detected"]:
                e = math.hypot(r["x"] - float(ref["x"]), r["y"] - float(ref["y"]))
                errors.append(e)
                hits += e <= 20
        else:
            hidden += 1
            false_hits += r["detected"]
        r["visible"] = int(shown)
        r["error_px"] = round(e, 3) if shown and r["detected"] else None
    return dict(visible_frames=visible, occluded_frames=hidden, localized=hits,
                recall_20px=hits/visible if visible else None,
                occluded_false_detections=false_hits,
                mean_error_px=mean(errors) if errors else None,
                median_error_px=median(errors) if errors else None,
                worst_error_px=max(errors) if errors else None)


def track(input_path, out_path, config=Config(), truth_path=None):
    input_path, out_path = Path(input_path), Path(out_path)
    out_path.mkdir(parents=True, exist_ok=True)
    output = out_path / "tracked.mp4"
    if input_path.resolve() == output.resolve():
        raise ValueError("Input video and output video cannot be the same file.")
    cap = cv2.VideoCapture(str(input_path))
    writer = None
    estimator = Tracker(config)
    rows = []
    trajectory = []
    try:
        if not cap.isOpened():
            raise ValueError(f"Unable to open video: {input_path}")
        fps = cap.get(cv2.CAP_PROP_FPS)
        if not math.isfinite(fps) or fps <= 0:
            raise ValueError("Video has no valid frame rate.")
        while True:
            ok, frame = cap.read()
            if not ok:
                break
            if writer is None:
                h, w = frame.shape[:2]
                writer = cv2.VideoWriter(str(output), cv2.VideoWriter_fourcc(*"mp4v"), fps, (w,h))
                if not writer.isOpened():
                    raise RuntimeError("Unable to encode output video.")
            d = estimator.step(frame)
            i = len(rows)
            if d:
                pt = (round(d.x), round(d.y))
                trajectory.append(pt)
                trajectory = trajectory[-36:]
                for j in range(1, len(trajectory)):
                    color = (int(145 + 90 * j / len(trajectory)), int(110 + 120 * j / len(trajectory)), 41)
                    cv2.line(frame, trajectory[j-1], trajectory[j], color, 2, cv2.LINE_AA)
                cv2.circle(frame, pt, round(d.radius) + 8, (222, 250, 91), 2, cv2.LINE_AA)
                cv2.circle(frame, pt, 2, (255, 255, 255), -1, cv2.LINE_AA)
                caption = f"TRACKED   score {d.score:.2f}"
            else:
                trajectory.clear()
                caption = "NOT OBSERVED"
            cv2.rectangle(frame, (14,14), (237,43), (25,22,17), -1)
            cv2.putText(frame, caption, (24,34), cv2.FONT_HERSHEY_SIMPLEX, .46,
                        (222,250,91) if d else (147,165,255), 1, cv2.LINE_AA)
            writer.write(frame)
            rows.append(dict(frame=i, time_s=round(i/fps,6), detected=int(d is not None),
                             x=round(d.x,3) if d else None,y=round(d.y,3) if d else None,
                             score=round(d.score,3) if d else None))
    finally:
        cap.release()
        if writer is not None:
            writer.release()
    if not rows:
        raise ValueError("Video did not contain readable frames.")
    report = dict(frames=len(rows), fps=fps, seconds=len(rows)/fps,
                  detected=sum(r["detected"] for r in rows), width=w, height=h)
    if truth_path:
        with Path(truth_path).open(newline="",encoding="utf-8") as file:
            reference = list(csv.DictReader(file))
        truth = {int(r["frame"]):r for r in reference}
        if len(truth) != len(reference) or any(r["visible"] not in {"0","1"} for r in reference):
            raise ValueError("Ground truth contains duplicate frames or invalid visibility.")
        report.update(score_run(rows,truth))
    with (out_path/"observations.csv").open("w",newline="",encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=BASE_FIELDS+(["visible","error_px"] if truth_path else []))
        writer.writeheader()
        writer.writerows(rows)
    (out_path/"report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    return report


def main():
    parser = argparse.ArgumentParser(prog="python -m motionlab",
                                     description="Track an orange marker in local video.")
    cmds = parser.add_subparsers(dest="command", required=True)
    sample = cmds.add_parser("demo", help="generate and analyze the benchmark clip")
    sample.add_argument("--out", type=Path, default=Path("runs/demo"))
    custom = cmds.add_parser("track", help="analyze your own video")
    custom.add_argument("video", type=Path)
    custom.add_argument("--out", type=Path, required=True)
    custom.add_argument("--hue", type=int, choices=range(180), metavar="0..179", default=18)
    custom.add_argument("--tolerance", type=int, choices=range(1,51), metavar="1..50", default=9)
    args = parser.parse_args()
    try:
        if args.command == "demo":
            src, truth = generate(args.out)
            result = track(src, args.out, truth_path=truth)
        else:
            result = track(args.video, args.out,Config(hue=args.hue,tolerance=args.tolerance))
        print(json.dumps(result,indent=2))
    except (OSError, ValueError, RuntimeError, cv2.error) as exc:
        parser.exit(2, f"MotionLab: {exc}\n")


if __name__ == "__main__":
    main()
