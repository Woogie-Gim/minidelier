"""빵집 밖의 부품 40종과 전체 60종 목록. 규칙은 mdl_parts와 같음

우물과 오두막 부품은 시험판 배치를 그대로 쓰도록 크기와 축을 유지함. 막대와 통나무는 긴 변이 z축
"""
import math
import random

import bmesh
from mathutils import Matrix, Vector, noise

from mdl_parts import BAKERY, Shape

TAU = math.tau


def turned(size, make):
    """x축이 긴 모양으로 만든 뒤 세움. 나뭇결이 긴 쪽을 따라감"""
    def build(name):
        mesh = make(name, (size[2], size[1], size[0]))
        mesh.transform(Matrix.Rotation(math.radians(-90), 4, "Y"))
        return mesh
    return build


def rod(shape, length, radius, material, at=(0, 0, 0), sides=10, bevel=0.1, end=None, axis="X"):
    """둥근 막대. 양 끝은 end 재질"""
    part = bmesh.new()
    rings = []
    for x, r in ((-length / 2, radius - bevel), (-length / 2 + bevel, radius), (0, radius), (length / 2 - bevel, radius), (length / 2, radius - bevel)):
        rings.append([part.verts.new((x, r * math.cos(TAU * i / sides), r * math.sin(TAU * i / sides))) for i in range(sides)])
    for a, b in zip(rings, rings[1:]):
        for i in range(sides):
            part.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
    part.faces.new(rings[0])
    part.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(part, faces=part.faces)
    spin = {"X": Matrix(), "Y": Matrix.Rotation(math.radians(90), 4, "Z"), "Z": Matrix.Rotation(math.radians(-90), 4, "Y")}[axis]
    bmesh.ops.transform(part, matrix=spin, verts=part.verts)
    shape._merge(part, material, at)
    if end:
        shape.paint(end, lambda c: abs(c.x - at[0]) > length / 2 - 0.02)


def stone_box(material, size, seed, bevel=0.22, wobble=0.07):
    def make(name):
        s = Shape(seed)
        s.box(size, material=material, bevel=bevel, segments=2, wobble=wobble, cuts=1)
        return s.build(name, size)
    return make


def plank(material, seed):
    def make(name):
        size = (8.0, 2.0, 0.7)
        s = Shape(seed)
        s.box(size, material=material, bevel=0.12, segments=2, wobble=0.04, cuts=3)
        # 양 끝의 못
        for x in (-3.4, 3.4):
            for y in (-0.5, 0.5):
                s.lathe([(0.17, 0.0), (0.15, 0.36), (0, 0.4)], "Metal_slate", 6, (x, y, 0))
        return s.build(name, size)
    return make


def log(material, end, seed):
    def make(name, size):
        s = Shape(seed)
        rod(s, 8.0, 0.8, material, sides=12, end=end)
        for v in s.bm.verts:
            if abs(v.co.x) < 3.9:
                n = 1 + 0.05 * noise.noise(Vector((v.co.x * 0.4, v.co.y * 2, v.co.z * 2 + seed)))
                v.co.y *= n
                v.co.z *= n
        return s.build(name, size)
    return turned((1.6, 1.6, 8.0), make)


def stick(name, size):
    s = Shape(21)
    rod(s, 8.0, 0.55, "Wood_brown", sides=10, end="Wood_tan")
    return s.build(name, size)


def stone_disc(name):
    size = (5.0, 5.0, 0.9)
    s = Shape(22)
    s.lathe([(0, 0), (2.35, 0), (2.5, 0.16), (2.5, 0.7), (2.3, 0.9), (0.9, 0.86), (0.66, 0.74), (0, 0.72)], "Stone_stone", 22)
    for v in s.bm.verts:
        r = math.hypot(v.co.x, v.co.y)
        if r > 1.5:
            k = 1 + 0.03 * math.sin(math.atan2(v.co.y, v.co.x) * 5 + 1)
            v.co.x *= k
            v.co.y *= k
    return s.build(name, size)


