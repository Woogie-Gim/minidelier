"""집 받침과 지형. 부품이 놓이는 윗면은 높이 0.6"""
import math

import cliff_layout
import mdl_parts as mp


def disc(s, radius, material, top=0.6, sides=96, edge=0.6):
    s.lathe([(0, 0), (radius, 0), (radius + edge, 0.12), (radius + edge, top - 0.24), (radius + edge * 0.7, top - 0.06), (radius + edge * 0.2, top), (0, top)], material, sides)


def slab(s, points, low, high, side, top):
    """위에서 본 모양대로 세운 기둥꼴. 점의 방향은 상관없음"""
    n = len(points)
    # y를 뒤집어 놓으므로 그 상태에서 반시계 방향으로 맞춤
    if sum(points[i - 1][0] * -points[i][1] + points[i][0] * points[i - 1][1] for i in range(n)) < 0:
        points = points[::-1]
    down = [s.bm.verts.new((x, -y, low)) for x, y in points]
    up = [s.bm.verts.new((x, -y, high)) for x, y in points]
    for i in range(n):
        k = (i + 1) % n
        s.bm.faces.new((down[i], down[k], up[k], up[i]))
    s.bm.faces.new(up)
    s._finish(down + up, side, False)
    s.paint(top, lambda m: abs(m.z - high) < 0.01)


def water(s, c):
    """떨어지는 물. 세로로 흐르는 흰 결이 있는 굽은 면"""
    low, high = c.FALL
    wide, tall = 44, 26
    rows = []
    for k in range(tall + 1):
        t = k / tall
        row = []
        for i in range(wide + 1):
            u = i / wide
            wave = 0.42 * math.sin(u * 31 + 1.3 * math.sin(t * 5)) + 0.22 * math.sin(u * 67 + t * 4)
            # 위는 물길로 이어지고 아래로 갈수록 앞으로 나옴
            x = c.FALL_X + 1.2 * (1 - min(1, t * 9)) - 1.9 * t ** 0.6 - wave * min(1, t * 4)
            y = low + (high - low) * u + 0.5 * math.sin(t * 6 + u * 9) * t * (1 - u) * u * 4
            z = 0.6 + (c.TOP + 0.2) * (1 - t)
            row.append(s.bm.verts.new((x, -y, z)))
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for i in range(wide):
            s.bm.faces.new((a[i], b[i], b[i + 1], a[i + 1]))
    s._finish([v for row in rows for v in row], "Clay_sky")
    white = "Clay_white"
    if white not in s.slots:
        s.slots.append(white)
    index = s.slots.index(white)
    rng = s.random
    streak = [rng.random() for _ in range(wide)]
    start = [rng.random() * 0.7 for _ in range(wide)]
    for k in range(tall):
        for i in range(wide):
            t = k / tall
            if streak[i] < 0.26 and start[i] < t < start[i] + 0.4 or t > 0.93 or t < 0.05 and i % 3:
                face = s.bm.faces.get((rows[k][i], rows[k + 1][i], rows[k + 1][i + 1], rows[k][i + 1]))
                face.material_index = index
    # 아래의 물보라와 둥근 물결
    for i in range(15):
        y = low + (high - low) * (i + 0.5) / 15
        size = rng.uniform(1.3, 2.4)
        s.pillow((size, size, size * 0.7), white, 2.2, 10, 6, (c.FALL_X - 2.3 - rng.uniform(0, 1.4), -y, 0.85))
    for r in (8.0,):
        for k in range(12):
            a = math.radians(108 + 13 * k)
            s.box((0.22, r * 0.12, 0.08), (c.FALL_X + 1 + r * math.cos(a) * 1.1, -(low + high) / 2 + r * math.sin(a) * 0.72, 0.76), "Clay_sky", 0.05, 1, (0, 0, math.degrees(a)))


def finish(s, name):
    """크기를 바꾸지 않고 메시로 만듦"""
    size = [max(v.co[i] for v in s.bm.verts) - min(v.co[i] for v in s.bm.verts) for i in range(3)]
    middle = [(max(v.co[i] for v in s.bm.verts) + min(v.co[i] for v in s.bm.verts)) / 2 for i in range(3)]
    mesh = s.build(name, size)
    mesh.transform(__import__("mathutils").Matrix.Translation(middle))
    return mesh


def make_water(yaw=0.0):
    """폭포만. 게임에서는 흐르는 재질을 입힘"""
    s = mp.Shape(42)
    water(s, cliff_layout)
    return turned(finish(s, "SM_water_cliff"), yaw)


def turned(mesh, yaw):
    """언리얼의 yaw만큼 돌림"""
    mesh.transform(__import__("mathutils").Matrix.Rotation(math.radians(-yaw), 4, "Z"))
    return mesh


def make(house, radius, yaw=0.0, with_water=True):
    s = mp.Shape(41)
    if house == "hanok":
        # 풀밭 둘레 안에 다진 흙마당
        disc(s, radius, "Plant_leaf")
        s.lathe([(0, 0.63), (31.6, 0.63), (32.2, 0.5)], "Stone_cream", 96)
    elif house == "lighthouse":
        # 바다 위의 풀섬. 물가는 모래
        disc(s, radius, "Glass_teal")
        s.lathe([(0, 0.62), (32.2, 0.62), (33.4, 0.5)], "Stone_cream", 96)
        s.lathe([(0, 0.66), (27.6, 0.66), (28.2, 0.55)], "Plant_leaf", 96)
    elif house == "cliff":
        # 두 단으로 된 절벽 속과 폭포. 겉은 부품인 바위로 덮임
        disc(s, radius, "Plant_leaf")
        c = cliff_layout
        slab(s, c.MIDDLE, 0.3, 0.6 + c.MID, "Stone_stone", "Plant_leaf")
        slab(s, c.SUMMIT, 0.3, 0.6 + c.TOP, "Stone_stone", "Plant_leaf")
        slab(s, c.POOL, 0.3, 0.72, "Glass_teal", "Glass_teal")
        slab(s, c.STREAM, 0.6 + c.TOP - 0.2, 0.6 + c.TOP + 0.12, "Glass_teal", "Glass_teal")
        if with_water:
            water(s, c)
    else:
        disc(s, radius, "Plant_leaf")
    return turned(finish(s, "SM_base_" + house), yaw)
