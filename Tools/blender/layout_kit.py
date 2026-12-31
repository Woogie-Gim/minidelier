"""집 배치 공통 도구. 자리는 언리얼 기준 [x, y, z, pitch, yaw, roll]이고 앞은 -x, 바닥 높이는 BASE"""
import math
import re
from pathlib import Path

import numpy as np

BASE = 0.6
CELL = 0.8


def part_sizes():
    """부품 정의 파일에 적힌 크기. 블렌더 없이도 쓰려고 글자로 읽음"""
    here = Path(__file__).resolve().parent
    text = "".join((here / name).read_text(encoding="utf-8") for name in ("mdl_parts.py", "world_parts.py"))
    return {m[0]: tuple(map(float, m[1].split(","))) for m in re.findall(r'^    "(\w+)": \(\(([\d., ]+)\),', text, re.M)}


SIZES = part_sizes()


def polar(degrees, radius):
    return radius * math.cos(math.radians(degrees)), radius * math.sin(math.radians(degrees))


def spread(count, step):
    """0을 가운데로 step 간격"""
    return [(i - (count - 1) / 2) * step for i in range(count)]


class Yard:
    """부품 자리를 모음. at으로 원점과 방향을 옮긴 사본을 얻음"""

    def __init__(self, parts=None, x=0.0, y=0.0, z=0.0, yaw=0.0):
        self.parts = {} if parts is None else parts
        self.origin = (x, y, z, yaw)
        self.shapes = {"count": {}, "rows": [], "table": ()}

    def at(self, x=0.0, y=0.0, z=0.0, yaw=0.0):
        ox, oy, oz, turn = self.origin
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        return Yard(self.parts, ox + c * x - s * y, oy + s * x + c * y, oz + z, turn + yaw)

    def add(self, kind, x, y, z, pitch=0.0, yaw=0.0, roll=0.0):
        ox, oy, oz, turn = self.origin
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        self.parts.setdefault(kind, []).append([ox + c * x - s * y, oy + s * x + c * y, oz + z, pitch, turn + yaw, roll])

    def room(self, x, y, radius, low=0.0, high=60.0):
        """세로 low에서 high 사이에서 반지름 radius의 자리가 비었는지. 원점을 옮기지 않은 좌표로만 사용"""
        cache = self.shapes
        for kind, slots in self.parts.items():
            done = cache["count"].get(kind, 0)
            half = np.array(SIZES[kind]) / 2
            for slot in slots[done:]:
                rise = (np.abs(axes(*slot[3:])) @ half)[2]
                flat = np.abs(axes(slot[3], 0, slot[5])) @ half
                a = math.radians(slot[4])
                cache["rows"].append((slot[0], slot[1], slot[2] - rise, slot[2] + rise, math.cos(a), math.sin(a), flat[0], flat[1]))
            cache["count"][kind] = len(slots)
        if not cache["rows"]:
            return True
        if len(cache["table"]) != len(cache["rows"]):
            cache["table"] = np.array(cache["rows"])
        t = cache["table"]
        dx, dy = x - t[:, 0], y - t[:, 1]
        px = np.maximum(0, np.abs(t[:, 4] * dx + t[:, 5] * dy) - t[:, 6])
        py = np.maximum(0, np.abs(t[:, 4] * dy - t[:, 5] * dx) - t[:, 7])
        return not bool(np.any((t[:, 2] < high - 0.05) & (t[:, 3] > low + 0.05) & (px * px + py * py < radius * radius)))

    def place(self, kind, x, y, radius, z, yaw=0.0, low=BASE, high=60.0):
        """빈자리면 바닥에서 z 높이에 놓음"""
        if not self.room(x, y, radius, low, high):
            return False
        self.add(kind, x, y, BASE + z, 0, yaw, 0)
        return True

    def total(self):
        return sum(map(len, self.parts.values()))


def turned(parts, yaw):
    """집 전체를 돌린 배치"""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return {k: [[c * x - s * y, s * x + c * y, z, p, a + yaw, r] for x, y, z, p, a, r in v] for k, v in parts.items()}


def axes(pitch, yaw, roll):
    """언리얼 회전의 축 3개를 열로"""
    sp, cp = math.sin(math.radians(pitch)), math.cos(math.radians(pitch))
    sy, cy = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    sr, cr = math.sin(math.radians(roll)), math.cos(math.radians(roll))
    return np.array((
        (cp * cy, sr * sp * cy - cr * sy, -(cr * sp * cy + sr * sy)),
        (cp * sy, sr * sp * sy + cr * cy, cy * sr - cr * sp * sy),
        (sp, -sr * cp, cr * cp)))