def hay_disc(name):
    size = (5.0, 5.0, 0.9)
    s = Shape(23)
    s.lathe([(0, 0), (2.4, 0), (2.5, 0.2), (2.42, 0.45), (2.5, 0.7), (2.3, 0.9), (1.75, 0.8), (1.5, 0.9), (0.95, 0.8), (0.7, 0.9), (0, 0.8)], "Plant_yellow", 24)
    return s.build(name, size)


def barrel(material, hoop, seed):
    def make(name):
        size = (2.4, 2.4, 3.0)
        s = Shape(seed)
        s.lathe([(0, 0.14), (0.86, 0.14), (0.9, 0), (0.98, 0), (1.12, 0.75), (1.17, 1.5), (1.12, 2.25), (0.98, 3.0), (0.9, 3.0), (0.86, 2.82), (0, 2.82)], material, 12)
        for z, r in ((0.55, 1.12), (2.45, 1.12)):
            s.lathe([(r - 0.06, z - 0.18), (r + 0.06, z - 0.16), (r + 0.06, z + 0.16), (r - 0.06, z + 0.18)], hoop, 12)
        return s.build(name, size)
    return make


def conifer(material, seed):
    def make(name):
        size = (4.2, 4.2, 5.0)
        s = Shape(seed)
        # 층마다 끝이 물결치는 잎
        for i, (r, low, high) in enumerate(((2.1, 0.0, 2.3), (1.65, 1.5, 3.7), (1.15, 2.9, 5.0))):
            part = bmesh.new()
            sides = 16
            tip = part.verts.new((0, 0, high))
            mid = [part.verts.new((r * 0.52 * math.cos(TAU * k / sides), r * 0.52 * math.sin(TAU * k / sides), low + (high - low) * 0.5)) for k in range(sides)]
            rim = []
            for k in range(sides):
                w = r * (1.0 if k % 2 else 0.84)
                rim.append(part.verts.new((w * math.cos(TAU * k / sides), w * math.sin(TAU * k / sides), low + (0.0 if k % 2 else 0.22))))
            under = part.verts.new((0, 0, low + 0.35))
            for k in range(sides):
                n = (k + 1) % sides
                part.faces.new((tip, mid[k], mid[n]))
                part.faces.new((mid[k], rim[k], rim[n], mid[n]))
                part.faces.new((under, rim[n], rim[k]))
            bmesh.ops.recalc_face_normals(part, faces=part.faces)
            bmesh.ops.rotate(part, verts=part.verts, matrix=Matrix.Rotation(i * 0.35, 3, "Z"))
            s._merge(part, material)
        # 부드럽게 이으면 잎 끝이 검게 보여 면을 각지게 둠
        for face in s.bm.faces:
            face.smooth = False
        return s.build(name, size)
    return make


def glass_ball(name):
    size = (3.0, 3.0, 3.0)
    s = Shape(26)
    s.pillow((3.0, 3.0, 2.9), "Glass_sky", 2.0, 16, 10)
    # 위아래의 놋쇠 마개
    for side in (-1, 1):
        s.lathe([(0, 1.62), (0.42, 1.6), (0.6, 1.42), (0.62, 1.2)] if side > 0 else [(0.62, -1.2), (0.6, -1.42), (0.42, -1.6), (0, -1.62)], "Metal_gold", 10)
    return s.build(name, size)


def leaf_ball(material, seed):
    def make(name):
        size = (3.0, 3.0, 3.0)
        s = Shape(seed)
        rng = random.Random(seed)
        for i in range(15):
            up = 1 - 2 * (i + 0.5) / 15
            a = i * 2.399963
            flat = math.sqrt(1 - up * up)
            part = bmesh.new()
            bmesh.ops.create_icosphere(part, subdivisions=1, radius=rng.uniform(0.6, 0.76))
            s._merge(part, material, (0.86 * flat * math.cos(a), 0.86 * flat * math.sin(a), 0.86 * up))
        return s.build(name, size)
    return make


