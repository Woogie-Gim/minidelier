"""깨끗한 점토 화풍의 개선안. 1스테이지 부품 8종과 우물 받침. 크기와 축은 world_parts와 같음

확인을 받기 전까지 다른 부품에는 쓰지 않음
"""
import math

import bases
import mdl_parts as mp
from mdl_parts import Shape
from world_parts import rod, turned

TAU = math.tau


def block(material, size, seed, bevel):
    """모서리를 크게 굴린 덩어리"""
    def make(name):
        s = Shape(seed)
        s.box(size, material=material, bevel=bevel, segments=4, wobble=0.035)
        return s.build(name, size)
    return make


def disc(name):
    s = Shape(22)
    s.lathe([(0, 0), (2.2, 0), (2.42, 0.1), (2.5, 0.36), (2.44, 0.62), (2.26, 0.8), (1.9, 0.88), (0, 0.9)], "Stone_stone", 28)
    for v in s.bm.verts:
        k = 1 + 0.035 * math.sin(math.atan2(v.co.y, v.co.x) * 3 + 1) + 0.015 * math.sin(math.atan2(v.co.y, v.co.x) * 5)
        v.co.x *= k
        v.co.y *= k
    return s.build(name, (5.0, 5.0, 0.9))


def plank(name):
    s = Shape(11)
    s.box((8.0, 2.0, 0.62), material="Wood_gold", bevel=0.22, segments=3, wobble=0.03, cuts=1)
    # 양 끝에 둥근 못 하나씩
    for x in (-3.3, 3.3):
        s.lathe([(0.3, 0.2), (0.28, 0.33), (0.17, 0.42), (0, 0.45)], "Metal_gold", 10, (x, 0, 0))
    return s.build(name, (8.0, 2.0, 0.7))


def stick(name, size):
    s = Shape(21)
    rod(s, 8.0, 0.55, "Wood_brown", sides=14, bevel=0.16, end="Wood_gold")
    return s.build(name, size)


def barrel(name):
    s = Shape(24)
    s.lathe([(0, 0), (0.86, 0), (0.98, 0.1), (1.12, 0.8), (1.16, 1.5), (1.12, 2.2), (0.98, 2.9), (0.86, 3.0), (0.74, 2.86), (0, 2.86)], "Clay_gold", 14)
    for z in (0.62, 2.38):
        s.lathe([(1.02, z - 0.24), (1.19, z - 0.16), (1.19, z + 0.16), (1.02, z + 0.24)], "Clay_brown", 14)
    return s.build(name, (2.4, 2.4, 3.0))


def tree(material, seed):
    """둥글게 부푼 세 층. 층마다 완만한 물결"""
    def make(name):
        s = Shape(seed)
        s.lathe([
            (0, 0), (1.6, 0), (2.0, 0.22), (2.1, 0.62), (1.85, 1.16), (1.3, 1.72),
            (1.6, 1.9), (1.66, 2.2), (1.4, 2.72), (0.92, 3.2),
            (1.14, 3.36), (1.12, 3.66), (0.82, 4.3), (0.4, 4.86), (0, 5.0),
        ], material, 28)
        for v in s.bm.verts:
            a = math.atan2(v.co.y, v.co.x)
            k = 1 + 0.055 * math.sin(a * 7 + math.floor(v.co.z / 1.75) * 1.6)
            v.co.x *= k
            v.co.y *= k
        return s.build(name, (4.2, 4.2, 5.0))
    return make


def ball(name):
    s = Shape(26)
    s.pillow((3.0, 3.0, 2.9), "Glass_yellow", 2.0, 16, 11)
    s.lathe([(0.74, 1.2), (0.72, 1.4), (0.5, 1.56), (0, 1.62)], "Clay_brown", 12)
    return s.build(name, (3.0, 3.0, 3.0))


PARTS = {
    "brick": block("Clay_cream", (5.0, 2.6, 1.8), 5, 0.42),
    "cube": block("Stone_slate", (3.0, 3.0, 3.0), 6, 0.55),
    "disc": disc,
    "plank": plank,
    "stick": turned((1.1, 1.1, 8.0), stick),
    "barrel": barrel,
    "cone": tree("Plant_green", 25),
    "ball": ball,
}


def base(name):
    """우물 받침. 가장자리를 둥글게 굴린 풀밭"""
    s = Shape(41)
    r = 22.6
    s.lathe([(0, 0), (r - 0.3, 0), (r, 0.12), (r, 0.36), (r - 0.18, 0.54), (r - 0.5, 0.6), (0, 0.6)], "Plant_leaf", 96)
    return bases.finish(s, name)


def jobs():
    for name, make in PARTS.items():
        yield f"Clay/SM_{name}", lambda name=name, make=make: make("SM_" + name)
    yield "Clay/SM_base_brick_well", lambda: base("SM_base_brick_well")