def floating(parts, sizes, limit=0.35):
    """모두 놓였을 때 아래에 받치는 것이 없는 덩어리. 언리얼의 내려앉기 계산과 같은 방법

    같은 종류가 맞닿으면 한 덩어리로 보고, 칸마다 세로로 겹치는 높이를 비교함
    """
    boxes = [(kind, slot, axes(*slot[3:]), np.array(sizes[kind]) / 2) for kind, slots in parts.items() for slot in slots]
    count = len(boxes)
    centers = np.array([b[1][:3] for b in boxes])
    group = list(range(count))

    def find(i):
        while group[i] != i:
            group[i] = group[group[i]]
            i = group[i]
        return i

    columns = {}
    for i, (kind, slot, m, half) in enumerate(boxes):
        reach = np.abs(m) @ half
        xs = np.arange(math.floor((slot[0] - reach[0]) / CELL), math.floor((slot[0] + reach[0]) / CELL) + 1)
        ys = np.arange(math.floor((slot[1] - reach[1]) / CELL), math.floor((slot[1] + reach[1]) / CELL) + 1)
        for cx in xs:
            for cy in ys:
                o = m.T @ np.array(((cx + 0.5) * CELL - slot[0], (cy + 0.5) * CELL - slot[1], 0.0))
                d = m[2]
                low, high = -1e9, 1e9
                for k in range(3):
                    if abs(d[k]) < 1e-9:
                        if abs(o[k]) > half[k]:
                            high = -1e10
                        continue
                    a, b = sorted(((-half[k] - o[k]) / d[k], (half[k] - o[k]) / d[k]))
                    low, high = max(low, a), min(high, b)
                if low < high:
                    columns.setdefault((cx, cy), []).append((slot[2] + low, slot[2] + high, i))

    # 맞닿은 같은 종류를 묶음
    by_kind = {}
    for i, b in enumerate(boxes):
        by_kind.setdefault(b[0], []).append(i)
    for members in by_kind.values():
        members = np.array(members)
        reach = np.linalg.norm(boxes[members[0]][3]) * 2
        for n, i in enumerate(members):
            rest = members[n + 1:]
            for j in rest[np.linalg.norm(centers[rest] - centers[i], axis=1) < reach]:
                if find(i) != find(j) and separation(boxes[i], boxes[j]) < 0.3:
                    group[find(i)] = find(j)
    drop, contacts = {}, {}
    for items in columns.values():
        for low, high, i in items:
            g = find(i)
            drop[g] = min(drop.get(g, 1e9), max(0.0, low - BASE))
            for low2, high2, j in items:
                h = find(j)
                if h != g and low2 + high2 < low + high:
                    gap = max(0.0, low - high2)
                    contacts[g, h] = min(contacts.get((g, h), 1e9), gap)
    changed = True
    while changed:
        changed = False
        for (g, h), gap in contacts.items():
            if gap + drop[h] < drop[g] - 1e-6:
                drop[g] = gap + drop[h]
                changed = True
    out = []
    for g, d in drop.items():
        if d > limit:
            members = [i for i in range(count) if find(i) == g]
            out.append((round(float(d), 2), boxes[members[0]][0], len(members), [round(float(v), 1) for v in centers[members[0]]]))
    return sorted(out, reverse=True)


def separation(a, b):
    """두 상자의 간격. 겹치면 음수로 파고든 깊이"""
    ma, ha, mb, hb = a[2], a[3], b[2], b[3]
    d = np.array(b[1][:3]) - np.array(a[1][:3])
    best = -1e9
    lines = [ma[:, i] for i in range(3)] + [mb[:, i] for i in range(3)]
    lines += [np.cross(ma[:, i], mb[:, j]) for i in range(3) for j in range(3)]
    for line in lines:
        n = np.linalg.norm(line)
        if n > 1e-6:
            line = line / n
            best = max(best, abs(d @ line) - np.abs(ma.T @ line) @ ha - np.abs(mb.T @ line) @ hb)
    return best


def overlaps(parts, sizes, depth=0.9):
    """깊이 depth보다 많이 파고든 쌍"""
    boxes = [(kind, slot, axes(*slot[3:]), np.array(sizes[kind]) / 2) for kind, slots in parts.items() for slot in slots]
    centers = np.array([b[1][:3] for b in boxes])
    radii = np.array([np.linalg.norm(b[3]) for b in boxes])
    out = []
    for i in range(len(boxes)):
        near = np.nonzero(np.linalg.norm(centers[i + 1:] - centers[i], axis=1) < radii[i + 1:] + radii[i] - depth)[0] + i + 1
        for j in near:
            gap = separation(boxes[i], boxes[j])
            if gap < -depth:
                out.append((round(float(-gap), 2), boxes[i][0], boxes[j][0], [round(float(v), 1) for v in centers[i]]))
    return sorted(out, reverse=True)