def fruit(name):
    """빨간 구슬. 덤불 위에 얹히는 열매"""
    size = (3.0, 3.0, 3.0)
    s = Shape(28)
    s.lathe([(0, 0.12), (0.5, 0.0), (1.1, 0.3), (1.46, 1.0), (1.5, 1.6), (1.25, 2.3), (0.7, 2.62), (0.2, 2.5), (0, 2.42)], "Clay_red", 18)
    s.lathe([(0.12, 2.4), (0.1, 3.0), (0, 3.02)], "Wood_brown", 6)
    s.box((1.1, 0.55, 0.1), (0.62, 0, 2.78), "Plant_green", 0.04, 1, rot=(0, -14, 20))
    return s.build(name, size)


# 한옥
def roof_tile(width, rise, thick, up, seed):
    """둥글게 휜 기와. up이면 볼록한 수키와, 아니면 오목한 암키와"""
    def make(name):
        s = Shape(seed)
        part = bmesh.new()
        cols, rows = 10, 3
        layers = [[], []]
        for r in range(rows + 1):
            x = (r / rows - 0.5) * 5.0
            outer, inner = [], []
            for c in range(cols + 1):
                a = math.pi * (c / cols)
                y, z = -math.cos(a) * width / 2, math.sin(a) * rise
                k = 1 - thick / (width / 2)
                outer.append(part.verts.new((x, y, z)))
                inner.append(part.verts.new((x, y * k, z - thick if z > thick else 0.0)))
            layers[0].append(outer)
            layers[1].append(inner)
        for r in range(rows):
            for c in range(cols):
                for grid in layers:
                    part.faces.new((grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]))
            for c in (0, cols):
                part.faces.new((layers[0][r][c], layers[0][r + 1][c], layers[1][r + 1][c], layers[1][r][c]))
        for r in (0, rows):
            for c in range(cols):
                part.faces.new((layers[0][r][c], layers[0][r][c + 1], layers[1][r][c + 1], layers[1][r][c]))
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        bmesh.ops.triangulate(part, faces=[f for f in part.faces if f.calc_area() < 1e-6])
        if not up:
            bmesh.ops.scale(part, vec=(1, 1, -1), verts=part.verts)
            bmesh.ops.reverse_faces(part, faces=part.faces)
        s._merge(part, "Clay_slate")
        if up:
            # 앞쪽 끝을 막은 둥근 막새
            s.box((0.3, width * 0.8, rise * 0.7), (-2.35, 0, rise * 0.36), "Clay_slate", 0.12, 1)
        return s.build(name, (5.0, width, rise))
    return make


def jar(name):
    size = (4.2, 4.2, 5.0)
    s = Shape(33)
    s.lathe([(0, 0), (1.15, 0), (1.3, 0.12), (1.85, 1.3), (2.1, 2.6), (1.95, 3.7), (1.45, 4.45), (1.36, 4.6), (1.5, 4.78), (1.46, 5.0), (1.22, 5.0), (1.12, 4.6), (0, 4.2)], "Clay_brown", 20)
    s.lathe([(2.05, 2.95), (2.14, 3.02), (2.05, 3.12)], "Clay_brown", 20)
    return s.build(name, size)


def jar_lid(name):
    size = (3.0, 3.0, 1.1)
    s = Shape(34)
    s.lathe([(0, 0), (1.2, 0), (1.5, 0.12), (1.5, 0.3), (1.2, 0.5), (0.45, 0.72), (0.3, 0.8), (0.42, 0.92), (0.36, 1.08), (0, 1.1)], "Clay_brown", 18)
    return s.build(name, size)


