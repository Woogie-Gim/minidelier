"""마당 있는 한옥. 부품 900개, 26종. 짝: 암키와와 수키와, 장독과 뚜껑, 문 왼짝과 오른짝"""
import math

from layout_kit import BASE, Yard, polar, spread

RADIUS = 38.0
BAY = 8.6
DEPTH = 9.6
SLOPE = 36.0
FLOOR = BASE + 1.8 + 0.7
# 처마를 길게 빼면 게임 각도에서 문이 가려짐
EAVE = 1.9


def tile_roof(y, length, half, eave, rows, ridge_rows=1):
    """x가 앞뒤, y가 길이인 맞배지붕. eave는 처마 끝 높이, half는 용마루에서 처마까지 수평 거리"""
    s, c, t = math.sin(math.radians(SLOPE)), math.cos(math.radians(SLOPE)), math.tan(math.radians(SLOPE))
    columns = round(length / 3.6)
    top = eave + half * t
    step = (half / c - 4.7) / (rows - 1)
    for side in (-1, 1):
        for r in range(rows):
            away = half / c - 2.5 - step * r
            for kind, count, lift in (("tile_f", columns, 0.55 + 0.1 * r), ("tile_m", columns + 1, 1.15 + 0.1 * r)):
                for v in spread(count, 3.6):
                    y.add(kind, side * (away * c + lift * s), v, top - away * s + lift * c, -side * (SLOPE - 2), 0, 0)
    # 용마루
    count = max(2, round(length / 4.7))
    for r in range(ridge_rows):
        for v in spread(count, length / count):
            y.add("tile_m", 0, v, top + 1.75 + 0.75 * r, 0, 90, 0)
    return top


def wing(y, front, back, rafters):
    """한 채. front와 back은 칸마다 door, wall, open"""
    bays = len(front)
    length = bays * BAY
    fx = DEPTH / 2
    # 기단과 마루
    for x in (-fx - 1.9, fx + 1.9):
        n = round((length + 4) / 5.2)
        for v in spread(n, (length + 4 - 5) / (n - 1)):
            y.add("brick", x, v, BASE + 0.9, 0, 90, 0)
    for side in (-1, 1):
        for v in spread(2, 5.1):
            y.add("brick", v, side * (length / 2 + 0.7), BASE + 0.9)
    for v in spread(2, 5.2):
        for w in spread(bays + 1, BAY * 0.86):
            y.add("brick", v, w, BASE + 0.9, 0, 90, 0)
    n = int((length + 2.4) / 2.05)
    for v in spread(n, 2.05):
        y.add("plank", -2.0, v, FLOOR - 0.35)
    # 뒤쪽 절반은 가로로 깐 마루
    n = round((length + 1) / 8.1)
    for x in (3.05, 5.1):
        for v in spread(n, (length + 2 - 8) / max(1, n - 1)):
            y.add("plank", x, v, FLOOR - 0.35, 0, 90, 0)
    floor = FLOOR
    top = floor + 8.0
    for i in range(bays + 1):
        for x in (-fx, fx):
            y.add("log_brown", x, (i - bays / 2) * BAY, floor + 4.0)
    for row, x in ((front, -fx), (back, fx)):
        for i, what in enumerate(row):
            v = (i - (bays - 1) / 2) * BAY
            if what == "door":
                y.add("door_l", x, v - 1.72, floor + 4.0, 90, 0, 0)
                y.add("door_r", x, v + 1.72, floor + 4.0, 90, 0, 0)
            elif what == "wall":
                for level in range(2):
                    y.add("plaster_l", x, v, floor + 2.0 + 4.0 * level, 0, 90, 0)
    for side in (-1, 1):
        for level in range(2):
            y.add("plaster_l", 0, side * length / 2, floor + 2.0 + 4.0 * level)
    # 도리와 보
    for x in (-fx, fx):
        for i in range(bays):
            y.add("timber_l", x, (i - (bays - 1) / 2) * BAY, top + 0.6, 0, 90, 0)
    for i in range(bays + 1):
        y.add("timber_l", 0, (i - bays / 2) * BAY, top + 0.6)
    beam = top + 1.2
    half = fx + EAVE
    eave = beam - EAVE * math.tan(math.radians(SLOPE)) + 1.0
    # 서까래
    s, c = math.sin(math.radians(SLOPE)), math.cos(math.radians(SLOPE))
    peak = eave + half * math.tan(math.radians(SLOPE))
    for side in (-1, 1):
        for v in spread(rafters, (length + 3.0) / (rafters - 1)):
            y.add("stick", side * (4.5 * c - 0.4 * s), v, peak - 4.5 * s - 0.4 * c, 90 - side * SLOPE, 0, 0)
    # 박공
    for side in (-1, 1):
        y.add("brick", 0, side * (length / 2 - 0.3), beam + 0.9)
        y.add("timber_m", 0, side * (length / 2 - 0.3), beam + 2.4)
    tile_roof(y, length + 5.0, half, eave, 3, 2)


