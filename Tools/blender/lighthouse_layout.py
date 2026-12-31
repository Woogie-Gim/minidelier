"""바닷가 등대. 부품 1,300개, 32종. 항해 표지판 두 종은 뒷면 그림만 다름"""
import math
import random

from layout_kit import BASE, Yard, polar, spread

RADIUS = 44.0
TOTAL = 1300
COURSE = 2.6


def ring(y, kind, count, radius, z, start=0.0, turn=90.0, skip=()):
    for i in range(count):
        if i not in skip:
            a = start + 360 * i / count
            y.add(kind, *polar(a, radius), z, 0, a + turn, 0)


def tower(y):
    # 돌 기단 두 단
    for level in range(2):
        ring(y, "brick", 14, 11.1 - 0.6 * level, BASE + 0.9 + 1.8 * level, 180 + 12.8 * level, skip=(0, 13) if level else ())
    # 흰 띠와 빨간 띠를 세 단씩
    for level in range(13):
        z = BASE + COURSE * (level + 0.5)
        kind = "tower_red" if level % 6 in (3, 4, 5) else "tower_white"
        ring(y, kind, 12, 8.4, z, 180 + 15 * (level % 2 if level > 1 else 0), -90, (0,) if level < 2 else ())
    for d in (-1.03, 1.03):
        y.add("shutter", -9.2, d, BASE + 2.6, 90, 0, 0)
    y.add("timber_m", -10.3, 0, BASE + 5.8, 0, 90, 0)
    for a, z in ((180, 14.3), (118, 9.1), (240, 9.1), (180, 27.3), (118, 24.7), (62, 16.9), (240, 22.1)):
        y.add("window_m", *polar(a, 9.75), BASE + z, 0, a + 90, 0)
    # 탑 안의 나선 계단
    for i in range(44):
        y.add("timber_m", *polar(27 * i, 3.6), BASE + 2.4 + 0.68 * i, 0, 27 * i, 0)
    for level in range(4):
        y.add("log_cream", 0, 0, BASE + 4.0 + 8.0 * level)
    # 전망대
    deck = BASE + COURSE * 13
    for i in range(28):
        a = 360 * i / 28
        y.add("plank", *polar(a, 8.4), deck + 0.4 + 0.12 * (i % 2), 0, a, 0)
    deck += 0.9
    ring(y, "rail", 14, 11.6, deck + 1.3)
    # 등실. 창 두 단과 기둥
    ring(y, "window_m", 6, 4.9, deck + 2.0, 180)
    ring(y, "window_m", 6, 4.9, deck + 6.0, 180)
    ring(y, "stick", 6, 5.7, deck + 4.0, 210)
    y.add("cube_white", 0, 0, deck + 1.5)
    for a in range(0, 360, 90):
        y.add("lamp", *polar(a + 45, 2.0), deck + 1.5)
    for z in (4.5, 7.5):
        y.add("lamp", 0, 0, deck + z)
    # 빨간 지붕
    top = deck + 8.0
    for i in range(18):
        a = 360 * i / 18
        y.add("plank_red", *polar(a, 3.75), top + 2.7 + 0.12 * (i % 2), -34, a, 0)
    y.add("lamp", 0, 0, top + 6.6)


