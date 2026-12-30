"""Check 49.6 footprint strokes in a saved game-window capture using Pillow.

Use the initial framed board, standard HUD, grid and zone overlays off. The
far edge should span at least 480 pixels. Exit 0 requires at least 60% of
the exposed perimeter on every ring. At least 8 samples and 8% of the full
ring must be testable. Exit 1
means missing outlines, 2 means an unusable image, framing or mission.
Percentages follow mission order within each colour.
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
    # Chroma subsampling blends narrow green lines with the blue board.
    # Require a bright stroke with a strong green/red contrast instead.
    return g >= 165 and g - r >= 27 and b <= g + 4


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

    def project(x, y):
        u = x / mission["battlefield_width_inches"]
        v = y / mission["battlefield_depth_inches"]
        # Perspective compresses depth at the far end. World X runs right to left.
        t = v * far / ((1 - v) * near + v * far)
        x = right + t * (near_right - right) - u * (far + t * (near - far))
        return x, top + t * (bottom - top)

    # Recover the camera position in battlefield inches from the far edge
    # and the default 55-degree horizontal FOV, 50-degree table elevation.
    scale = far / mission["battlefield_width_inches"]
    depth = width / (2 * math.tan(math.radians(27.5)) * scale)
    up = (height / 2 - top) / scale
    c, s = math.cos(math.radians(50)), math.sin(math.radians(50))
    camera = (right - width / 2) / scale, depth * c + up * s, depth * s - up * c
    return project, round(far / 220), camera


def edges(points):
    return zip(points, points[1:] + points[:1])


def inches(polygon):
    return [(p["x_inches"], p["y_inches"]) for p in polygon]


def wall_mask(mission, camera):
    # RebuildBoard draws each rules edge as a 0.8 cm wide, 1.2 cm high
    # strip. Allow 0.1 cm at either side for mixed pixels on its boundary.
    radius = (0.8 / 2 + 0.1) / 2.54
    cx, cy, cz = camera
    walls = []
    for feature in mission["terrain_features"]:
        for (x, y), (u, v) in edges(inches(feature["rules_footprint_polygon"])):
            walls.append((x, y, u - x, v - y, (u - x) ** 2 + (v - y) ** 2))

    def blocked(px, py):
        # Check along the sightline at floor, mid-wall and top. Exclusions
        # depend only on the mission and camera, never on the stroke colour.
        for x, y, dx, dy, squared in walls:
            if abs(px - x - dx / 2) > abs(dx) / 2 + 1 or abs(py - y - dy / 2) > abs(dy) / 2 + 1:
                continue
            for height in (0, 0.6, 1.2):
                t = height / (2.54 * cz)
                ax, ay = px + (cx - px) * t - x, py + (cy - py) * t - y
                along = max(0, min(1, (ax * dx + ay * dy) / squared))
                if (ax - along * dx) ** 2 + (ay - along * dy) ** 2 <= radius ** 2:
                    return True
        return False

    return blocked


def coverage(pixels, polygon, colour, project, radius, blocked):
    hits = exposed = samples = 0
    for (x, y), (u, v) in edges(inches(polygon)):
        a = project(x, y)
        b = project(u, v)
        length = math.dist(a, b)
        count = max(1, round(2 * length / radius))
        nx, ny = (a[1] - b[1]) / length, (b[0] - a[0]) / length
        for i in range(count):
            t = (i + 0.5) / count
            wx, wy = x + t * (u - x), y + t * (v - y)
            samples += 1
            if blocked(wx, wy):
                continue
            exposed += 1
            px, py = project(wx, wy)

            stroke = {(round(px + d * nx), round(py + d * ny)) for d in range(-radius, radius + 1)}
            tinted = sum(colour(pixels[point]) for point in stroke) >= 2
            # A broad fill is an exposed miss, even when its hue is correct.
            if tinted and not any(colour(pixels[round(px + d * nx), round(py + d * ny)])
                                  for d in (-3 * radius, 3 * radius)):
                hits += 1
    if exposed < 8 or exposed * 100 < 8 * samples:
        raise ValueError("Insufficient exposed perimeter for a reliable check")
    return 100 * hits // exposed


def check(image, mission):
    project, radius, camera = projection(image, mission)
    blocked = wall_mask(mission, camera)
    pixels = image.load()
    # Validate registration with the existing disks before scoring the rings.
    for marker in mission["objective_markers"]:
        x, y = project(marker["x_inches"], marker["y_inches"])
        if not any(gold(pixels[round(x) + dx, round(y) + dy])
                   for dx in range(-radius, radius + 1) for dy in range(-radius, radius + 1)):
            raise ValueError("Objective markers do not align with the framed mission")

    linked = {area for link in mission["objective_terrain_areas"] for area in link["terrain_area_ids"]}
    layers = {"green": [], "gold": []}
    for area in mission["terrain_areas"]:
        objective = area["terrain_area_id"] in linked
        score = coverage(pixels, area["footprint_polygon"], gold if objective else green,
                         project, radius, blocked)
        layers["gold" if objective else "green"].append(score)
    passed = all(min(values) >= 60 for values in layers.values())
    return {"passed": passed, "exposedPerimeterPercent": layers}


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
            result = check(image.convert("RGB"), mission)
    except (OSError, ValueError, IndexError) as exc:
        parser.error(str(exc) if isinstance(exc, ValueError) else "Cannot read the framed image or mission")
    print(json.dumps(result))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