def paper_door(side, seed):
    """창호문. side 쪽에 문고리가 있어 왼짝과 오른짝이 다름. x축이 위"""
    def make(name):
        size = (8.0, 3.4, 0.6)
        s = Shape(seed)
        s.box((7.4, 2.9, 0.12), (0, 0, 0), "Cloth_white", 0.03, 1)
        for y in (-1.5, 1.5):
            s.box((8.0, 0.4, 0.44), (0, y, 0), "Wood_brown", 0.08, 1)
        for x in (-3.8, -1.7, 3.8):
            s.box((0.4, 2.7, 0.42), (x, 0, 0), "Wood_brown", 0.08, 1)
        for y in (-0.5, 0.5):
            s.box((7.4, 0.16, 0.26), (0, y, 0), "Wood_brown", 0.04, 1)
        for x in (-0.6, 0.5, 1.6, 2.7):
            s.box((0.16, 2.7, 0.26), (x, 0, 0), "Wood_brown", 0.04, 1)
        s.box((1.7, 2.7, 0.2), (-2.75, 0, 0), "Wood_brown", 0.04, 1)
        # 놋쇠 문고리는 양쪽 면에
        s.box((1.1, 0.5, 0.6), (-0.4, side * 1.5, 0), "Metal_gold", 0.14, 2)
        return s.build(name, size)
    return make


def persimmon(name):
    size = (3.0, 3.0, 2.4)
    s = Shape(37)
    s.lathe([(0, 0.08), (0.6, 0.0), (1.2, 0.28), (1.5, 0.95), (1.42, 1.55), (1.0, 1.98), (0.3, 2.06), (0, 2.0)], "Clay_orange", 16)
    for i in range(4):
        s.box((1.0, 0.62, 0.12), (0.5 * math.cos(TAU * i / 4), 0.5 * math.sin(TAU * i / 4), 2.1), "Plant_olive", 0.05, 1, rot=(0, 8, 90 * i))
    s.lathe([(0.16, 2.0), (0.14, 2.4), (0, 2.42)], "Wood_brown", 6)
    return s.build(name, size)


# 등대
def tower_block(material, seed):
    """탑을 두르는 휜 벽돌. 반지름 9.7에 한 바퀴 12개. -y가 바깥"""
    def make(name):
        s = Shape(seed)
        part = bmesh.new()
        cols, outer, inner = 6, 9.7, 7.7
        half = math.asin(2.5 / outer)
        rings = []
        for r, z in ((outer, 0.0), (outer, 2.6), (inner, 2.6), (inner, 0.0)):
            rings.append([part.verts.new((r * math.sin(half * (c / cols * 2 - 1)), -r * math.cos(half * (c / cols * 2 - 1)), z)) for c in range(cols + 1)])
        for i in range(4):
            a, b = rings[i], rings[(i + 1) % 4]
            for c in range(cols):
                part.faces.new((a[c], a[c + 1], b[c + 1], b[c]))
        for c in (0, cols):
            part.faces.new([ring[c] for ring in rings])
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        sharp = [e for e in part.edges if e.calc_face_angle(0) > 0.6]
        bmesh.ops.bevel(part, geom=sharp, offset=0.2, segments=2, profile=0.5, affect="EDGES", clamp_overlap=True)
        s._merge(part, material)
        return s.build(name, (5.0, 2.6, 2.6))
    return make


def rail(name):
    size = (5.0, 0.6, 2.6)
    s = Shape(42)
    for x in (-2.25, 0, 2.25):
        s.box((0.36, 0.36, 2.4), (x, 0, -0.1), "Metal_white", 0.08, 1)
        s.pillow((0.5, 0.6, 0.5), "Metal_white", 2.0, 8, 6, (x, 0, 1.05))
    for z in (-0.45, 0.35):
        rod(s, 5.0, 0.13, "Metal_white", (0, 0, z), 6, 0.04)
    return s.build(name, size)


def rock(name):
    size = (5.0, 4.2, 3.2)
    s = Shape(43)

    def shape(d):
        n = noise.noise(d * 1.3 + Vector((3, 1, 7))) * 0.34 + noise.noise(d * 3.1) * 0.1
        d = d * (1 + n)
        # 평평하게 깨진 면
        for normal in ((0.3, 0.5, 0.8), (-0.8, 0.2, 0.5), (0.7, -0.6, 0.3), (-0.2, -0.8, 0.5)):
            v = Vector(normal).normalized()
            over = d.dot(v) - 0.82
            if over > 0:
                d -= v * over * 0.85
        d.z = max(d.z, -0.62)
        return d

    s.pillow(size, "Stone_slate", 2.7, 16, 12, shape=shape)
    return s.build(name, size)


