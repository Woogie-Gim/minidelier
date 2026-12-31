"""폭포 절벽 집. 부품 2,800개, 46종. 앞선 여섯 집의 규칙과 모습을 모두 섞음"""
import math
import random

from greenhouse_layout import cold_frame, flower_bed, nursery, pergola
from hanok_layout import DEPTH, gate, persimmon_tree, wing
from layout_kit import BASE, Yard, polar, spread
from lighthouse_layout import shed

RADIUS = 65.0
TOTAL = 2800
MID = 10.0
TOP = 20.0
FALL = (14.5, 25.5)
FALL_X = 5.6

# 절벽 두 단의 앞 모서리. y가 커지는 순서
FRONT_TOP = [(17.0, -50.0), (12.0, -31.0), (7.0, -20.0), (6.0, -4.0), (6.0, 13.0), (6.4, 27.0), (12.0, 33.0), (25.0, 46.6)]
FRONT_MID = [(-10.0, -52.0), (-13.0, -31.0), (-14.0, -14.0), (-13.0, 6.0), (-7.0, 11.0), (6.0, 13.0)]
SUMMIT = FRONT_TOP + [polar(a, 53.0) for a in range(55, -70, -10)]
MIDDLE = FRONT_MID + [(20.0, 13.0), (20.0, -40.0), polar(-78, 53.0), polar(-90, 53.0)]
POOL = [(6.0, 12.5), (-6.0, 11.5), (-14.0, 15.0), (-21.0, 20.0), (-30.0, 22.0), (-51.5, 30.0), (-45.0, 39.4), (-27.0, 32.0), (-17.0, 33.0), (-6.0, 31.0), (6.0, 27.5)]
POOL = POOL[::-1]
STREAM = [(4.8, 15.0), (4.8, 25.0), (14.0, 24.0), (24.0, 26.0), (34.0, 22.0), (34.0, 17.0), (24.0, 18.0), (14.0, 15.0)][::-1]


def along(points, step, skip=0.5):
    """꺾은선을 따라 같은 간격의 점과 방향"""
    left = step * skip
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        size = math.hypot(x1 - x0, y1 - y0)
        while left <= size:
            t = left / size
            yield x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, math.degrees(math.atan2(y1 - y0, x1 - x0))
            left += step
        left -= size


def ground_floor(y):
    """기와집 아래층. 회벽과 큰 창"""
    fx, fy = 5.6, 13.2
    for i, v in enumerate(spread(3, 8.8)):
        if i == 1:
            y.add("door_l", -fx, v - 1.72, BASE + 4.0, 90, 0, 0)
            y.add("door_r", -fx, v + 1.72, BASE + 4.0, 90, 0, 0)
        else:
            y.add("brick_m", -fx, v - 1.5, BASE + 0.8, 0, 90, 0)
            y.add("brick_s", -fx, v + 2.5, BASE + 0.8, 0, 90, 0)
            y.add("window_l", -fx, v, BASE + 1.6 + 3.2, 0, 90, 0)
        for level in range(2):
            y.add("plaster_l", fx, v, BASE + 2.0 + 4.0 * level, 0, 90, 0)
    for side in (-1, 1):
        for d in (-2.6, 2.6):
            y.add("plaster_m", d, side * fy, BASE + 2.0)
            y.add("window_m" if d < 0 else "plaster_m", d, side * fy, BASE + 6.0)
        y.add("shutter", 0.9, side * (fy + 1.25), BASE + 5.6, 90, 90, 0)
    for v in (-4.4, 4.4):
        y.add("log_brown", -fx - 1.0, v, BASE + 4.0)
        y.add("lamp", -fx - 3.2, v, BASE + 1.5)
    for v in (-fy, fy):
        for x in (-fx, fx):
            y.add("log_cream", x, v, BASE + 4.0)