def cottage(y):
    """등대지기의 집. 안쪽 크기 16 x 9"""
    fx, fy = 5.0, 9.0
    for level in range(2):
        z = BASE + 2.0 + 4.0 * level
        for v in (-4.0, 4.0):
            y.add("plaster_l", fx, v, z, 0, 90, 0)
        for side in (-1, 1):
            y.add("plaster_l", 0, side * fy, z)
        if level:
            for v in (-4.0, 4.0):
                y.add("plaster_l", -fx, v, z, 0, 90, 0)
    for d in (-1.03, 1.03):
        y.add("shutter", -fx - 0.3, 3.2 + d, BASE + 2.5, 90, 0, 0)
    y.add("window_m", -fx, -2.0, BASE + 2.0, 0, 90, 0)
    y.add("window_m", -fx - 1.2, -4.0, BASE + 5.8, 0, 90, 0)
    y.add("window_m", 0, fy + 1.2, BASE + 4.2)
    for side in (-1, 1):
        for x in (-fx, fx):
            y.add("log_cream", x, side * fy, BASE + 4.0)
        y.add("brick_red", 0, side * fy, BASE + 8.9)
        y.add("timber_m", 0, side * fy, BASE + 10.4)
    eave, half = BASE + 7.6, 6.4
    s, c = math.sin(math.radians(40)), math.cos(math.radians(40))
    top = eave + half * s / c
    for side in (-1, 1):
        for r in range(3):
            away = half / c - 2.4 - 2.55 * r
            lift = 0.55 + 0.12 * r
            for v in spread(6, 3.5):
                y.add("rooftile", side * (away * c + lift * s), v, top - away * s + lift * c, -side * 36, 0, 0)
    for v in spread(5, 4.4):
        y.add("rooftile", 0, v, top + 1.0, 0, 90, 0)
    for level in range(8):
        for d in (-1.3, 1.3):
            y.add("brick_red", 7.6 + (d if level % 2 else 0), 3.0 + (0 if level % 2 else d), BASE + 0.9 + 1.8 * level, 0, 90 * (level % 2), 0)


def pier(y):
    """바다로 나간 나무 다리. -x로 뻗음"""
    for x in (-1.0, -9.0, -17.0):
        for side in (-1, 1):
            y.add("log_brown", x, side * 3.6, BASE + 4.0)
    for side in (-1, 1):
        for x in (-5.0, -13.0):
            y.add("timber_l", x, side * 2.4, BASE + 0.6)
        y.add("timber_m", -19.4, side * 2.4, BASE + 0.6)
    for i in range(11):
        y.add("plank_blue" if i % 4 == 3 else "plank", -0.6 - 2.05 * i, 0, BASE + 1.55, 0, 90, 0)


def boat(y):
    """작은 돛단배. x가 뱃머리"""
    for v in (-1.0, 1.0):
        y.add("plank_blue", 0, v, BASE + 0.35)
    for side in (-1, 1):
        for level in range(2):
            y.add("plank_blue", 0, side * (2.2 + 0.35 * level), BASE + 1.5 + 1.7 * level, 0, 0, side * -78)
        y.add("plank_blue", 5.6, side * 1.15, BASE + 1.9, 0, side * -52, 90)
    y.add("timber_m", -4.0, 0, BASE + 2.6, 0, 90, 0)
    y.add("timber_m", 1.4, 0, BASE + 3.9, 0, 90, 0)
    y.add("log_cream", 0, 0, BASE + 0.7 + 4.0)
    y.add("buoy", -2.4, 0, BASE + 1.2)


def add_sign(y, *slot):
    """두 표지판을 번갈아. 어느 쪽인지는 뒷면을 봐야 앎"""
    n = len(y.parts.get("plate_star", ())) + len(y.parts.get("plate_anchor", ()))
    y.add("plate_star" if random.Random(n).random() < 0.5 else "plate_anchor", *slot)


def shed(y):
    """항해 표지판으로 벽과 지붕을 두른 배 창고. 앞이 트임"""
    def sign(*slot):
        add_sign(y, *slot)

    for level in range(3):
        z = BASE + 1.7 + 3.4 * level
        for v in spread(3, 5.0):
            sign(5.4, v, z, 0, 90, 90)
        for side in (-1, 1):
            for x in spread(2, 5.0):
                sign(x, side * 7.6, z, 0, 0, 90)
    for x in (-5.3, 5.0):
        for side in (-1, 1):
            y.add("timber_l", x, side * 7.0, BASE + 4.0, 90, 0, 0)
    for x in (-5.3, 0.0, 5.0):
        for v in (-4.0, 4.0):
            y.add("timber_l", x, v, BASE + 10.8, 0, 90, 0)
    for i in range(4):
        for v in spread(4, 4.6):
            sign(-5.6 + 3.5 * i, v, BASE + 11.9 + 0.3 * (i % 2), 0, 90, 0)