def buoy(name):
    size = (3.0, 3.0, 0.9)
    s = Shape(44)
    part = bmesh.new()
    around, tube = 20, 8
    grid = [[part.verts.new(((1.05 + 0.45 * math.cos(TAU * t / tube)) * math.cos(TAU * a / around), (1.05 + 0.45 * math.cos(TAU * t / tube)) * math.sin(TAU * a / around), 0.45 * math.sin(TAU * t / tube))) for t in range(tube)] for a in range(around)]
    for a in range(around):
        for t in range(tube):
            part.faces.new((grid[a][t], grid[(a + 1) % around][t], grid[(a + 1) % around][(t + 1) % tube], grid[a][(t + 1) % tube]))
    bmesh.ops.recalc_face_normals(part, faces=part.faces)
    s._merge(part, "Clay_white")
    s.paint("Clay_red", lambda c: int((math.atan2(c.y, c.x) / TAU + 1) * around + 0.01) % 5 < 2)
    return s.build(name, size)


def plate(mark, seed):
    """항해 표지판. 앞면은 모두 같고 뒷면(-z)의 그림만 다름"""
    def make(name):
        size = (5.0, 3.4, 0.7)
        s = Shape(45)
        for y in (-1.13, 0, 1.13):
            s.box((5.0, 1.12, 0.44), (0, y, 0), "Wood_teal", 0.1, 2)
        for x in (-1.9, 1.9):
            s.box((0.4, 3.3, 0.18), (x, 0, 0.26), "Wood_cream", 0.06, 1)
        z = -0.27
        if mark == "star":
            part = bmesh.new()
            ring = [part.verts.new(((1.4 if i % 2 == 0 else 0.6) * math.cos(TAU * i / 10), (1.4 if i % 2 == 0 else 0.6) * math.sin(TAU * i / 10), z - 0.08)) for i in range(10)]
            top = bmesh.ops.extrude_face_region(part, geom=[part.faces.new(ring)])["geom"]
            bmesh.ops.translate(part, vec=(0, 0, 0.16), verts=[v for v in top if isinstance(v, bmesh.types.BMVert)])
            bmesh.ops.recalc_face_normals(part, faces=part.faces)
            s._merge(part, "Clay_yellow")
        else:
            s.box((2.3, 0.34, 0.16), (0.1, 0, z), "Clay_white", 0.05, 1)
            s.box((0.3, 1.3, 0.16), (0.75, 0, z), "Clay_white", 0.05, 1)
            for i in range(-3, 4):
                a = math.radians(180 + i * 24)
                s.box((0.32, 0.62, 0.16), (0.1 + 1.15 * math.cos(a), 1.15 * math.sin(a), z), "Clay_white", 0.05, 1, rot=(0, 0, math.degrees(a)))
            s.lathe([(0.2, z - 0.08), (0.4, z - 0.08), (0.4, z + 0.08), (0.2, z + 0.08)], "Clay_white", 10, (1.45, 0, 0))
        return s.build(name, size)
    return make


def lamp(name):
    size = (2.2, 2.2, 3.0)
    s = Shape(47)
    s.lathe([(0, 0), (1.0, 0), (1.1, 0.12), (1.0, 0.4), (0, 0.4)], "Metal_gold", 9)
    s.lathe([(0.72, 0.4), (0.84, 1.0), (0.78, 1.8), (0.7, 1.95)], "Glass_yellow", 9)
    for i in range(4):
        a = TAU * i / 4
        s.box((0.14, 0.14, 1.7), (0.88 * math.cos(a), 0.88 * math.sin(a), 1.15), "Metal_gold", 0.04, 1)
    s.lathe([(0, 1.95), (1.05, 1.95), (1.05, 2.1), (0.5, 2.5), (0.2, 2.6), (0.2, 2.75), (0.3, 2.85), (0.2, 3.0), (0, 3.0)], "Metal_gold", 8)
    return s.build(name, size)