def persimmon_tree(y):
    for a in (90, 210, 330):
        x, v = polar(a, 0.95)
        y.add("log_brown", x, v, BASE + 4.0)
    for a in range(0, 360, 60):
        x, v = polar(a, 2.6)
        y.add("stick", x, v, BASE + 9.2, 50, a, 0)
    leaves = []
    for i in range(42):
        up = 1 - 1.62 * (i + 0.5) / 42
        flat = math.sqrt(1 - up * up)
        a = i * 137.508
        leaves.append((a, up))
        x, v = polar(a, 6.0 * flat)
        y.add("ball_green", x, v, BASE + 14.2 + 4.4 * up, 0, a, 0)
    for i, (a, up) in enumerate(leaves):
        if i % 2 and i > 2:
            flat = math.sqrt(1 - up * up)
            x, v = polar(a + 8, 7.4 * flat)
            y.add("persimmon", x, v, BASE + 14.6 + 5.9 * up, 0, a, 0)


def gate(g):
    """기와를 얹은 대문"""
    for side in (-1, 1):
        g.add("log_brown", 0, side * 4.3, BASE + 4.0)
        g.add("timber_m", 0, side * 2.5, BASE + 8.6, 0, 90, 0)
    g.add("door_l", 1.6, -4.0, BASE + 4.0, 90, 75, 0)
    g.add("door_r", 1.6, 4.0, BASE + 4.0, 90, -75, 0)
    s, c = math.sin(math.radians(30)), math.cos(math.radians(30))
    for side in (-1, 1):
        for v in spread(3, 3.6):
            g.add("tile_f", side * 2.0, v, BASE + 9.9, -side * 28, 0, 0)
        for v in spread(4, 3.6):
            g.add("tile_m", side * 2.3, v, BASE + 10.5, -side * 28, 0, 0)
    for v in spread(3, 4.2):
        g.add("tile_m", 0, v, BASE + 12.1, 0, 90, 0)


def hanok():
    y = Yard()
    wing(y.at(12.8, 2.6), ("door", "open", "door", "door"), ("wall", "door", "wall", "wall"), 18)
    wing(y.at(-6.0, -22.5, 0, -90), ("wall", "door"), ("wall", "wall"), 10)
    persimmon_tree(y.at(-13.0, 18.5))

    # 장독대. 뚜껑은 장독 위에
    d = y.at(6.0, 28.3)
    for x in spread(6, 3.1):
        for v in spread(3, 3.1):
            d.add("paver_s", x, v, BASE + 0.5)
    spots = [(6.0 + x, 28.3 + v) for x in spread(4, 4.5) for v in spread(2, 4.5)] + [(10.5, -22.6), (14.9, -21.6), (13.4, -26.0)]
    for x, v in spots:
        z = BASE + (1.0 if v > 0 else 0.0)
        y.add("jar", x, v, z + 2.5)
        y.add("jar_lid", x, v, z + 5.0 + 0.5)

    # 돌담. 앞은 대문 자리를 비움
    for low, high in ((92, 170), (190, 262)):
        n = round(math.radians(high - low) * 34.6 / 3.08)
        for i in range(n):
            a = low + (high - low) * (i + 0.5) / n
            for level in range(2):
                y.add("cube", *polar(a, 34.6), BASE + 1.5 + 3.0 * level, 0, a + (3 if (i + level) % 2 else -3), 0)
        n = round(math.radians(high - low) * 34.6 / 4.7)
        for i in range(n):
            a = low + (high - low) * (i + 0.5) / n
            y.add("tile_f", *polar(a, 34.6), BASE + 6.55, 0, a + 90, 180)
            y.add("tile_m", *polar(a, 34.6), BASE + 7.55, 0, a + 90, 0)

    gate(y.at(-34.2, 0.0))

    # 디딤돌과 댓돌
    for i, (x, v) in enumerate(((-28.0, 0.4), (-22.4, -0.5), (-16.8, 0.6), (-11.2, 0.0), (-5.6, 0.8), (-12.0, -7.2), (-7.0, -10.6), (-10.0, 6.4), (-9.6, 12.2))):
        y.add("disc", x, v, BASE + 0.45, 0, 40 * i, 0)
    for v in spread(5, 5.1):
        y.add("paver_m", 1.6, 3.0 + v, BASE + 0.5)
    for v in spread(3, 5.1):
        y.add("paver_m", -6.0 + v, -11.5, BASE + 0.5)
    return y


