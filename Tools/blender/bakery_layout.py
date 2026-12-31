"""골목 빵집 견본 배치. 값은 언리얼 기준 [x, y, z, pitch, yaw, roll]. 앞은 -x"""
import math

BASE = 0.6
# 게임 카메라에서 앞면과 옆면이 함께 보이게 집과 받침을 돌리는 각도
YAW = 35.0
FRONT, BACK, SIDE = -2.0, 14.0, 13.0
COURSE = 1.6


def fill(length, first=5.0):
    """5cm와 3cm 벽돌로 길이를 채운 (가운데, 길이) 목록"""
    best = max(((a, b) for a in range(12) for b in range(4) if a * 5 + b * 3 <= length + 0.01), key=lambda n: (n[0] * 5 + n[1] * 3, n[0]))
    sizes = [5.0] * best[0] + [3.0] * best[1]
    if first == 3.0:
        sizes.reverse()
    gap = (length - sum(sizes)) / max(len(sizes) - 1, 1)
    out, at = [], -length / 2
    for size in sizes:
        out.append((at + size / 2, size))
        at += size + gap
    return out


def edge(degrees, radius=27.0):
    """둘레 포석 바로 안쪽 자리"""
    return radius * math.cos(math.radians(degrees)), radius * math.sin(math.radians(degrees))