# 온실
def pane(cracked, seed):
    def make(name):
        size = (5.0, 4.0, 0.5)
        s = Shape(48)
        s.box((4.6, 3.6, 0.16), material="Glass_mint", bevel=0.03, segments=1)
        for y in (-1.83, 1.83):
            s.box((5.0, 0.34, 0.5), (0, y, 0), "Metal_white", 0.08, 1)
        for x in (-2.33, 2.33):
            s.box((0.34, 3.5, 0.46), (x, 0, 0), "Metal_white", 0.08, 1)
        if cracked:
            # 한 점에서 퍼지는 금. 양쪽 면에서 보임
            rng = random.Random(seed)
            cx, cy = 0.5, -0.3
            for i in range(6):
                a, x, y = TAU * i / 6 + 0.2, cx, cy
                for step in range(3):
                    length = rng.uniform(0.55, 0.85)
                    b = a + rng.uniform(-0.45, 0.45)
                    nx, ny = x + length * math.cos(b), y + length * math.sin(b)
                    if abs(nx) > 2.1 or abs(ny) > 1.6:
                        break
                    s.box((length + 0.05, 0.11 - 0.02 * step, 0.24), ((x + nx) / 2, (y + ny) / 2, 0), "Clay_charcoal", 0.02, 1, rot=(0, 0, math.degrees(b)))
                    x, y = nx, ny
        return s.build(name, size)
    return make


def iron_bar(name):
    size = (8.0, 0.8, 0.8)
    s = Shape(50)
    s.box((8.0, 0.5, 0.5), material="Metal_teal", bevel=0.08, segments=1, cuts=1)
    for x in (-3.7, 3.7):
        s.box((0.6, 0.8, 0.8), (x, 0, 0), "Metal_teal", 0.1, 1)
    return s.build(name, size)


def lilac(name):
    size = (3.0, 3.0, 2.8)
    s = Shape(51)
    for i in range(4):
        a = TAU * i / 4
        s.box((1.5, 0.7, 0.1), (0.75 * math.cos(a), 0.75 * math.sin(a), 0.3), "Plant_green", 0.04, 1, rot=(0, -22, math.degrees(a)))
    for i in range(11):
        a = i * 2.399963
        r = 0.36 * math.sqrt(i)
        part = bmesh.new()
        bmesh.ops.create_icosphere(part, subdivisions=1, radius=0.44)
        s._merge(part, "Plant_lilac", (r * math.cos(a), r * math.sin(a), 2.1 - 0.12 * i))
    return s.build(name, size)


def fern(name):
    size = (5.0, 5.0, 2.4)
    s = Shape(52)
    for ring, (count, reach, lift) in enumerate(((8, 2.5, 0.75), (5, 1.8, 1.6))):
        for i in range(count):
            a = TAU * (i + 0.5 * ring) / count
            part = bmesh.new()
            strip = []
            for k in range(6):
                t = k / 5
                w = 0.62 * math.sin(math.pi * min(0.12 + t * 0.95, 1.0)) * (1.0 if k % 2 else 0.8)
                x, z = reach * t, lift * math.sin(math.pi * min(t * 0.72 + 0.05, 1.0)) * 1.25
                strip.append([part.verts.new((x, -w, z)), part.verts.new((x, 0, z + 0.12)), part.verts.new((x, w, z))])
            faces = [part.faces.new((p[j], q[j], q[j + 1], p[j + 1])) for p, q in zip(strip, strip[1:]) for j in (0, 1)]
            bmesh.ops.solidify(part, geom=faces, thickness=0.1)
            bmesh.ops.recalc_face_normals(part, faces=part.faces)
            bmesh.ops.rotate(part, verts=part.verts, matrix=Matrix.Rotation(a, 3, "Z"))
            s._merge(part, "Plant_leaf")
    return s.build(name, size)


