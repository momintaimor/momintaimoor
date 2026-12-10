"""Rebuild the offline showcase from a MotionLab benchmark (requires FFmpeg)."""
import argparse
import base64
import csv
import json
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("run", type=Path, help="folder produced by python -m motionlab demo")
parser.add_argument("--out", type=Path, default=Path("Open MotionLab.html"))
args = parser.parse_args()
with tempfile.TemporaryDirectory() as temp:
    def encode(name):
        target = Path(temp) / (name + ".mp4")
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-threads", "2",
                        "-i", str(args.run / (name + ".mp4")), "-an",
                        "-c:v", "libx264", "-threads", "2", "-crf", "25",
                        "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(target)], check=True)
        return base64.b64encode(target.read_bytes()).decode("ascii")
    videos = {"raw": encode("sample"), "tracked": encode("tracked")}
with (args.run / "observations.csv").open(newline="", encoding="utf-8") as f:
    rows = list(csv.DictReader(f))
report = json.loads((args.run / "report.json").read_text(encoding="utf-8"))
csv_text = (args.run / "observations.csv").read_text(encoding="utf-8")
data = dict(videos=videos, rows=rows, report=report, csv=csv_text)
template = Path(__file__).with_name("showcase_template.html").read_text(encoding="utf-8")
args.out.write_text(template.replace("__MOTIONLAB_DATA__", json.dumps(data).replace("<","\\u003c")), encoding="utf-8")
