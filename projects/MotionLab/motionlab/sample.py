"""Deterministic tabletop scene with exact frame-level ground truth."""
from pathlib import Path
import csv
import math
import cv2
import numpy as np

WIDTH, HEIGHT, FPS, FRAMES = 640, 368, 24, 264
HIDDEN = [(77, 89), (180, 196)]  # first inclusive, last exclusive


def generate(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    raw = folder / "sample.mp4"
    writer = cv2.VideoWriter(str(raw), cv2.VideoWriter_fourcc(*"mp4v"), FPS, (WIDTH, HEIGHT))
    if not writer.isOpened():
        raise RuntimeError("Could not open the MPEG-4 sample writer.")
    base = np.zeros((HEIGHT, WIDTH, 3), np.uint8)
    for y in range(HEIGHT):
        base[y, :, :] = (28 + y // 24, 23 + y // 27, 17 + y // 34)
    for x in range(0, WIDTH, 24):
        cv2.line(base, (x, 0), (x, HEIGHT-1), (45, 39, 27), 1)
    for y in range(0, HEIGHT, 24):
        cv2.line(base, (0, y), (WIDTH-1, y), (45, 39, 27), 1)
    rng = np.random.default_rng(2607)
    try:
        with (folder / "truth.csv").open("w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(["frame", "time_s", "visible", "x", "y"])
            for i in range(FRAMES):
                phase = 2 * math.pi * i / (FRAMES - 1)
                x = round(320 + 205 * math.sin(phase))
                y = round(190 + 99 * math.sin(2 * phase + 0.14))
                frame = base.copy()
                noise = rng.normal(0, 2.0 + 1.3 * (1 + math.sin(4 * phase)), frame.shape[:2]).astype(np.int16)
                frame = np.clip(frame.astype(np.int16) + noise[:, :, None], 0, 255).astype(np.uint8)
                cv2.circle(frame, (round(493 + 39 * math.sin(2*phase)), 56), 9, (237, 182, 63), -1, cv2.LINE_AA)
                cv2.circle(frame, (116, 57), 4, (22, 172, 251), -1, cv2.LINE_AA)
                cv2.rectangle(frame, (528, 285), (592, 293), (17, 161, 234), -1)
                visible = not any(lo <= i < hi for lo, hi in HIDDEN)
                if visible:
                    cv2.circle(frame, (x, y), 14, (19, 162, 249), -1, cv2.LINE_AA)
                    cv2.circle(frame, (x-4, y-4), 3, (82, 194, 255), -1, cv2.LINE_AA)
                else:
                    cv2.rectangle(frame, (x-26, y-24), (x+26, y+24), (56, 47, 37), -1)
                    cv2.rectangle(frame, (x-26, y-24), (x+26, y+24), (77, 67, 51), 1)
                w.writerow([i, round(i/FPS, 6), int(visible), x, y])
                writer.write(frame)
    finally:
        writer.release()
    return raw, folder / "truth.csv"
