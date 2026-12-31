"""유리 온실. 부품 1,900개, 38종. 금 간 유리는 온실이 아니라 바깥 모종 틀의 덮개로 씀"""
import math
import random

from hanok_layout import persimmon_tree
from layout_kit import BASE, Yard, polar, spread

RADIUS = 50.0
TOTAL = 1900
UNIT = 5.4
WALL = 4.8


def glass_wall(y, count, rows, door=()):
    """x가 바깥(-x)인 유리벽. 아래는 벽돌 3단"""
    for i, v in enumerate(spread(count, UNIT)):
        for level in range(3):
            if i in door:
                continue
            z = BASE + 0.8 + 1.6 * level
            if level % 2:
                y.add("brick_m", 0, v, z, 0, 90, 0)
            else:
                for d in (-1.35, 1.35):
                    y.add("brick_s", 0, v + d, z, 0, 90, 0)
        for r in range(rows):
            if i not in door or r > 1:
                y.add("glass_pane", 0, v, BASE + WALL + 2.0 + 4.0 * r, 0, 90, 90)
    for i in range(count + 1):
        v = (i - count / 2) * UNIT
        for r in range(rows // 2):
            y.add("iron_bar", -0.3, v, BASE + WALL + 4.0 + 8.0 * r, 90, 0, 0)


def glass_roof(y, columns, half, slope, rows, base):
    """용마루가 y 방향인 유리 지붕"""
    s, c = math.sin(math.radians(slope)), math.cos(math.radians(slope))
    top = base + half * s / c
    step = (half / c - 4.1) / (rows - 1)
    for side in (-1, 1):
        for r in range(rows):
            away = half / c - 2.0 - step * r
            for v in spread(columns, UNIT):
                y.add("glass_pane", side * (away * c + 0.3 * s), v, top - away * s + (0.3 + 0.12 * r) * c, 0, 90, -side * slope)
        bars = max(1, round(half / c / 8.0))
        for i in range(columns + 1):
            for k in range(bars):
                away = half / c - 4.0 - (half / c - 8.0) * (k / (bars - 1) if bars > 1 else 0)
                y.add("iron_bar", side * (away * c + 0.7 * s), (i - columns / 2) * UNIT, top - away * s + 0.7 * c, -side * slope, 0, 0)
    length = columns * UNIT
    n = max(2, round(length / 7.6))
    for v in spread(n, (length - 7.4) / (n - 1)):
        y.add("iron_bar", 0, v, top + 1.0, 0, 90, 0)
    return top


def beam(y, length, z, x):
    n = max(2, math.ceil(length / 8.0))
    for v in spread(n, (length - 7.8) / (n - 1)):
        y.add("iron_bar", x, v, z, 0, 90, 0)


def halls(y):
    """가운데 높은 온실과 양쪽 낮은 온실"""
    depth, wide = 5, 4
    hx, hy = depth * UNIT / 2, wide * UNIT / 2
    glass_wall(y.at(-hx, 0), wide, 4, (1, 2))
    glass_wall(y.at(hx, 0, 0, 180), wide, 4)
    for side in (-1, 1):
        for i, v in enumerate(spread(depth, UNIT)):
            # 낮은 온실과 만나는 곳은 위쪽 유리만
            joined = 0 < i < 4
            for r in range(4):
                if not joined or r > 1:
                    y.add("glass_pane", v, side * hy, BASE + WALL + 2.0 + 4.0 * r, 0, 0, 90)
            if not joined:
                for level in range(3):
                    if level % 2:
                        y.add("brick_m", v, side * hy, BASE + 0.8 + 1.6 * level)
                    else:
                        for d in (-1.35, 1.35):
                            y.add("brick_s", v + d, side * hy, BASE + 0.8 + 1.6 * level)
        for i in range(1, depth):
            for r in range(2):
                y.add("iron_bar", (i - depth / 2) * UNIT, side * (hy + 0.3), BASE + WALL + 4.0 + 8.0 * r, 90, 0, 0)
    eave = BASE + WALL + 16.0
    for side in (-1, 1):
        beam(y, wide * UNIT, eave + 0.4, side * hx)
        beam(y.at(0, side * hy, 0, 90), depth * UNIT, eave + 0.4, 0)
        # 박공의 유리
        for r, count in enumerate((3, 1)):
            for v in spread(count, UNIT):
                y.add("glass_pane", v, side * hy, eave + 2.8 + 4.0 * r, 0, 0, 90)
        y.add("iron_bar", 0, side * (hy + 0.3), eave + 4.6, 90, 0, 0)
    top = glass_roof(y, wide, hx + 0.6, 34, 5, eave + 0.6)
    for v in (-7.0, 0.0, 7.0):
        y.add("lamp", 0, v, top + 1.4 + 1.5)

    low = BASE + WALL + 8.0
    for side in (-1, 1):
        w = y.at(0, side * (hy + 1.5 * UNIT))
        for face in (-1, 1):
            glass_wall(w.at(face * 1.5 * UNIT, 0, 0, 0 if face < 0 else 180), 3, 2)
            beam(w, 3 * UNIT, low + 0.4, face * 1.5 * UNIT)
        glass_wall(w.at(0, side * 1.5 * UNIT, 0, -90 * side), 3, 2)
        beam(w.at(0, side * 1.5 * UNIT, 0, 90), 3 * UNIT, low + 0.4, 0)
        w.add("glass_pane", 0, side * 1.5 * UNIT, low + 1.6, 0, 0, 90)
        glass_roof(w, 3, 1.5 * UNIT + 0.4, 24, 3, low + 0.6)


def palm(y, height):
    for level in range(height):
        y.add("log_brown", 0, 0, BASE + 4.0 + 8.0 * level)
    z = BASE + 8.0 * height
    for a in range(0, 360, 60):
        x, v = polar(a, 2.9)
        y.add("fern", x, v, z + 0.6, -14, a, 0)
    y.add("fern", 0, 0, z + 1.4)


def inside(y):
    """온실 안. 가운데 길과 양쪽 화단"""
    for x in spread(8, 3.2):
        for v in spread(2, 3.2):
            y.add("paver_s", x, v, BASE + 0.5)
    for v in spread(12, 3.2):
        if abs(v) > 3.3:
            for x in spread(2, 3.2):
                y.add("paver_s", x, v, BASE + 0.5)
    for x, v, h in ((-7.6, -6.6, 2), (7.4, 6.6, 2), (7.6, -6.4, 1), (-7.4, 6.8, 1)):
        palm(y.at(x, v), h)
        for k, a in enumerate((45, 135, 225, 315)):
            dx, dv = polar(a, 3.4)
            y.add(("flower_lilac", "bush", "fern", "ball_green")[k] if h == 2 else ("bush", "flower_lilac")[k % 2], x + dx, v + dv, BASE + (1.2 if k == 2 and h == 2 else 1.5))
    for side in (-1, 1):
        w = y.at(0, side * 19.0)
        for x in (-1.9, 1.9):
            for i, v in enumerate(spread(4, 3.1)):
                w.add(("ball_green", "flower_lilac", "bush", "ball_red")[(i + (x > 0)) % 4], x, v, BASE + 1.45, 0, 40 * i, 0)
        # 나무 선반에 화분
        for x in (-5.4, 5.4):
            for v in (-5.6, 5.6):
                w.add("timber_m", x, v, BASE + 2.5, 90, 0, 0)
            for d in (-1.0, 1.0):
                w.add("plank", x + d, -3.7, BASE + 5.35, 0, 90, 0)
                w.add("plank", x + d, 3.9, BASE + 5.35, 0, 90, 0)
            for i, v in enumerate(spread(4, 3.3)):
                w.add("pot", x, v, BASE + 5.7 + 1.3)
                w.add(("flower_lilac", "bush")[i % 2], x, v, BASE + 5.7 + 3.95, 0, 40 * i, 0)
            for v in spread(3, 3.2):
                w.add("jar" if v else "barrel_brown", x, v * 1.05, BASE + (2.5 if v else 1.5)) if side > 0 else w.add("sack", x, v * 1.12, BASE + 1.2, 0, 0, 0)


def cold_frame(y, plants):
    """벽돌 틀에 금 간 유리를 덮은 모종 틀"""
    for side in (-1, 1):
        for level in range(3):
            for v in spread(2, 5.1):
                y.add("brick_m", side * 4.2, v, BASE + 0.8 + 1.6 * level, 0, 90, 0)
            for x in spread(2, 3.05):
                y.add("brick_s", x, side * 3.9, BASE + 0.8 + 1.6 * level)
    for i, x in enumerate((-1.6, 1.6)):
        for v in (-1.6, 1.6):
            y.add(plants[i], x, v, BASE + 2.4)
    for x in (-2.05, 2.05):
        for v in (-2.6, 2.6):
            y.add("glass_crack", x, v, BASE + 4.8 + 0.3, 0, 90, 0)


def layout():
    y = Yard()
    house = y.at(6.0, 0.0)
    halls(house)
    inside(house)

    # 앞길과 가운데 둥근 마당
    for i in range(5):
        for v in (-2.6, 2.6):
            if not 1 < i < 4:
                y.add("paver_m", -11.6 - 5.2 * i, v, BASE + 0.5)
    c = y.at(-24.6, 0.0)
    for radius, count, kind in ((5.6, 8, "cube_white"), (9.2, 17, "paver_s")):
        for i in range(count):
            a = 360 * i / count
            x, v = polar(a, radius)
            if kind == "cube_white" or y.room(-24.6 + x, v, 1.2, BASE, BASE + 3):
                c.add(kind, x, v, BASE + (1.5 if kind == "cube_white" else 0.5), 0, a, 0)
    # 분수. 돌 접시 위의 꽃
    for i in range(3):
        c.add("disc", 0, 0, BASE + 0.45 + 0.9 * i)
    c.add("jar", 0, 0, BASE + 2.7 + 2.5)
    for a in range(0, 360, 72):
        x, v = polar(a, 3.4)
        c.add("fern", x * 0.75, v * 0.75, BASE + 3.9, 0, a, 0)
    c.add("flower_lilac", 0, 0, BASE + 7.7 + 1.4)

    # 모종 틀. 집 앞 양쪽
    for x, v, yaw, plants in ((-15.6, -13.0, 0, ("ball_green", "bush")), (-15.6, -24.0, 0, ("bush", "flower_lilac")), (-15.6, 13.0, 0, ("flower_lilac", "ball_green")), (-15.6, 24.0, 0, ("bush", "ball_red")), (-26.0, -18.6, 0, ("ball_red", "ball_green")), (-26.0, 18.6, 0, ("ball_green", "flower_lilac"))):
        cold_frame(y.at(x, v, 0, yaw), plants)
    garden(y)
    return y.parts


def tool_shed(y):
    """통나무 벽과 파란 지붕의 연장 창고"""
    for level in range(5):
        z = BASE + 0.8 + 1.6 * level
        for side in (-1, 1):
            y.add("log_cream", side * 3.6, 0, z, 0, 0, 90)
            if side > 0 or level > 3:
                y.add("log_cream", 0, side * 3.6, z, 90, 0, 0)
    for d in (-1.05, 1.05):
        y.add("shutter", d, -3.6, BASE + 2.6, 90, 90, 0)
    for x in (-3.0, 3.0):
        y.add("timber_m", x, -3.6, BASE + 2.6, 90, 0, 0)
    for side in (-1, 1):
        for v in spread(5, 2.05):
            y.add("plank_blue", side * 2.9, v, BASE + 10.0, -side * 32, 0, 0)
    y.add("timber_l", 0, 0, BASE + 12.6, 0, 90, 0)


def pergola(y, table="barrel"):
    """천을 늘어뜨린 쉼터"""
    for x in (-5.4, 5.4):
        for v in (-6.0, 6.0):
            y.add("log_brown", x, v, BASE + 4.0)
        for v in (-4.1, 4.1):
            y.add("timber_l", x, v, BASE + 8.6, 0, 90, 0)
    for v in spread(7, 2.05):
        for side in (-1, 1):
            y.add("awning_cream", side * 2.6, v, BASE + 9.9, -8, 0 if side > 0 else 180, 0)
    for x in spread(3, 3.2):
        for v in spread(4, 3.2):
            y.add("paver_s", x, v, BASE + 0.5)
    y.add(table, 0, 0, BASE + 1.0 + 1.5)
    y.add("disc", 0, 0, BASE + 4.0 + 0.45)
    y.add("pot", 0, 0, BASE + 4.9 + 1.3)
    y.add("flower_lilac", 0, 0, BASE + 4.9 + 3.95)
    for a in (45, 135, 225, 315):
        x, v = polar(a, 4.2)
        y.add("cube", x, v, BASE + 1.0 + 1.5, 0, a, 0)


def flower_bed(y, kinds):
    """나무로 두른 꽃밭. 안에 네 포기씩 두 줄"""
    for side in (-1, 1):
        for d in (-3.0, 3.0):
            y.add("timber_m", side * 3.6, d * 0.88, BASE + 0.6, 0, 90, 0)
        y.add("timber_m", 0, side * 5.9, BASE + 0.6)
    for i, v in enumerate(spread(4, 2.95)):
        for x in (-1.5, 1.5):
            kind = kinds[(i // 2) % len(kinds)]
            y.add(kind, x, v, BASE + 1.45, 0, 47 * i + 20 * x, 0)


def nursery(y):
    """묘목용 작은 온실"""
    for face in (-1, 1):
        glass_wall(y.at(face * UNIT, 0, 0, 0 if face < 0 else 180), 3, 2, (1,) if face < 0 else ())
        y.add("iron_bar", face * UNIT, -4.1, BASE + WALL + 8.4, 0, 90, 0)
        y.add("iron_bar", face * UNIT, 4.1, BASE + WALL + 8.4, 0, 90, 0)
        glass_wall(y.at(0, face * 1.5 * UNIT, 0, -90 * face), 2, 2)
        y.add("glass_pane", 0, face * 1.5 * UNIT, BASE + WALL + 9.7, 0, 0, 90)
    glass_roof(y, 3, UNIT + 0.5, 30, 2, BASE + WALL + 8.6)
    for v in spread(3, 4.4):
        y.add("pot", 2.6, v, BASE + 1.3)
        y.add("flower_lilac", 2.6, v, BASE + 3.95)
        y.add("paver_s", -1.6, v * 0.75, BASE + 0.5)


def garden(y):
    rng = random.Random(8)
    nursery(y.at(-23.0, -36.0, 0, 57))
    for x, v, turn in ((-21.0, 36.6, 0), (31.0, -23.0, 50), (31.5, 23.0, 110)):
        persimmon_tree(y.at(x, v, 0, turn))
        # 나무 밑을 두른 벽돌 두 단
        for level in range(2):
            for i in range(10):
                q, w = polar(36 * i + 18 * level, 5.0)
                y.add("brick_s", x + q, v + w, BASE + 0.8 + 1.6 * level, 0, 36 * i + 18 * level + 90, 0)
    tool_shed(y.at(7.0, -37.4, 0, 180))
    pergola(y.at(5.0, 36.8, 0, 90))

    # 금 간 유리 더미
    for x, v, yaw in ((20.0, -32.6, 40), (15.2, -35.6, 30), (24.4, 8.0, 90), (24.4, 13.4, 90)):
        for level in range(18):
            y.add("glass_crack", x, v, BASE + 0.25 + 0.5 * level, 0, yaw + 5 * (level % 3), 0)
    # 뒤뜰의 바위 정원
    for i in range(34):
        a = i * 137.508
        d = 1.35 * math.sqrt(i)
        x, v = polar(a, d)
        z = 1.6 + (2.4 if d < 4.6 else 0) + (2.2 if d < 2.4 else 0)
        y.add("rock", 34.0 + x * 0.85, v * 1.25, BASE + z, 0, rng.uniform(0, 360), 0)
    for a in range(0, 360, 40):
        x, v = polar(a, 1.0)
        y.add("fern" if a % 80 else "flower_lilac", 34.0 + x * 5.6, v * 8.6, BASE + 3.2 + 1.2, 0, a, 0)

    # 벽 옆의 장독과 물통, 자루
    for i, (x, v) in enumerate(((-9.4, 32.0), (-9.4, 36.4), (-9.4, 40.8), (-4.4, -32.4), (-4.4, -36.8), (-4.4, -41.2), (-9.0, -36.8), (-9.0, -41.2), (-9.0, -32.4))):
        if y.place("jar", x, v, 2.0, 2.5):
            y.add("jar_lid", x, v, BASE + 5.55)
    for i, (x, v) in enumerate(((23.4, -12.6), (23.4, -9.8), (23.4, -7.0), (26.0, -11.2), (26.0, -8.4), (-14.0, 31.4), (17.0, 31.4), (17.0, 34.2))):
        if y.place("barrel", x, v, 1.15, 1.5) and i % 2 == 0:
            y.add("barrel", x, v, BASE + 4.5)
    for x, v, yaw in ((22.6, -4.4, 90), (22.6, 3.6, 90), (-36.0, 12.0, 70), (-36.4, -10.0, 110)):
        if y.place("crate", x, v, 2.4, 1.1, yaw):
            for d in (-1.2, 1.2):
                c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
                y.add("persimmon", x + c * d, v + q * d, BASE + 1.85)
    for x, v in ((-35.0, -4.8), (-38.0, 6.8), (24.6, 28.6)):
        for level in range(4):
            y.add("disc_yellow", x, v, BASE + 0.45 + 0.9 * level)

    # 낮은 벽돌담 세 단. 앞은 드나드는 문
    for level in range(3):
        for i in range(58):
            a = 180 + 360 * (i + 0.5 * (level % 2) + 0.25) / 58
            if 7 < a - 180 < 353:
                x, v = polar(a, 48.4)
                if y.room(x, v, 1.6, BASE + 1.6 * level, BASE + 1.6 * level + 1.6) or math.hypot(x + 23, v + 36) > 11.5:
                    y.add("brick_m", x, v, BASE + 0.8 + 1.6 * level, 0, a + 90, 0)
    for i in range(58):
        a = -86 + 360 * (i + 0.75) / 58
        x, v = polar(a, 48.4)
        if a < 146 and math.hypot(x + 23, v + 36) > 11.5:
            y.add("brick_m", x, v, BASE + 0.8 + 4.8, 0, a + 90, 0)
    n = 54
    for i in range(n):
        a = 180 + 360 * (i + 0.5) / n
        if 6 < a - 180 < 354:
            x, v = polar(a, 48.4)
            if math.hypot(x + 23, v + 36) < 11.5:
                continue
            back = -86 < (a + 180) % 360 - 180 < 146
            y.add("rail", x, v, BASE + (6.4 if back else 4.8) + 1.3, 0, a + 90, 0)
    for i in range(12):
        a = 180 + 7.5 + 345 * i / 11
        for level in range(2):
            y.add("cube_white" if level else "cube", *polar(a, 45.4 if i in (0, 11) else 45.9), BASE + 1.5 + 3.0 * level, 0, a, 0)
        y.add("lamp" if i in (0, 3, 8, 11) else "bush", *polar(a, 45.4 if i in (0, 11) else 45.9), BASE + 6.0 + (1.5 if i in (0, 3, 8, 11) else 1.4))

    # 꽃밭. 빈자리에 두 가지 꽃씩
    sets = [("flower_lilac", "bush"), ("ball_red", "ball_green"), ("bush", "ball_green"), ("flower_lilac", "ball_red")]
    count = 0
    for radius in (42.4, 35.0):
        for a in range(3, 360, 3):
            x, v = polar(a, radius)
            # 긴 자리라 두 곳을 봄
            if y.room(*(p + q for p, q in zip((x, v), polar(a + 90, 2.9))), 4.0) and y.room(*(p - q for p, q in zip((x, v), polar(a + 90, 2.9))), 4.0):
                flower_bed(y.at(x, v, 0, a), sets[count % 4])
                count += 1
    print("꽃밭", count)

    # 울타리 안쪽의 나무. 세 그루씩 묶고 사이를 비움
    for g in range(15):
        for i in range(3):
            a = 188 + 24 * g + 5.9 * i
            x, v = polar(a, 44.4)
            if y.room(x, v, 1.7):
                y.add("barrel_brown", x, v, BASE + 1.5)
                y.add("cone_orange" if g % 3 == 1 else "cone_green", x, v, BASE + 5.5, 0, 30 * i, 0)

    # 온실 안 바닥과 화초. 길 옆을 빈틈없이 메움
    for v in spread(17, 3.1):
        for x in spread(8 if abs(v) < 10.5 else 5, 3.1):
            y.place("paver_s", 6.0 + x, v, 1.5, 0.5, high=BASE + 3.0)
    for i, v in enumerate(spread(17, 3.1)):
        for k, x in enumerate(spread(8 if abs(v) < 10.5 else 5, 3.1)):
            if abs(v) > 1.7 and abs(x) > 1.7:
                kind = ("flower_lilac", "bush", "ball_green", "flower_lilac", "ball_red")[(i * 2 + k) % 5]
                y.place(kind, 6.0 + x, v, 1.3, 1.0 + 1.45, 30 * i, BASE + 1.05, BASE + 4.6)
    # 뒤쪽 담을 따라 산울타리와 꽃. 사이사이를 비움
    for i in range(58):
        a = -86 + 3.95 * i
        if i % 6 < 4 and a < 118:
            x, v = polar(a, 44.7)
            y.place("ball_green", x, v, 1.35, 1.5, 40 * i)
            x, v = polar(a + 1, 41.6)
            y.place(("flower_lilac", "bush")[i // 6 % 2], x, v, 1.35, 1.4, 50 * i)
    # 담을 따라 세 포기씩
    for g in range(30):
        for i in range(3):
            x, v = polar(186 + 12 * g + 3.9 * i, 44.7)
            y.place(("ball_green", "flower_lilac", "bush")[g % 3], x, v, 1.35, 1.45, 50 * i)

    # 쌓아 둔 자재. 빈자리를 찾아 놓음
    def free(radius):
        for d in (27.0, 30.0, 33.0, 36.0, 39.0, 42.0):
            for a in range(0, 360, 4):
                x, v = polar(a, d)
                if y.room(x, v, radius, BASE, BASE + 12):
                    return x, v, a
        print("자리 없음", radius)
        return None

    spot = free(4.2)
    if spot:
        pile = y.at(spot[0], spot[1], 0, spot[2])
        for row, count in enumerate((5, 4, 3, 2, 1)):
            for v in spread(count, 1.65):
                pile.add("log_brown", 0, v, BASE + 0.8 + 1.5 * row, 90, 0, 0)
    spot = free(3.9)
    if spot:
        pile = y.at(spot[0], spot[1], 0, spot[2])
        for level in range(12):
            for d in (-1.05, 1.05):
                pile.add("plank", 0, d, BASE + 0.35 + 0.7 * level)
    for _ in range(2):
        spot = free(3.4)
        if spot:
            for level in range(18):
                y.add("glass_pane", spot[0], spot[1], BASE + 0.25 + 0.5 * level, 0, spot[2] + 5 * (level % 3), 0)

    # 온실을 도는 길
    for d in range(0, 24):
        for side in (-1, 1):
            for x in (-10.4, 23.2):
                y.place("paver_s", x, side * (1.6 + 3.2 * d), 1.45, 0.5) if d < 10 else None
            y.place("paver_s", -7.0 + 3.2 * d, side * 30.4, 1.45, 0.5) if d < 11 else None
    # 현관 앞 넓은 돌바닥
    for x in spread(3, 5.2):
        for v in spread(4, 5.2):
            y.place("paver_m", -39.0 + x, v, 2.4, 0.5)
    # 길가의 납작돌과 작은 돌로 마저 채움
    for radius in (38.4, 34.4, 30.6, 27.0, 23.6, 40.4, 36.4, 32.4, 28.6, 25.2, 42.4, 22.0):
        for a in range(0, 360, 5):
            if y.total() >= TOTAL:
                return
            x, v = polar(a + radius, radius)
            y.place("paver_s", x, v, 1.45, 0.5, a + radius, high=BASE + 3.0)


if __name__ == "__main__":
    p = layout()
    print(len(p), sum(map(len, p.values())), {k: len(v) for k, v in p.items()})
