"""Color tracking with motion gating. Coordinates are observed, never guessed."""
from dataclasses import dataclass
import math
import cv2
import numpy as np


@dataclass(frozen=True)
class Config:
    hue: int = 18
    tolerance: int = 9
    min_saturation: int = 130
    min_value: int = 135
    min_area: float = 85
    max_area: float = 1800
    min_circularity: float = 0.62
    gate: float = 62
    reset_after: int = 16


@dataclass(frozen=True)
class Detection:
    x: float
    y: float
    score: float
    radius: float


class Tracker:
    def __init__(self, config=Config()):
        self.config = config
        self.previous = None
        self.velocity = np.zeros(2)
        self.misses = 0
        self.kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5))

    def step(self, frame):
        c = self.config
        hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)
        hue, sat, val = cv2.split(hsv)
        delta = np.abs(hue.astype(np.int16) - c.hue)
        delta = np.minimum(delta, 180 - delta)
        mask = ((delta <= c.tolerance) & (sat >= c.min_saturation) &
                (val >= c.min_value)).astype(np.uint8) * 255
        mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, self.kernel)
        mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, self.kernel)
        contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
        predicted = None if self.previous is None else self.previous + self.velocity * (self.misses + 1)
        gate = c.gate * (1 + 0.16 * self.misses)
        ranked = []
        for contour in contours:
            area = cv2.contourArea(contour)
            if not c.min_area <= area <= c.max_area:
                continue
            perimeter = cv2.arcLength(contour, True)
            circularity = min(1.0, 4 * math.pi * area / (perimeter ** 2)) if perimeter else 0
            if circularity < c.min_circularity:
                continue
            m = cv2.moments(contour)
            center = np.array([m["m10"] / m["m00"], m["m01"] / m["m00"]])
            distance = 0.0 if predicted is None else float(np.linalg.norm(center - predicted))
            if distance > gate:
                continue
            proximity = math.exp(-distance / max(1.0, gate))
            score = 0.6 * circularity + 0.4 * proximity
            ranked.append((score, area, center))
        ranked.sort(key=lambda r: (-r[0], -r[1]))
        if not ranked or (len(ranked) > 1 and ranked[0][0] - ranked[1][0] < 0.065):
            self.misses += 1
            if self.misses >= c.reset_after:
                self.previous = None
                self.velocity[:] = 0
            return None
        score, area, center = ranked[0]
        if self.previous is not None:
            velocity = (center - self.previous) / (self.misses + 1)
            self.velocity = 0.55 * self.velocity + 0.45 * velocity
        self.previous = center
        self.misses = 0
        return Detection(float(center[0]), float(center[1]), score, math.sqrt(area / math.pi))
