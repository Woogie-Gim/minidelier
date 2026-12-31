"""작업대, 서랍장, 진열장, 도구 6종. 단위 cm. 앞은 -x, 바닥은 z 0"""
import math

import bases
import mdl_parts as mp


def table():
    """윗면이 높이 0인 나무 작업대"""
    s = mp.Shape(80)
    wide = 13.0
    for i in range(-32, 33):
        s.box((860, wide - 0.12, 8), (0, i * wide, -4 - 0.06 * (i * 7 % 3)), "Wood_brown", 0.25, 2)
    return s


def tray():
    """서랍 한 칸. 앞면 바닥 가운데가 원점. 길이 15, 너비 13"""
    s = mp.Shape(81)
    s.box((14.6, 12.2, 0.8), (7.5, 0, 0.4), "Cloth_umber", 0.08, 1)
    for side in (-1, 1):
        s.box((14.4, 0.7, 4.4), (7.6, side * 6.1, 2.2), "Wood_tan", 0.14, 2)
    s.box((0.9, 12.9, 4.9), (0.45, 0, 2.45), "Wood_tan", 0.2, 2)
    for v in (-1.6, 1.6):
        s.box((0.9, 0.5, 0.5), (-0.4, v, 3.0), "Metal_gold", 0.12, 1)
    s.box((0.5, 4.2, 0.6), (-0.9, 0, 3.0), "Metal_gold", 0.18, 2)
    return s


def cabinet():
    """서랍장 몸체 한 칸. 앞면이 x 0. 깊이 14, 너비 13, 높이 12"""
    s = mp.Shape(82)
    s.box((13.4, 12.96, 11.3), (7.3, 0, 5.65), "Wood_umber", 0.12, 1)
    s.box((14.4, 13.0, 0.9), (7.0, 0, 11.55), "Wood_brown", 0.2, 2)
    s.box((0.4, 11.4, 5.0), (0.5, 0, 2.7), "Wood_umber", 0.08, 1)
    for side in (-1, 1):
        s.box((0.7, 0.8, 11.0), (0.35, side * 6.1, 5.5), "Wood_brown", 0.12, 1)
    return s


def bracket():
    """짝인 두 서랍을 잇는 금빛 고리. 가운데가 원점"""
    s = mp.Shape(83)
    s.box((0.7, 9.0, 0.5), (0, 0, 0.25), "Metal_gold", 0.16, 2)
    for side in (-1, 1):
        s.lathe([(0, 0), (1.0, 0), (1.1, 0.4), (0.7, 0.8), (0, 0.9)], "Metal_gold", 16, (0, side * 4.6, 0))
    s.lathe([(0, 0), (0.8, 0), (0.7, 1.0), (0, 1.1)], "Clay_red", 14, (0, 0, 0))
    return s


SHELF = [(-54, 48), (-18, 48), (18, 48), (54, 48), (-50, 6), (0, 6), (50, 6)]


def showcase():
    """집 일곱 채가 놓이는 진열장. 위에 넷, 아래에 셋. 칸 바닥은 SHELF의 (y, z)"""
    s = mp.Shape(84)
    depth, half = 44.0, 77.0
    s.box((1.6, 2 * half, 94), (depth / 2, 0, 47), "Wood_umber", 0.2, 1)
    for z in (4.4, 46.4, 93.0):
        s.box((depth, 2 * half + 3, 3.2), (0, 0, z), "Wood_brown", 0.45, 2)
    for side in (-1, 1):
        s.box((depth, 3.0, 94), (0, side * half, 47), "Wood_brown", 0.4, 2)
        for x in (-depth / 2 + 3, depth / 2 - 3):
            s.box((4, 4, 6), (x, side * (half - 3), 0), "Wood_umber", 0.5, 2)
    for v in (-36, 0, 36):
        s.box((depth - 1, 1.6, 44), (0.5, v, 70), "Wood_brown", 0.25, 2)
    for v in (-25, 25):
        s.box((depth - 1, 1.6, 40), (0.5, v, 25.5), "Wood_brown", 0.25, 2)
    for y, z in SHELF:
        s.box((0.5, 13, 2.6), (-depth / 2 - 0.2, y, z - 1.6), "Metal_gold", 0.15, 2)
    # 위쪽 장식
    s.box((6, 60, 4), (-depth / 2 + 4, 0, 96.4), "Wood_brown", 1.2, 3)
    s.lathe([(0, 0), (4, 0), (4.4, 1.2), (3, 2.6), (0, 3)], "Metal_gold", 24, (-depth / 2 + 4, 0, 98))
    return s


def palm():
    """손바닥. 가죽 장갑"""
    s = mp.Shape(85)
    s.pillow((8.6, 7.4, 2.4), "Cloth_tan", 3.0, 20, 10, (0, 0, 1.3))
    for i, v in enumerate((-2.7, -0.9, 0.9, 2.7)):
        length = (4.8, 5.8, 5.6, 4.6)[i]
        s.pillow((length, 1.75, 1.8), "Cloth_tan", 2.6, 14, 8, (3.4 + length / 2, v * 1.04, 1.2))
    s.pillow((4.6, 2.1, 2.0), "Cloth_tan", 2.4, 14, 8, (0.8, -4.6, 1.2))
    s.pillow((3.0, 8.2, 2.9), "Cloth_brown", 3.2, 16, 8, (-4.6, 0, 1.45))
    s.box((3.0, 3.0, 0.3), (0.2, 0.3, 2.5), "Cloth_brown", 0.12, 1)
    return s