def rooms(y):
    """아래층 안의 돌바닥과 살림"""
    for v in spread(8, 3.1):
        for x in spread(3, 3.1):
            y.add("paver_s", x, v, BASE + 0.5)
    for v in (-9.0, 9.0):
        y.add("crate", 2.6, v, BASE + 2.1, 0, 90, 0)
        for d in (-1.3, 1.3):
            y.add("persimmon", 2.6, v + d, BASE + 1.0 + 2.2 + 1.2)
    for v in (-4.4, 4.4):
        y.add("timber_l", 0, v, BASE + 7.3)
        for k in range(2):
            y.add("sack", 1.6, v, BASE + 2.2 + 2.3 * k)


def stairs(y, count):
    """돌판을 겹쳐 쌓은 계단. 앞은 -x"""
    for i in range(count):
        for v in (-2.55, 2.55):
            y.add("paver_m", 1.7 * i, v, BASE + 0.5 + 1.0 * i)
    # 계단 속을 채운 돌
    for level in range(5):
        first = math.ceil(1.8 * (level + 1))
        back, front = 1.7 * (count - 1) + 2.4, 1.7 * first - 2.4
        n = int((back - front) / 5.0)
        for i in range(n):
            for v in spread(4, 2.52):
                y.add("brick", back - 2.5 - 5.0 * i, v, BASE + 0.9 + 1.8 * level)
    for i in range(2, count, 3):
        for side in (-1, 1):
            y.add("cube", 1.7 * i, side * 6.7, BASE + 1.5)
            for k in range(1, (i + 2) // 3):
                y.add("cube", 1.7 * i, side * 6.7, BASE + 1.5 + 3.0 * k)
            if i == 5:
                y.add("lamp", 1.7 * i, side * 6.7, BASE + 6.0 + 1.5)


def cliff():
    y = Yard()
    # 맨 위. 이층 기와집, 유리방, 정자
    home = y.at(29.0, -8.0, TOP)
    ground_floor(home)
    rooms(home)
    # 가운데 층과 앞 발코니
    ground_floor(y.at(29.0, -8.0, TOP + 9.2))
    b = y.at(29.0, -8.0, TOP + 8.0)
    for x in (-5.6, 5.6):
        for v in spread(3, 8.8):
            b.add("timber_l", x, v, BASE + 0.6, 0, 90, 0)
    for x in (-9.5, -7.5):
        for v in spread(3, 8.1):
            b.add("plank", x, v, BASE + 0.85, 0, 90, 0)
    for v in spread(5, 4.8):
        b.add("rail", -10.1, v, BASE + 1.2 + 1.3, 0, 90, 0)
    wing(y.at(29.0, -8.0, TOP + 17.2), ("window", "door", "window"), ("wall", "wall", "wall"), 14)
    for v in (-8.6, 8.6):
        y.add("window_l", 29.0 - DEPTH / 2, -8.0 + v, BASE + TOP + 17.2 + 2.5 + 3.2, 0, 90, 0)
        y.add("timber_l", 29.0 - DEPTH / 2, -8.0 + v, BASE + TOP + 17.2 + 2.5 + 7.0, 0, 90, 0)
    nursery(y.at(27.0, -36.4, TOP, -20))
    wing(y.at(28.0, 35.6, TOP, 20), ("open",), ("open",), 6)

    # 가운데 단. 표지판 창고, 쉼터, 모종 틀
    shed(y.at(-1.0, -39.6, MID, 0))
    pergola(y.at(-4.6, 0.4, MID), "cube")
    cold_frame(y.at(-6.6, -13.6, MID), ("flower_lilac", "ball_green"))

    # 계단 두 곳
    stairs(y.at(-32.4, -22.0), 10)
    stairs(y.at(-8.8, -23.6, MID), 10)

    # 아래 마당
    gate(y.at(-55.0, -9.4, 0, 6))
    persimmon_tree(y.at(-28.0, -39.4))
    nursery(y.at(-2.0, 44.0, 0, -78))
    for x, v, yaw, plants in ((-24.0, -7.4, 0, ("bush", "ball_green")), (-24.0, 4.0, 0, ("ball_red", "flower_lilac")), (-35.4, 4.0, 0, ("ball_green", "bush"))):
        cold_frame(y.at(x, v, 0, yaw), plants)
    # 냇물을 건너는 다리
    b = y.at(-31.4, 27.2, 0, -21)
    for v in (-6.4, 6.4):
        for x in (-3.0, 3.0):
            b.add("cube", x, v, BASE + 1.5)
    for x in (-3.0, 3.0):
        for v in (-3.9, 3.9):
            b.add("timber_l", x, v, BASE + 3.6, 0, 90, 0)
    for v in spread(8, 2.05):
        b.add("plank", 0, v, BASE + 4.2 + 0.35)
    for x in (-3.7, 3.7):
        for v in spread(3, 5.1):
            b.add("rail", x, v, BASE + 4.9 + 1.3, 0, 90, 0)
    return y


def inside(points, x, y):
    """다각형 안쪽인지"""
    hit = False
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
            hit = not hit
    return hit


def edge(points, x, y):
    """다각형 둘레까지의 거리"""
    best = 999.0
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        dx, dy = x1 - x0, y1 - y0
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        best = min(best, math.hypot(x - x0 - dx * t, y - y0 - dy * t))
    return best


def on_water(x, y):
    """물 가운데인지. 물가는 아님"""
    return inside(POOL, x, y) and edge(POOL, x, y) > 1.5


def clear(y, zone, x, v, radius, tall=9.0):
    """그 단의 빈 땅인지. zone은 0, MID, TOP"""
    for shape in (POOL, STREAM):
        if (shape is POOL) == (zone == 0) and (inside(shape, x, v) or edge(shape, x, v) < radius):
            return False
    top, middle = inside(SUMMIT, x, v), inside(MIDDLE, x, v)
    if zone == TOP and not (top and edge(SUMMIT, x, v) > radius + 0.6):
        return False
    if zone == MID and not (middle and not top and edge(MIDDLE, x, v) > radius + 0.6 and edge(SUMMIT, x, v) > radius + 2.6):
        return False
    if zone == 0 and (top or middle or min(edge(SUMMIT, x, v), edge(MIDDLE, x, v)) < radius + 3.0 or math.hypot(x, v) > 56.4 - radius):
        return False
    return y.room(x, v, radius, BASE + zone, BASE + zone + tall)


def walls(y, rng):
    """아래 마당을 두른 담. 문과 냇물 자리는 비움"""
    for level in range(5):
        for i in range(70):
            a = 360 * (i + 0.5 * (level % 2)) / 70
            x, v = polar(a, 58.0)
            if 66 < a < 258 and abs(a - 189.7) > 6.6 and not inside(POOL, x * 0.96, v * 0.96) and edge(POOL, x * 0.96, v * 0.96) > 1.5:
                y.add("brick_m", x, v, BASE + 0.8 + 1.6 * level, 0, a + 90, 0)
                if level == 4:
                    y.add("rail", x, v, BASE + 8.0 + 1.3, 0, a + 90, 0)
    # 맨 위 뒤쪽의 낮은 담
    for level in range(2):
        for x, v, a in along([polar(a, 51.0) for a in range(-62, 58, 6)], 5.1, 0.25 + 0.5 * level):
            if y.room(x, v, 1.0, BASE + TOP + 1.6 * level + 0.2, BASE + TOP + 1.6 * level + 1.4):
                y.add("brick_m", x, v, BASE + TOP + 0.8 + 1.6 * level, 0, a, 0)
                if level:
                    y.add("rail", x, v, BASE + TOP + 3.2 + 1.3, 0, a, 0)
    for i in range(16):
        a = 74 + 12 * i
        x, v = polar(a, 55.0)
        if clear(y, 0, x * 0.96, v * 0.96, 1.0) and y.room(x, v, 1.4, BASE, BASE + 8):
            for level in range(2):
                y.add("cube_white", x, v, BASE + 1.5 + 3.0 * level, 0, a, 0)
            if i % 2:
                y.add("lamp", x, v, BASE + 7.5)
            else:
                y.add("pot", x, v, BASE + 6.0 + 1.3)
                y.add("bush", x, v, BASE + 6.0 + 3.95)


def heap(y, kind, layers, gap, high):
    """삼각형으로 쌓은 통나무나 각목. y 방향으로 나란히"""
    for row in range(layers):
        for v in spread(layers - row, gap):
            if kind.startswith("log"):
                y.add(kind, 0, v, BASE + 0.8 + 1.5 * row, 90, 0, 0)
            else:
                y.add(kind, 0, v, BASE + high * (row + 0.5))


def tower(y, kind, count, high, twist=5):
    for level in range(count):
        y.add(kind, 0, 0, BASE + high * (level + 0.5), 0, twist * (level % 3), 0)


def jars(y):
    for x, v in ((-2.3, 0), (2.3, 0), (0, 4.0)):
        y.add("jar", x, v - 1.6, BASE + 2.5)
        y.add("jar_lid", x, v - 1.6, BASE + 5.55)


def harvest(y):
    """감 상자와 자루, 통"""
    for k in range(2):
        y.add("crate", -1.6, 0, BASE + 1.1 + 2.2 * k, 0, 6 * k, 0)
    for d in (-1.2, 1.2):
        y.add("persimmon", -1.6 + d, 0, BASE + 4.2)
    for k in range(3):
        y.add("sack", -1.4, 4.0, BASE + 1.2 + 2.3 * k, 0, 7 * k, 0)
    for k in range(2):
        y.add("barrel_brown", 2.6, 2.2, BASE + 1.5 + 3.0 * k)
        y.add("barrel_brown", 2.6, -1.0, BASE + 1.5 + 3.0 * k)


def bamboo(y):
    """막대로 만든 대숲. 꼭대기에 고사리 잎"""
    for i in range(12):
        x, v = polar(137.5 * i, 1.25 * math.sqrt(i + 0.3))
        y.add("stick", x, v, BASE + 4.0)
        if i % 2 == 0:
            y.add("stick", x, v, BASE + 12.0)
    for i in range(4):
        x, v = polar(90 * i, 1.8)
        y.add("fern", x, v, BASE + 16.9 + 0.3 * i, 0, 50 * i, 0)


def lantern(y):
    y.add("cube", 0, 0, BASE + 1.5)
    y.add("cube_white", 0, 0, BASE + 4.5)
    y.add("lamp", 0, 0, BASE + 7.5)


def pots(y, kinds):
    for i, a in enumerate((0, 120, 240)):
        x, v = polar(a, 1.85)
        y.add("pot", x, v, BASE + 1.3)
        y.add(kinds[i % len(kinds)], x, v, BASE + 3.95, 0, 50 * i, 0)


def raft(y):
    """통나무 뗏목"""
    for v in spread(5, 1.65):
        y.add("log_cream", 0, v, BASE + 0.95, 90, 0, 0)
    for x in (-2.6, 2.6):
        y.add("timber_m", x, 0, BASE + 2.35, 0, 90, 0)
    y.add("barrel_brown", 0, 1.6, BASE + 1.75 + 1.5)
    y.add("buoy", 0, -1.8, BASE + 1.75 + 0.45)


def pines(y, kind):
    for a in range(0, 360, 120):
        x, v = polar(a, 2.75)
        y.add("barrel_brown", x, v, BASE + 1.5)
        y.add(kind, x, v, BASE + 5.5, 0, a, 0)


def flowers(y, kinds):
    for i, a in enumerate((0, 120, 240)):
        x, v = polar(a, 1.8)
        y.add(kinds[i % len(kinds)], x, v, BASE + 1.45, 0, 50 * i, 0)


def yards(y, rng):
    """세 단의 빈 땅에 살림을 묶음으로 놓음"""
    def put(zone, radius, make, seed, tall=9.0, limit=1):
        """정해진 순서로 자리를 찾아 놓음"""
        done = 0
        search = random.Random(seed)
        for _ in range(2500):
            a, d = search.uniform(0, 360), 56 * math.sqrt(search.random())
            x, v = polar(a, d)
            if clear(y, zone, x, v, radius, tall):
                make(y.at(x, v, zone, round(a / 15) * 15))
                done += 1
                if done == limit:
                    break
        if done < limit:
            print("모자람", seed, done, limit)

    # 집 앞 길
    for i in range(6):
        for d in (-1.6, 1.6):
            y.place("paver_s", 17.4 - 3.2 * i, -8.0 + d, 1.2, TOP + 0.5, low=BASE + TOP)
    for zone, line in ((TOP, [(9.6, -24.0), (11.0, -8.0), (11.0, 9.0)]), (MID, [(-10.8, -22.0), (-10.8, -8.0)]), (0, [(-51.0, -8.6), (-44.0, -8.6), (-37.0, -12.0), (-36.0, -21.0)]), (0, [(-40.0, -9.0), (-41.0, 8.0), (-34.0, 18.0)])):
        for x, v, a in along(line, 3.3):
            for d in (-1.6, 1.6):
                q = (x + d * math.sin(math.radians(a)), v - d * math.cos(math.radians(a)))
                y.place("paver_s", *q, 1.3, zone + 0.5, a, BASE + zone, BASE + zone + 4)

    put(0, 8.0, persimmon_tree, 1, 22.0)
    put(TOP, 4.6, bamboo, 2, 20.0, 3)
    put(0, 5.4, lambda q: cold_frame(q, ("bush", "flower_lilac")), 3, limit=2)
    put(TOP, 5.8, lambda q: flower_bed(q, ("ball_red", "flower_lilac")), 4)
    put(0, 5.8, lambda q: flower_bed(q, ("bush", "ball_green")), 5)
    put(0, 4.4, lambda q: heap(q, "log_brown", 5, 1.65, 1.5), 6)
    put(TOP, 4.4, lambda q: heap(q, "log_cream", 5, 1.65, 1.5), 7)
    put(0, 4.4, lambda q: heap(q, "timber_l", 6, 1.3, 1.2), 8)
    put(TOP, 4.3, harvest, 9)
    put(0, 4.3, harvest, 10, limit=2)
    put(0, 4.3, jars, 11, limit=2)
    put(TOP, 4.3, jars, 12, limit=2)
    put(MID, 4.3, jars, 13)
    for i, (zone, kind) in enumerate(((0, "glass_crack"), (TOP, "glass_crack"), (0, "glass_pane"), (TOP, "glass_pane"))):
        put(zone, 3.3, lambda q: tower(q, kind, 18, 0.5), 20 + i, 10.0)
    for i, zone in enumerate((0, 0, TOP, MID)):
        put(zone, 3.2, lambda q: tower(q, "plate_star" if i % 2 else "plate_anchor", 14, 0.7), 30 + i, 10.0)
    put(0, 3.9, lambda q: [tower(q.at(0, d), "plank", 12, 0.7, 0) for d in (-1.05, 1.05)], 40)
    put(0, 4.2, lambda q: pines(q, "cone_green"), 41, limit=3)
    put(TOP, 4.2, lambda q: pines(q, "cone_orange"), 42, limit=2)
    put(0, 1.7, lambda q: tower(q, "buoy", 8, 0.9, 0), 43)
    put(MID, 1.7, lambda q: tower(q, "buoy", 5, 0.9, 0), 44)
    for i, zone in enumerate((0, TOP, MID, 0, TOP)):
        put(zone, 3.3, lambda q: flowers(q, (("flower_lilac",), ("bush", "ball_red"), ("ball_green", "flower_lilac"))[i % 3]), 50 + i, 6.0, 3)

    for i, zone in enumerate((0, MID, TOP)):
        put(zone, 2.2, lantern, 60 + i, limit=(4, 2, 3)[i])
        put(zone, 2.9, lambda q: pots(q, (("flower_lilac", "bush"), ("bush",), ("ball_red", "flower_lilac"))[i]), 63 + i, 6.0, (4, 2, 3)[i])
        put(zone, 2.3, lambda q: tower(q, "jar", 1, 5.0) or q.add("jar_lid", 0, 0, BASE + 5.55), 66 + i, 6.5, (3, 1, 3)[i])
        put(zone, 1.4, lambda q: tower(q, "barrel_brown", 2, 3.0), 69 + i, 6.5, (4, 2, 3)[i])
    raft(y.at(-17.0, 25.4, 0, 14))
    # 유리방 안의 화초
    for x, v, z, turn in ((27.0, -36.4, TOP, -20), (-2.0, 44.0, 0, -78)):
        g = y.at(x, v, z, turn)
        for k, d in enumerate(spread(4, 3.2)):
            g.add(("ball_green", "flower_lilac")[k % 2], -0.9, d, BASE + 1.45 + (1.0 if abs(d) < 4 else 0), 0, 40 * k, 0)

    # 물가를 두른 돌
    for x, v, a in along(POOL[::-1][1:-1], 3.2):
        if y.room(x, v, 1.4, BASE, BASE + 2.6):
            y.add("cube", x, v, BASE + 1.5, 0, a, 0)
    # 담 안쪽의 산울타리. 네 그루씩 묶음
    for i in range(70):
        a = 68 + 3.2 * i
        if i % 7 < 4:
            x, v = polar(a, 54.6)
            if clear(y, 0, x * 0.97, v * 0.97, 1.0) and y.room(x, v, 1.35, BASE, BASE + 8):
                y.add("ball_green" if i // 7 % 2 else "bush", x, v, BASE + 1.45, 0, 40 * i, 0)

    # 물가의 고사리와 물길의 디딤돌
    for i, (x, v, a) in enumerate(along(POOL + POOL[:1], 3.6)):
        if i % 4 < 2 and y.room(x, v, 1.6, BASE, BASE + 3) and x < 2:
            y.add("fern", x, v, BASE + 1.2, 0, 60 * i, 0)
    for i, (x, v, a) in enumerate(along(STREAM + STREAM[:1], 3.6)):
        if i % 4 < 2 and x > 8 and y.room(x, v, 1.6, BASE + TOP, BASE + TOP + 3):
            y.add("fern", x, v, BASE + TOP + 1.2, 0, 60 * i, 0)
    for i in range(3):
        y.add("disc", 13.0, 16.2 + 4.0 * i, BASE + TOP + 0.55, 0, 40 * i, 0)


def dress(y):
    """바위와 난간, 살림"""
    rng = random.Random(12)

    # 단 끝의 난간과 등
    for points, high, stops in ((FRONT_TOP, TOP, 5.4), (FRONT_MID, MID, 5.4)):
        for i, (x, v, a) in enumerate(along(points, stops)):
            q = (x + 1.6 * math.sin(math.radians(a)), v - 1.6 * math.cos(math.radians(a)))
            if y.room(*q, 1.2, BASE + high, BASE + high + 6) and not (high == TOP and 11.5 < v < 28.5):
                y.add("brick_m", *q, BASE + high + 0.8, 0, a, 0)
                y.add("rail", *q, BASE + high + 1.6 + 1.3, 0, a, 0)

    # 절벽을 덮은 바위. 아래에서 위로
    ring = [polar(a, 53.6) for a in range(-101, 66, 6)]
    faces = [(FRONT_TOP, 0.0, TOP), (FRONT_MID, 0.0, MID), (ring, 0.0, TOP)]
    for points, low, high in faces:
        inner = points is ring
        for level in range(int(high / 2.5)):
            for x, v, a in along(points, 4.1, 0.25 + 0.5 * (level % 2)):
                n = (math.sin(math.radians(a)), -math.cos(math.radians(a)))
                out = 0.3 if inner else -1.5
                q = (x + n[0] * out + rng.uniform(-0.3, 0.3), v + n[1] * out + rng.uniform(-0.3, 0.3))
                z = BASE + 1.6 + 2.5 * level
                if inner and math.atan2(v, x) < math.radians(-70) and level * 2.5 > MID - 2.4:
                    continue
                if points is FRONT_TOP and v < 12.0 and z < BASE + MID + 1.0:
                    continue
                if points is FRONT_TOP and FALL[0] - 1.6 < v < FALL[1] + 1.6:
                    continue
                if y.room(*q, 0.9, z - 0.6, z + 0.6):
                    y.add("rock", *q, z, 0, rng.uniform(0, 360), 0)
    # 바위틈의 풀과 꽃
    for points, high in ((FRONT_TOP, TOP), (FRONT_MID, MID), (ring, TOP)):
        for level in range(1, int(high / 2.5), 2):
            for i, (x, v, a) in enumerate(along(points, 4.1, 0.75)):
                if (i * 5 + level * 3) % 11 > 2:
                    continue
                out = 2.6 if points is ring else -3.6
                q = (x + math.sin(math.radians(a)) * out, v - math.cos(math.radians(a)) * out)
                z = BASE + 2.4 + 2.5 * level
                rock = any(math.dist(q, slot[:2]) < 3.4 and abs(slot[2] - z) < 2.0 for slot in y.parts["rock"])
                if rock and y.room(*q, 0.3, z, z + 0.8):
                    y.add(("fern", "ball_green", "flower_lilac", "fern")[(i + level) % 4], *q, z, 0, 50 * i, 0)
    walls(y, rng)
    yards(y, rng)
    # 담 밖의 산울타리
    for i in range(62):
        a = 66 + 3.0 * i
        x, v = polar(a, 61.4)
        if i % 7 < 4 and abs(a - 189.7) > 8 and not inside(POOL, x * 0.88, v * 0.88):
            y.place(("ball_green", "bush")[i // 7 % 2], x, v, 1.35, 1.45, 40 * i)
    # 남은 수는 절벽 밑과 물가의 바위로 채움
    spots = [(x, v) for x, v, _ in along(POOL + POOL[:1], 4.4)]
    spots += [(x - 5.0, v) for x, v, _ in along(FRONT_MID[:5], 5.0)]
    spots += [polar(a, 58.6) for a in range(-98, 64, 4)]
    spots += [(x - 6.0, v) for x, v, _ in along(FRONT_TOP[5:], 4.4)]
    spots += [polar(a, 62.4) for a in range(-96, 64, 4)]
    for level in range(8):
        for x, v in spots:
            if y.total() >= TOTAL:
                return
            z = BASE + 1.6 + 2.5 * level
            if level > 1 and math.hypot(x, v) < 56.5 or z > BASE + (MID if math.atan2(v, x) < math.radians(-68) else TOP):
                continue
            if level > 5 and math.hypot(x, v) > 61:
                continue
            if y.room(x, v, 1.2, z - 0.6, z + 0.6) and not on_water(x, v):
                y.add("rock", x, v, z, 0, rng.uniform(0, 360), 0)


def layout():
    y = cliff()
    dress(y)
    return y.parts


if __name__ == "__main__":
    p = layout()
    print(len(p), sum(map(len, p.values())), {k: len(v) for k, v in p.items()})
