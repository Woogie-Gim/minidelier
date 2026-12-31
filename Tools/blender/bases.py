"""집 받침과 지형. 부품이 놓이는 윗면은 높이 0.6"""
import math

import mdl_parts as mp


def disc(s, radius, material, top=0.6, sides=96, edge=0.6):
    s.lathe([(0, 0), (radius, 0), (radius + edge, 0.2), (radius + edge, top - 0.15), (radius + edge * 0.4, top), (0, top)], material, sides)


def finish(s, name):
    """크기를 바꾸지 않고 메시로 만듦"""
    size = [max(v.co[i] for v in s.bm.verts) - min(v.co[i] for v in s.bm.verts) for i in range(3)]
    middle = [(max(v.co[i] for v in s.bm.verts) + min(v.co[i] for v in s.bm.verts)) / 2 for i in range(3)]
    mesh = s.build(name, size)
    mesh.transform(__import__("mathutils").Matrix.Translation(middle))
    return mesh


def make(house, radius):
    s = mp.Shape(41)
    if house == "hanok":
        # 풀밭 둘레 안에 다진 흙마당
        disc(s, radius, "Plant_olive")
        s.lathe([(0, 0.63), (31.6, 0.63), (32.2, 0.5)], "Stone_cream", 96)
    elif house == "lighthouse":
        # 바다 위의 풀섬. 물가는 모래
        disc(s, radius, "Glass_teal")
        s.lathe([(0, 0.62), (32.2, 0.62), (33.4, 0.5)], "Stone_cream", 96)
        s.lathe([(0, 0.66), (27.6, 0.66), (28.2, 0.55)], "Plant_olive", 96)
    else:
        disc(s, radius, "Plant_olive")
    return finish(s, "SM_base_" + house)