def tweezers():
    s = mp.Shape(86)
    for side in (-1, 1):
        s.box((11.4, 0.45, 1.1), (0.4, side * 0.95, 0.7), "Metal_white", 0.12, 2, (0, 0, side * -5.2))
        s.box((3.0, 0.5, 1.3), (0.2, side * 1.02, 0.7), "Clay_teal", 0.12, 2, (0, 0, side * -5.2))
    s.box((1.6, 1.9, 1.3), (-5.6, 0, 0.7), "Metal_gold", 0.25, 2)
    return s


def magnet():
    """말굽 자석"""
    s = mp.Shape(87)
    # 굽은 부분은 이어진 면 하나로
    n, rows = 24, []
    for i in range(n + 1):
        a = math.radians(180 * i / n)
        ring = []
        for out, up in ((2.4, 0.3), (4.8, 0.3), (4.8, 2.3), (2.4, 2.3)):
            ring.append(s.bm.verts.new((-out * math.sin(a), out * math.cos(a), up)))
        rows.append(ring)
    for p, q in zip(rows, rows[1:]):
        for k in range(4):
            s.bm.faces.new((q[k], q[(k + 1) % 4], p[(k + 1) % 4], p[k]))
    s._finish([v for ring in rows for v in ring], "Clay_red")
    for side in (-1, 1):
        s.box((4.4, 2.4, 2.0), (2.1, side * 3.6, 1.3), "Clay_red", 0.2, 2)
        s.box((2.2, 2.5, 2.1), (5.2, side * 3.6, 1.3), "Metal_white", 0.2, 2)
    return s


def magnifier():
    s = mp.Shape(88)
    s.lathe([(3.5, 0.3), (4.3, 0.3), (4.5, 0.8), (4.3, 1.4), (3.5, 1.4), (3.5, 0.3)], "Metal_gold", 36, (3.0, 0, 0))
    s.lathe([(0, 0.6), (3.6, 0.75), (3.6, 0.9), (0, 1.15)], "Glass_mint", 32, (3.0, 0, 0))
    s.box((2.2, 0.9, 0.9), (-2.2, 0, 0.85), "Metal_gold", 0.2, 2)
    s.pillow((7.0, 1.7, 1.7), "Wood_brown", 3.0, 16, 10, (-6.2, 0, 0.9))
    return s


def sorting_tray():
    """부품을 섞어 올리는 분류 트레이. 24 x 20"""
    s = mp.Shape(89)
    s.box((20, 24, 1.0), (0, 0, 0.9), "Cloth_green", 0.2, 2)
    for side in (-1, 1):
        s.box((21.6, 1.2, 3.0), (0, side * 12.2, 1.5), "Wood_tan", 0.35, 2)
        s.box((1.2, 25.4, 3.0), (side * 10.4, 0, 1.5), "Wood_tan", 0.35, 2)
        s.box((1.6, 6, 0.7), (side * 11.4, 0, 2.2), "Metal_gold", 0.25, 2)
    # 서랍 쪽을 가리키는 화살 무늬
    for i in range(2):
        for side in (-1, 1):
            s.box((6.0, 1.1, 0.2), (1.5 + 4.0 * i, side * 2.0, 1.45), "Cloth_cream", 0.06, 1, (0, 0, side * 45))
    return s


def autosorter():
    """부품을 스스로 나르는 작은 기계. 집게가 달린 태엽 상자"""
    s = mp.Shape(90)
    s.box((14, 15, 1.4), (0, 0, 0.7), "Wood_brown", 0.4, 2)
    s.box((10.5, 11.5, 7.0), (0.6, 0, 4.8), "Metal_teal", 0.8, 3)
    s.box((11.2, 12.2, 1.0), (0.6, 0, 8.4), "Metal_gold", 0.3, 2)
    s.lathe([(0, 0), (2.8, 0), (2.8, 0.8), (1.9, 1.2), (1.2, 4.2), (1.2, 4.6), (0, 4.8)], "Metal_gold", 24, (0.6, 0, 8.8))
    s.box((9.0, 1.3, 1.3), (-3.4, 0, 13.4), "Metal_white", 0.25, 2)
    for side in (-1, 1):
        s.box((0.8, 0.7, 3.4), (-7.6, side * 1.2, 11.6), "Metal_gold", 0.2, 2, (side * -14, 0, 0))
    s.box((1.4, 3.2, 1.2), (-7.6, 0, 13.4), "Metal_gold", 0.25, 2)
    # 앞의 눈금과 단추
    for v in (-3.2, 0.0, 3.2):
        s.pillow((0.8, 1.7, 1.7), "Glass_yellow", 2.2, 12, 8, (-4.8, v, 5.4))
    # 뒤의 태엽 손잡이
    s.box((1.8, 0.6, 0.6), (6.6, 0, 5.0), "Metal_gold", 0.15, 1)
    for side in (-1, 1):
        s.lathe([(0.7, 0), (1.5, 0), (1.5, 0.5), (0.7, 0.5), (0.7, 0)], "Metal_gold", 18, (7.6, side * 1.4, 4.75))
    return s


FURNITURE = {
    "table": table, "tray": tray, "cabinet": cabinet, "bracket": bracket, "showcase": showcase,
    "tool_palm": palm, "tool_tweezers": tweezers, "tool_magnet": magnet, "tool_magnifier": magnifier, "tool_tray": sorting_tray, "tool_autosorter": autosorter,
}


def make(name):
    return bases.finish(FURNITURE[name](), "SM_" + name)