def finish(y):
    """마당 살림. 두세 개씩 묶고 가운데 마당은 비움"""
    # 텃밭과 뒤꼍의 나무
    for i, a in enumerate((-79, -47, -40, -33, -26, -19)):
        x, v = polar(a, 33.0)
        y.add("barrel_brown", x, v, BASE + 1.5)
        y.add("cone_green", x, v, BASE + 5.5, 0, 30 * i, 0)
    # 장작
    for r, count in enumerate((7, 6, 5, 4)):
        for v in spread(count, 1.3):
            y.add("timber_m", 24.2, -9.0 + v, BASE + 0.6 + 1.2 * r)
    for r, count in enumerate((5, 4, 3, 2, 1)):
        for v in spread(count, 1.3):
            y.add("timber_m", 3.4, -32.4 + v, BASE + 0.6 + 1.2 * r)
    for level in range(4):
        for d in (-1.1, 1.1):
            y.add("plank", 33.4 + d, -2.4, BASE + 0.35 + 0.7 * level, 0, 90, 0)
    for a in (-74, -84):
        y.add("barrel_brown", *polar(a, 32.6), BASE + 1.5)
    y.add("barrel_brown", 28.8, 15.6, BASE + 1.5)
    for x, v in ((-3.4, 15.6), (-1.6, 21.4)):
        y.add("disc", x, v, BASE + 0.45)
    # 곡식 자루와 광주리
    for i in range(3):
        y.add("sack", -12.6, -12.8, BASE + 1.2 + 2.3 * i, 0, 8 * i, 0)
        y.add("sack", -8.2, -12.6, BASE + 1.2 + 2.3 * i, 0, 90 - 6 * i, 0)
    # 고치고 남은 기와 더미
    for i in range(6):
        y.add("tile_f", 24.4, 1.4, BASE + 0.55 + 0.45 * i)
        y.add("tile_f", 24.4, 5.4, BASE + 0.55 + 0.45 * i)
    for r, count in enumerate((4, 3, 2)):
        for v in spread(count, 2.0):
            y.add("tile_m", 24.4, 11.6 + v, BASE + 0.55 + 0.9 * r)
    # 밭고랑과 디딤돌 가장자리
    for i in range(4):
        for v in spread(4, 3.1):
            y.add("ball_green" if i % 2 else "bush", -26.4 + 3.2 * i, -9.2 + v, BASE + 1.45)
    for x, v, yaw in ((-24.0, 10.4, 20), (-25.0, 15.4, 35), (-28.8, 5.8, 80), (-29.0, -6.2, 100)):
        y.add("crate", x, v, BASE + 1.1, 0, yaw, 0)
        for d in (-1.2, 1.2):
            c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
            y.add("persimmon", x + c * d * 0.95, v + s * d * 0.95, BASE + 1.5 + 0.35, 0, 50 * d, 0)
    # 뒤꼍 낮은 흙담과 굴뚝
    for i in range(5):
        a = 21 + 8.4 * i
        y.add("plaster_m", *polar(a, 35.6), BASE + 2.0, 0, a + 90, 0)
        y.add("tile_f", *polar(a, 35.6), BASE + 4.55, 0, a + 90, 180)
        y.add("tile_m", *polar(a, 35.6), BASE + 5.55, 0, a + 90, 0)
    for level in range(4):
        for d in (-1.0, 1.0):
            y.add("plaster_m", 22.6 + (d if level % 2 else 0), 18.6 + (0 if level % 2 else d), BASE + 2.0 + 4.0 * level, 0, 90 * (level % 2), 0)
    for d in (-1.0, 1.0):
        y.add("tile_m", 22.6, 18.6 + d, BASE + 16.55)
    # 마당과 풀밭 사이의 납작돌
    for i in range(15):
        a = -72 + 6.2 * i
        y.add("paver_s", *polar(a, 29.9), BASE + 0.5, 0, a, 0)
    # 안채 앞 납작돌 두 줄
    for v in spread(11, 3.15):
        y.add("paver_s", -2.4, 5.6 + v, BASE + 0.5)
    # 콩 덩굴 지지대
    for x, v in ((-28.0, -14.0), (-21.2, -18.6)):
        for a in range(45, 360, 90):
            c, d = polar(a, 1.6)
            y.add("stick", x + c, v + d, BASE + 4.0)
    # 화분과 꽃
    beds = [(118, 30.6), (124, 30.4), (121, 27.6), (161, 30.8), (167, 30.8), (200, 31.0), (222, 31.0), (228, 31.2), (3, 34.0), (10, 34.0), (-12, 34.0), (26, 31.0), (250, 31.4), (236, 31.2)]
    for i, (a, r) in enumerate(beds):
        x, v = polar(a, r)
        if i % 2:
            y.add("pot", x, v, BASE + 1.3)
            y.add("bush", x, v, BASE + 3.95, 0, 40 * i, 0)
        else:
            y.add("bush", x, v, BASE + 1.4, 0, 40 * i, 0)
    return y


def layout():
    return finish(hanok()).parts


if __name__ == "__main__":
    p = layout()
    print({k: len(v) for k, v in p.items()})
    print(len(p), sum(map(len, p.values())))