# 부품: (크기, 만드는 함수)
PARTS = {
    "brick": ((5.0, 2.6, 1.8), stone_box("Brick_stone", (5.0, 2.6, 1.8), 60, 0.18, 0.045)),
    "cube": ((3.0, 3.0, 3.0), stone_box("Stone_slate", (3.0, 3.0, 3.0), 61)),
    "plank": ((8.0, 2.0, 0.7), plank("Wood_tan", 62)),
    "stick": ((1.1, 1.1, 8.0), turned((1.1, 1.1, 8.0), stick)),
    "disc": ((5.0, 5.0, 0.9), stone_disc),
    "barrel": ((2.4, 2.4, 3.0), barrel("Wood_tan", "Metal_slate", 24)),
    "cone": ((4.2, 4.2, 5.0), conifer("Plant_olive", 25)),
    "ball": ((3.0, 3.0, 3.0), glass_ball),
    "brick_red": ((5.0, 2.6, 1.8), stone_box("Brick_red", (5.0, 2.6, 1.8), 63, 0.18, 0.045)),
    "log_brown": ((1.6, 1.6, 8.0), log("Wood_brown", "Wood_tan", 64)),
    "log_cream": ((1.6, 1.6, 8.0), log("Wood_cream", "Wood_tan", 65)),
    "plank_red": ((8.0, 2.0, 0.7), plank("Wood_red", 66)),
    "plank_blue": ((8.0, 2.0, 0.7), plank("Wood_blue", 67)),
    "disc_yellow": ((5.0, 5.0, 0.9), hay_disc),
    "barrel_brown": ((2.4, 2.4, 3.0), barrel("Wood_brown", "Metal_gold", 68)),
    "cone_green": ((4.2, 4.2, 5.0), conifer("Plant_green", 69)),
    "cone_orange": ((4.2, 4.2, 5.0), conifer("Plant_orange", 70)),
    "ball_red": ((3.0, 3.0, 3.0), fruit),
    "ball_green": ((3.0, 3.0, 3.0), leaf_ball("Plant_leaf", 27)),
    "cube_white": ((3.0, 3.0, 3.0), stone_box("Stone_white", (3.0, 3.0, 3.0), 71)),
    **BAKERY,
    "tile_f": ((5.0, 3.6, 1.1), roof_tile(3.6, 1.1, 0.34, False, 31)),
    "tile_m": ((5.0, 1.9, 1.1), roof_tile(1.9, 1.1, 0.3, True, 32)),
    "jar": ((4.2, 4.2, 5.0), jar),
    "jar_lid": ((3.0, 3.0, 1.1), jar_lid),
    "door_l": ((8.0, 3.4, 0.6), paper_door(1, 35)),
    "door_r": ((8.0, 3.4, 0.6), paper_door(-1, 36)),
    "persimmon": ((3.0, 3.0, 2.4), persimmon),
    "tower_white": ((5.0, 2.6, 2.6), tower_block("Clay_white", 40)),
    "tower_red": ((5.0, 2.6, 2.6), tower_block("Clay_red", 41)),
    "rail": ((5.0, 0.6, 2.6), rail),
    "rock": ((5.0, 4.2, 3.2), rock),
    "buoy": ((3.0, 3.0, 0.9), buoy),
    "plate_anchor": ((5.0, 3.4, 0.7), plate("anchor", 45)),
    "plate_star": ((5.0, 3.4, 0.7), plate("star", 46)),
    "lamp": ((2.2, 2.2, 3.0), lamp),
    "glass_pane": ((5.0, 4.0, 0.5), pane(False, 48)),
    "glass_crack": ((5.0, 4.0, 0.5), pane(True, 49)),
    "iron_bar": ((8.0, 0.8, 0.8), iron_bar),
    "flower_lilac": ((3.0, 3.0, 2.8), lilac),
    "fern": ((5.0, 5.0, 2.4), fern),
}