def lighthouse():
    y = Yard()
    tower(y.at(8.0, -7.0))
    cottage(y.at(4.0, 17.5, 0, 0))
    pier(y.at(-18.0, 2.6))
    boat(y.at(-32.0, 13.5, 0, 200))
    shed(y.at(-13.0, -18.5, 0, 20))
    return y


def finish(y):
    rng = random.Random(5)
    t = y.at(8.0, -7.0)

    def try_add(kind, x, v, radius, z, yaw=0.0, top=60.0, base=0.0):
        """빈자리면 놓음"""
        if y.room(x, v, radius, BASE + base, top):
            y.add(kind, x, v, BASE + z, 0, yaw, 0)
            return True
        return False

    def sea(a, half):
        """선착장 쪽 바다인지"""
        return abs((a - 172 + 180) % 360 - 180) < half

    # 헌 표지판 더미와 앞쪽 산책로
    for x, v in ((-1.6, -13.4), (-1.0, -17.6), (17.6, -20.4), (17.6, -16.4)):
        for level in range(10):
            add_sign(y, x, v, BASE + 0.35 + 0.7 * level, 0, 4 * (level % 3), 0)
    for radius, count in ((26.0, 9), (22.4, 6)):
        for i in range(count):
            a = 99 + (11.4 if radius > 24 else 13.2) * i
            if a < 152:
                add_sign(y, *polar(a, radius), BASE + 0.4, 0, a + 90, 0)

    # 섬을 두르는 돌벽. 뒤쪽은 두 단 더 높음
    for level in range(6):
        for i in range(36):
            a = 10 * i + 5 * (level % 2)
            if not sea(a, 21) and (level < 2 or a < 96 or a > 262) and (level < 4 or a < 76 or a > 282):
                y.add("brick", *polar(a, 29.6), BASE + 0.9 + 1.8 * level, 0, a + 90, 0)
    for i in range(36):
        a = 10 * i + 2.5
        if not sea(a, 21):
            z = 10.8 if a < 74 or a > 284 else 7.2 if a < 94 or a > 264 else 3.6
            y.add("cube_white" if i % 3 == 0 else "paver_s", *polar(a, 29.6), BASE + z + (1.5 if i % 3 == 0 else 0.5), 0, a, 0)

    # 선착장에서 등대와 집으로 가는 길
    for i in range(3):
        for v in (-2.6, 2.6):
            y.add("paver_m", -14.6 + 5.2 * i, 1.4 + v, BASE + 0.5)
    for i, (x, v) in enumerate(((-7.2, 9.4), (-7.0, 14.8), (-7.6, 20.2))):
        y.add("disc", x, v, BASE + 0.45, 0, 40 * i, 0)

    # 선착장과 창고 앞 살림
    for i in range(8):
        y.add("buoy", -18.6, -3.4, BASE + 0.45 + 0.9 * i)
    for x, v in ((-14.0, 10.2), (-19.0, 12.6), (-22.4, -7.4)):
        for level in range(2):
            y.add("crate", x, v, BASE + 1.1 + 2.2 * level, 0, 84 + 8 * level, 0)
        y.add("buoy", x, v, BASE + 4.85)
    for x, v in ((-10.4, 10.2), (-15.6, 14.4), (-22.4, 9.6), (-24.0, -4.0), (-8.4, -10.6), (-3.6, -16.2), (-2.2, -19.4), (-18.4, 16.8), (-21.6, 16.0)):
        if try_add("barrel_brown", x, v, 1.2, 1.5) and x > -20:
            y.add("barrel_brown", x, v, BASE + 4.5)
    for i in range(3):
        for level in range(3 - i):
            y.add("sack", -0.6 + 3.6 * i, -23.0 - 0.6 * i, BASE + 1.2 + 2.3 * level, 0, 90, 0)
    # 통나무 더미
    for r, count in enumerate((5, 4, 3, 2, 1)):
        for v in spread(count, 1.65):
            y.add("log_brown", 23.4, -8.6 + v, BASE + 0.8 + 1.5 * r, 90, 0, 0)

    # 집 둘레의 화분
    for x, v in ((-2.8, 12.2), (-2.8, 24.6), (13.8, 13.0), (13.8, 16.2), (17.0, 14.6)):
        if try_add("pot", x, v, 1.4, 1.3):
            y.add("bush", x, v, BASE + 3.95, 0, 40 * v, 0)

    # 빨간 벽돌로 두른 텃밭
    b = y.at(20.4, 9.0, 0, 62)
    for side in (-1, 1):
        for d in (-2.6, 2.6):
            b.add("brick_red", d, side * 4.4, BASE + 0.9)
        for d in (-1.6, 1.6):
            b.add("brick_red", side * 6.5, d * 1.5, BASE + 0.9, 0, 90, 0)
    for i in range(3):
        for k in range(2):
            b.add("ball_red" if (i + k) % 2 else "bush", -3.0 + 3.0 * i, -1.5 + 3.0 * k, BASE + (1.5 if (i + k) % 2 else 1.4))

    # 벽을 따라 두세 포기씩 묶은 꽃
    for a, count in ((-58, 3), (-34, 3), (4, 3), (62, 3), (84, 3), (108, 3), (130, 2), (-84, 2), (-108, 3), (226, 3), (206, 2)):
        for i in range(count):
            x, v = polar(a + 6.9 * i, 26.0)
            try_add("ball_red" if i == 1 and count == 3 else "bush", x, v, 1.2, 1.5 if i == 1 and count == 3 else 1.4, 70 * i)

    # 등대 앞은 돌마당. 뒤쪽과 집 옆은 잔디로 남김
    for radius, count in ((14.6, 29), (17.8, 35), (21.0, 41), (24.2, 47)):
        for i in range(count):
            a = 360 * i / count
            x, v = 8.0 + polar(a, radius)[0], -7.0 + polar(a, radius)[1]
            if math.hypot(x, v) < 26.4 and (radius < 15 or 100 < a < 290):
                try_add("paver_s", x, v, 1.35, 0.5, a, BASE + 3.0)

    # 돌벽 위 난간
    for i in range(36):
        a = 10 * i + 7.5
        if not sea(a, 24) and 96 < a < 262:
            y.add("rail", *polar(a, 28.7), BASE + 4.6 + 1.3, 0, a + 90, 0)
    # 집 안 돌바닥과 창고 안의 배
    for v in spread(5, 3.1):
        for x in spread(2, 3.1):
            y.add("paver_s", 4.0 + x, 17.5 + v, BASE + 0.5)
    inside = y.at(-13.0, -18.5, 0, 20)
    for v in spread(6, 2.05):
        inside.add("plank_blue", -0.6, v, BASE + 0.35)
    for level in range(4):
        inside.add("buoy", 2.8, -4.6, BASE + 1.15 + 0.9 * level)
        inside.add("buoy", 2.8, 4.6, BASE + 1.15 + 0.9 * level)
    for v in spread(3, 2.6):
        for level in range(2):
            inside.add("barrel_brown", 2.8, v * 0.95, BASE + 2.2 + 3.0 * level)

    # 방파제. 하얀 덩이 끝에 작은 등
    for side, start in ((-1, 209.0), (1, 135.0)):
        for i in range(8):
            a = start + side * 4.6 * i
            for level in range(3 if i < 2 else 2):
                y.add("cube_white", *polar(a, 40.4), BASE + 1.5 + 3.0 * level, 0, a, 0)
        y.add("lamp", *polar(start, 40.4), BASE + 10.5)
        y.add("lamp", *polar(start + side * 4.6 * 4, 40.4), BASE + 7.5)

    # 창고 뒤와 등대 뒤에 쌓아 둔 널빤지와 각목
    for level in range(8):
        for d in (-1.05, 1.05):
            y.add("plank", 10.0, -24.4 + d, BASE + 0.35 + 0.7 * level)
    for level in range(4):
        for d in spread(4 - level, 1.35):
            y.add("timber_l", 21.6, -3.2 + d, BASE + 0.6 + 1.2 * level)
    # 낮은 돌벽 위에 두 개씩 놓은 화분
    for i in (10, 11, 13, 14, 22, 23, 25):
        x, v = polar(10 * i + 2.5, 29.6)
        y.add("pot", x, v, BASE + 4.6 + 1.3)
        y.add("bush", x, v, BASE + 4.6 + 3.95, 0, 40 * i, 0)
    # 부두 끝의 가로 다리
    p = y.at(-18.0, 2.6)
    for i in range(6):
        p.add("plank", -21.2, 9.0 - 2.05 * i, BASE + 2.4)
    for v in (-2.6, 9.4):
        p.add("log_brown", -24.4, v, BASE + 4.0)
        p.add("lamp", -24.4, v, BASE + 9.5)
    for x, v in ((-21.0, 7.2), (-19.0, 4.8), (-21.6, 4.4)):
        p.add("barrel_brown", x, v, BASE + 2.75 + 1.5)
    # 방파제 난간
    for side, start in ((-1, 209.0), (1, 135.0)):
        for i in range(4):
            y.add("rail", *polar(start + side * (4.6 * i * 1.4 + 11.0), 41.4), BASE + 6.0 + 1.3, 0, start + side * (4.6 * i * 1.4 + 11.0) + 90, 0)
    # 잔디에 두 포기씩
    pairs = 0
    for x, v in ((18.4, 2.0), (15.4, 4.4), (-12.6, 15.6), (-11.0, 19.0), (-13.6, 20.6), (-3.8, 25.2), (24.0, -1.0), (24.0, 2.4), (-9.2, 24.0), (-16.0, -7.6), (-13.0, -7.6), (22.0, 16.4), (9.6, 26.0), (6.4, 26.6)):
        pairs += try_add("ball_red" if pairs % 3 == 1 else "bush", x, v, 1.2, 1.5 if pairs % 3 == 1 else 1.4, 50 * v)

    # 작은 배 두 척
    boat(y.at(-33.6, 13.0, 0, 196))
    boat(y.at(-33.6, -8.4, 0, 172))

    # 물가를 두르는 바위. 안쪽부터 1300개가 될 때까지
    spots = []
    for level, radius, count in ((0, 34.0, 42), (0, 38.0, 47), (1, 35.8, 44), (2, 34.6, 42), (1, 39.0, 48), (2, 37.6, 46), (3, 35.4, 44), (0, 41.4, 52), (3, 38.6, 46), (1, 42.2, 52), (4, 36.8, 45)):
        for i in range(count):
            a = 360 * i / count + 3.7 * level
            if (level > 2 or level == 2 and radius > 35) and not (a < 100 or a > 262):
                continue
            spots.append((a, radius, level))
    for a, radius, level in spots:
        if y.total() >= TOTAL:
            break
        x, v = polar(a, radius + rng.uniform(-0.3, 0.3))
        if not sea(a, 40 if radius < 37 else 48):
            y.add("rock", x, v, BASE + 1.6 + 2.5 * level, 0, rng.uniform(0, 360), 0)
    return y


def layout():
    return finish(lighthouse()).parts


if __name__ == "__main__":
    p = layout()
    print(len(p), sum(map(len, p.values())), {k: len(v) for k, v in p.items()})
