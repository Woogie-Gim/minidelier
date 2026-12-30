"""24색의 서로 다른 정도(CIEDE2000)를 잼. 일반 시각과 녹색약의 가장 심한 경우"""
import itertools
import json
import math
from pathlib import Path

import numpy as np

DEUTERANOPIA = np.array([[0.367, 0.861, -0.228], [0.280, 0.673, 0.047], [-0.012, 0.043, 0.969]])


def lab(code, view=None):
    c = np.array([int(code[i:i + 2], 16) / 255 for i in (1, 3, 5)])
    rgb = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    if view is not None:
        rgb = np.clip(view @ rgb, 0, 1)
    xyz = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]]) @ rgb / np.array([0.95047, 1, 1.08883])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return 116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])


def difference(p, q):
    (l1, a1, b1), (l2, a2, b2) = p, q
    c = (math.hypot(a1, b1) + math.hypot(a2, b2)) / 2
    g = 0.5 * (1 - math.sqrt(c ** 7 / (c ** 7 + 25 ** 7)))
    a1, a2 = a1 * (1 + g), a2 * (1 + g)
    c1, c2 = math.hypot(a1, b1), math.hypot(a2, b2)
    h1, h2 = math.degrees(math.atan2(b1, a1)) % 360, math.degrees(math.atan2(b2, a2)) % 360
    turn = (h2 - h1 + 180) % 360 - 180 if c1 * c2 else 0
    dh = 2 * math.sqrt(c1 * c2) * math.sin(math.radians(turn / 2))
    l, c, h = (l1 + l2) / 2, (c1 + c2) / 2, (h1 + turn / 2) % 360
    t = 1 - 0.17 * math.cos(math.radians(h - 30)) + 0.24 * math.cos(math.radians(2 * h)) + 0.32 * math.cos(math.radians(3 * h + 6)) - 0.2 * math.cos(math.radians(4 * h - 63))
    sl, sc, sh = 1 + 0.015 * (l - 50) ** 2 / math.sqrt(20 + (l - 50) ** 2), 1 + 0.045 * c, 1 + 0.015 * c * t
    rt = -2 * math.sqrt(c ** 7 / (c ** 7 + 25 ** 7)) * math.sin(math.radians(60 * math.exp(-((h - 275) / 25) ** 2)))
    x, y, z = (l2 - l1) / sl, (c2 - c1) / sc, dh / sh
    return math.sqrt(x * x + y * y + z * z + rt * y * z)


if __name__ == "__main__":
    colors = json.loads((Path(__file__).parent / "palette24.json").read_text(encoding="utf-8"))
    print(len(colors), "색")
    for title, view in (("일반", None), ("녹색약", DEUTERANOPIA)):
        pairs = sorted((round(difference(lab(colors[a], view), lab(colors[b], view)), 1), a, b) for a, b in itertools.combinations(colors, 2))
        print(title, pairs[:10])
