"""Check 49.6 footprint strokes in a saved game-window capture using Pillow.

Use the initial framed board, standard HUD, grid and zone overlays off. The
far edge should span at least 480 pixels. Exit 0 for at least 60% of each
perimeter, 1 for missing outlines and 2 for an unusable image, framing or
mission. Percentages follow mission order within each colour.
"""

import argparse
import hashlib
import json
import math
from pathlib import Path
from statistics import median

from PIL import Image


MISSION = (Path(__file__).resolve().parents[2] / "Content/RuntimeData/Core"
           / "275cd2ffc4c140373a54a3c5062a9801fdf471a0/session-create.json")
MISSION_SHA256 = "876a4687d1254f673836d997bde241003d21a67d948f042128f0d082d14dea6c"


def board(rgb):
    r, g, b = rgb
    return 85 <= r <= 155 and 18 <= g - r <= 40 and -2 <= b - g <= 14


def green(rgb):
    r, g, b = rgb
    return g > 110 and g - r >= 24 and g - b >= 6


def gold(rgb):
    r, g, b = rgb
    return g > 125 and r - g >= 3 and g - b >= 32


def projection(image, mission):
    """Recover the board trapezoid independently of the client renderer."""
    width, height = image.size
    pixels = image.load()

    def bounds(scans):
        # Median across lines tolerates a cursor, pieces and JPEG artifacts.
        pairs = [(row[0], row[-1]) for row in scans if row]
        if len(pairs) < 5:
            raise ValueError("Cannot locate board edges")
        return tuple(median(axis) for axis in zip(*pairs))

    top, bottom = bounds([y for y in range(height) if board(pixels[width * i // 100, y])]
                         for i in range(42, 63, 2))

    def edge(y, direction):
        return bounds([x for x in range(width // 6, width * 5 // 6)
                       if board(pixels[x, round(y) + direction * i])] for i in range(1, 8))

    left, right = edge(top, 1)
    near_left, near_right = edge(bottom, -1)
    far, near = right - left, near_right - near_left
    if far < 480 or not 1.25 < near / far < 1.55 or not 1.1 < (bottom - top) / far < 1.45:
        raise ValueError("Expected the full framed board at the default camera angle")

    def project(point):
        u = point["x_inches"] / mission["battlefield_width_inches"]
        v = point["y_inches"] / mission["battlefield_depth_inches"]
        # Perspective compresses depth at the far end. World X runs right to left.
        t = v * far / ((1 - v) * near + v * far)
        x = right + t * (near_right - right) - u * (far + t * (near - far))
        return x, top + t * (bottom - top)

    return project, round(far / 220)


def coverage(pixels, vertices, colour, radius):
    hits = samples = 0
    for (x, y), (u, v) in zip(vertices, vertices[1:] + vertices[:1]):
        length = math.hypot(u - x, v - y)
        count = max(1, round(length / (2 * radius)))
        # Sample across each expected stroke, including the closing segment.
        nx, ny = (y - v) / length, (u - x) / length
        for i in range(count):
            t = (i + 0.5) / count
            px, py = x + t * (u - x), y + t * (v - y)

            # Reject broad fills and isolated compression specks.
            samples += 1
            if any(colour(pixels[round(px + d * nx), round(py + d * ny)]) for d in (-3 * radius, 3 * radius)):
                continue
            stroke = {(round(px + d * nx), round(py + d * ny)) for d in range(-radius, radius + 1)}
            if sum(colour(pixels[point]) for point in stroke) >= 2:
                hits += 1
    return 100 * hits // samples


def check(image, mission):
    project, radius = projection(image, mission)
    pixels = image.load()
    # Validate registration with the existing disks before scoring the rings.
    for marker in mission["objective_markers"]:
        x, y = project(marker)
        if not any(gold(pixels[round(x) + dx, round(y) + dy])
                   for dx in range(-radius, radius + 1) for dy in range(-radius, radius + 1)):
            raise ValueError("Objective markers do not align with the framed mission")

    linked = {area for link in mission["objective_terrain_areas"] for area in link["terrain_area_ids"]}
    layers = {"green": [], "gold": []}
    for area in mission["terrain_areas"]:
        vertices = [project(point) for point in area["footprint_polygon"]]
        if area["terrain_area_id"] in linked:
            layers["gold"].append(coverage(pixels, vertices, gold, radius))
        else:
            layers["green"].append(coverage(pixels, vertices, green, radius))
    return layers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    args = parser.parse_args()
    try:
        data = MISSION.read_bytes()
        if hashlib.sha256(data).hexdigest() != MISSION_SHA256:
            raise ValueError("Expected the pinned Core 49.6 mission")
        mission = json.loads(data)["config"]["mission_setup"]
        with Image.open(args.capture, formats=("PNG", "JPEG")) as image:
            percentages = check(image.convert("RGB"), mission)
    except (OSError, ValueError, IndexError) as exc:
        parser.error(str(exc) if isinstance(exc, ValueError) else "Cannot read the framed image or mission")
    # Allow local occlusion by walls and models. Every ring must be visible.
    passed = all(min(values) >= 60 for values in percentages.values())
    print(json.dumps({"passed": passed, "perimeterPercent": percentages}))
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