def bakery():
    p = {}

    def add(kind, *slot):
        p.setdefault(kind, []).append([*slot, *([0] * (6 - len(slot)))])

    def brick(size, *slot):
        add("brick_m" if size > 4 else "brick_s", *slot)

    def bread(x, y, z, long, yaw):
        """상자 하나를 채운 빵"""
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        if long:
            spots = [(0, -0.95, 0.9, "loaf", 0), (0, 0.95, 0.9, "loaf", 0), (0, -0.95, 2.35, "loaf", 0), (0, 0.95, 2.35, "loaf", 0)]
        else:
            spots = [(-1.45, 0, 0.7, "bun", 0), (1.45, 0, 0.7, "bun", 0), (-1.45, 0, 2.5, "bun", 0), (1.45, 0, 2.5, "bun", 0)]
        for dx, dy, up, kind, turn in spots:
            add(kind, x + c * dx - s * dy, y + s * dx + c * dy, z + up, 0, yaw + turn, 0)

    # 1층 벽돌벽 8단. 앞은 진열창 2개와 문
    for level in range(8):
        z = BASE + COURSE * (level + 0.5)
        first = 5.0 if level % 2 else 3.0
        for y, size in fill(28.0, first):
            brick(size, BACK, y, z, 0, 90, 0)
        for side in (-1, 1):
            for x, size in fill(13.6, first):
                if not 2 <= level < 6:
                    brick(size, 6.0 + x, side * SIDE, z)
            for x in (-5.4, 5.4):
                if 2 <= level < 6:
                    brick(3.0, 6.0 + x, side * SIDE, z)
        if level < 2:
            for side in (-1, 1):
                for y, size in fill(11.0, first):
                    brick(size, FRONT, side * (8.5 + y), z, 0, 90, 0)
        elif level < 6:
            for side in (-1, 1):
                brick(3.0, FRONT, side * 12.5, z, 0, 90, 0)
        else:
            for y, size in fill(28.0, first):
                brick(size, FRONT, y, z, 0, 90, 0)
    glass = BASE + 3.2 + 3.2
    for side in (-1, 1):
        add("window_l", FRONT - 0.6, side * 7.0, glass, 0, 90, 0)
        add("window_l", 6.0, side * (SIDE + 0.5), glass)

    # 문. 덧문 4장과 기둥
    for side in (-1, 1):
        for level in range(2):
            add("shutter", FRONT - 0.4, side * 1.02, BASE + 2.5 + 5.0 * level, 90, 0, 0)
            add("timber_m", FRONT - 1.0, side * 2.55, BASE + 2.5 + 5.0 * level, 90, 0, 0)

    # 층 사이 나무띠
    def band(z):
        for x in (FRONT - 0.7, BACK + 0.7):
            for y, kind in ((-10.2, "timber_l"), (-3.6, "timber_m"), (3.0, "timber_l"), (10.0, "timber_m")):
                add(kind, x, y, z, 0, 90, 0)
            add("timber_m", x, 12.0, z, 0, 90, 0)
        for side in (-1, 1):
            for x in (1.4, 10.0):
                add("timber_l", x, side * (SIDE + 1.0), z)

    floor = BASE + 12.8
    band(floor + 0.6)

    # 2층 회벽 2단
    up = floor + 1.2
    row = [(-11.5, 5), (-6.5, 5), (0, 8), (6.5, 5), (11.5, 5)]
    for x in (FRONT + 0.2, BACK - 0.2):
        for level in range(2):
            for y, size in row:
                if level == 1 and abs(y) == 6.5:
                    add("window_m", x + (-0.5 if x < 5 else 0.5), y, up + 5.2, 0, 90, 0)
                else:
                    add("plaster_l" if size == 8 else "plaster_m", x, y, up + 2.0 + 4.0 * level, 0, 90, 0)
    for side in (-1, 1):
        y = side * (SIDE - 0.2)
        add("plaster_l", 3.3, y, up + 2.0)
        add("plaster_m", 10.0, y, up + 2.0)
        add("plaster_l", 8.6, y, up + 6.0)
        add("window_m", 2.0, y + side * 0.4, up + 6.0)
        # 2층 앞 창의 덧문
        for d in (-3.6, 3.6):
            add("shutter", FRONT - 1.1, side * 6.5 + d, up + 5.2, 90, 0, 0)
        # 창 아래 화분 상자
        add("crate", FRONT - 2.7, side * 6.5, up + 1.2, 0, 90, 0)
        for d in (-1.3, 1.3):
            add("bush", FRONT - 2.7, side * 6.5 + d, up + 2.7, 0, 60 * d, 0)
    # 2층 모서리 기둥
    for x in (FRONT - 0.7, BACK + 0.7):
        for side in (-1, 1):
            add("timber_l", x, side * 13.6, up + 4.0, 90, 0, 0)

    # 박공과 지붕. 경사 45도
    eave = up + 8.0
    mid = (FRONT + BACK) / 2
    for side in (-1, 1):
        y = side * (SIDE - 0.2)
        add("plaster_l", mid, y, eave + 2.0)
        for d in (-1, 1):
            brick(3.0, mid + d * 5.55, y, eave + 0.8)
        brick(5.0, mid, y, eave + 4.8)
        brick(3.0, mid, y, eave + 6.4)
        for d in (-1, 1):
            add("timber_l", mid + d * 6.1, side * (SIDE + 1.0), eave + 2.4, -d * 45, 0, 0)
            add("timber_m", mid + d * 1.75, side * (SIDE + 1.0), eave + 6.9, -d * 45, 0, 0)
    ridge = eave + 9.6
    for d in (-1, 1):
        for r in range(4):
            # 많이 겹쳐 처마를 짧게. 위에서 볼 때 2층 창이 가려지지 않게 함
            away = 2.2 + 2.75 * r
            lift = 0.35 + 0.08 * r
            for i in range(9):
                add("rooftile", mid + d * (away - lift) * 0.7071 + d * lift * 1.4142, (i - 4) * 3.5, ridge - away * 0.7071, -d * 41, 0, 0)
    for i in range(7):
        add("rooftile", mid, (i - 3) * 4.55, ridge + 0.55, 0, 90, 0)

    # 굴뚝
    for level in range(7):
        z = eave + 3.4 + COURSE * level
        for s in (-1.25, 1.25):
            slot = (11.4 + s, 8.0, z, 0, 90, 0) if level % 2 else (11.4, 8.0 + s, z, 0, 0, 0)
            brick(5.0, *slot)

    # 가게 앞 줄무늬 차양
    for i in range(14):
        add("awning_red" if i % 2 else "awning_cream", FRONT - 3.5, (i - 6.5) * 2.03, floor - 2.0, 24, 0, 0)

    # 옆 골목의 빵 가판대
    sx, sy = -13.5, 19.0
    for dx in (-3.0, 3.0):
        for dy in (-4.2, 4.2):
            add("timber_l", sx + dx, sy + dy, BASE + 4.0, 90, 0, 0)
    for i in range(5):
        kind = "awning_cream" if i % 2 else "awning_red"
        add(kind, sx - 2.3, sy + (i - 2) * 2.03, BASE + 8.9, 22, 0, 0)
        add(kind, sx + 2.3, sy + (i - 2) * 2.03, BASE + 8.9, 22, 180, 0)
    for dy in (-2.6, 2.6):
        for level in range(2):
            add("crate", sx, sy + dy, BASE + 1.1 + 2.2 * level, 0, 90, 0)
        bread(sx, sy + dy, BASE + 4.4, dy < 0, 90)

    # 진열창 앞 빵 상자
    for side in (-1, 1):
        for k, y in enumerate((5.2, 9.2)):
            add("crate", FRONT - 3.6, side * y, BASE + 2.1, 0, 0, 0)
            add("paver_s", FRONT - 3.6, side * y, BASE + 0.5)
            bread(FRONT - 3.6, side * y, BASE + 2.3, k, 0)

    # 밀가루 자루. 오른쪽 벽 옆
    for r, count in enumerate((3, 2, 1)):
        for i in range(count):
            for d in (0, 1):
                add("sack", 8.5 + 5.2 * d - 2.6 * (r == 2), -(SIDE + 4.4) - 3.5 * (i + r * 0.5) , BASE + 1.2 + 2.0 * r, 0, 8 * (i - d), 0)

    # 앞길과 둘레 포석
    for i in range(4):
        for j in range(-2, 3):
            x, y = -10.8 - 5.3 * i, 5.3 * j
            if math.hypot(x, y) < 28.0 and not (j == 2 and i in (0, 1)):
                add("paver_m", x, y, BASE + 0.5, 0, 90 * ((i + j) % 4), 0)
    for i in range(58):
        a = math.tau * i / 58
        add("paver_s", 30.3 * math.cos(a), 30.3 * math.sin(a), BASE + 0.5, 0, math.degrees(a), 0)

    # 길 가장자리와 가판대 바닥
    for i in range(6):
        for side in (-1, 1):
            if side < 0 or i > 3:
                add("paver_s", -9.8 - 3.15 * i, side * 15.0 if i < 4 else side * 9.9, BASE + 0.5, 0, 90 * (i % 4), 0)
    for i in range(4):
        for j in range(5):
            if math.hypot(sx + (i - 1.5) * 3.2, sy + (j - 2) * 3.2) < 27.4:
                add("paver_s", sx + (i - 1.5) * 3.2, sy + (j - 2) * 3.2, BASE + 0.45, 0, 90 * ((i * 3 + j) % 4), 0)
    # 건물 뒤와 옆의 낮은 꽃밭
    for i in range(9):
        add("bush", BACK + 3.4, (i - 4) * 3.2, BASE + 1.4, 0, 47 * i, 0)

    # 왼쪽 앞의 벽돌 꽃밭
    fx, fy = -12.5, -21.0
    for level in range(2):
        z = BASE + COURSE * (level + 0.5)
        for side in (-1, 1):
            for d in (-2.55, 2.55):
                brick(5.0, fx + d, fy + side * 3.6, z)
            for d in (-1.55, 1.55):
                brick(3.0, fx + side * 4.4, fy + d, z, 0, 90, 0)
    for i in range(3):
        for d in (-1.4, 1.4):
            add("bush", fx + (i - 1) * 2.9, fy + d, BASE + 2.6, 0, 53 * i + 20 * d, 0)
    add("crate", -9.6, -10.9, BASE + 1.1 + 0.95, 0, 70, 0)
    bread(-9.6, -10.9, BASE + 2.25, False, 70)
    # 자루 더미로 가는 디딤돌과 뒤뜰 꽃
    for i in range(4):
        for d in (0.0, 3.3):
            add("paver_s", -5.5 + 3.3 * i, -(SIDE + 3.2) - d, BASE + 0.5, 0, 90 * (i % 4), 0)
    # 뒤 가장자리는 두세 포기씩 묶음
    for i, v in enumerate((-50, -36, -12, 6.8, 13.6)):
        add("bush", *edge(v), BASE + 1.4, 0, 47 * i, 0)

    # 집 뒤 화덕용 장작 두 더미와 뒷길
    for y, rows in ((-5.0, (6, 5, 4, 3)), (6.5, (4, 3, 2, 1))):
        for r, count in enumerate(rows):
            for i in range(count):
                add("timber_m", BACK + 7.6, y + (i - (count - 1) / 2) * 1.35, BASE + 0.6 + 1.2 * r)
    for i in range(4):
        add("paver_s", BACK + 12.0, (i - 1.5) * 3.2, BASE + 0.5, 0, 90 * (i % 4), 0)

    # 화분과 꽃
    spots = [(-7.6, 13.0), (-4.6, 2.9 + 0.9), (-4.6, -3.8)]
    spots += [edge(v) for v in (-152, -140, -43, -19, 0, 152)]
    # 오른쪽은 벽 앞과 가장자리에 화단처럼 묶고 사이는 잔디로 비움. 참이면 화분
    beds = [((-0.6, 16.6), True), ((2.5, 16.4), False), ((5.6, 16.6), False), ((3.9, 19.2), True)]
    beds += [((10.4, 16.4), False), ((13.5, 16.6), True), ((12.0, 19.2), False), ((8.9, 19.3), True)]
    for middle, inner in ((91, True), (63, False), (36, False)):
        beds += [(edge(middle - 6.8), True), (edge(middle), False), (edge(middle + 6.8), middle > 30)]
        if inner:
            beds.append((edge(middle + 3.4, 24.1), False))
    for i, ((x, y), potted) in enumerate(beds):
        if potted:
            spots.append((x, y))
        else:
            add("bush", x, y, BASE + 1.4, 0, 71 * i, 0)
    for x, y in spots:
        add("pot", x, y, BASE + 1.3)
        add("bush", x, y, BASE + 3.5, 0, x * 40, 0)
    return p


if __name__ == "__main__":
    parts = bakery()
    for kind, slots in parts.items():
        print(kind, len(slots))
    print(len(parts), sum(map(len, parts.values())))
