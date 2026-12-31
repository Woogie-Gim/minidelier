"""우물과 오두막 배치 검사. 바닥 장식끼리의 겹침, 받침 밖으로 나간 것, 개수를 셈. 사용: python Tools/check_layout.py"""
import itertools
import math

import make_house_layouts as m

# 위에서 본 반지름
RADIUS = {"disc": 2.5, "disc_yellow": 2.5, "cone": 2.1, "cone_green": 2.1, "cone_orange": 2.1, "barrel": 1.2, "barrel_brown": 1.2, "ball": 1.5, "ball_red": 1.5, "ball_green": 1.5, "cube_white": 1.6, "cube": 1.6}
TALL = {"disc": 0.9, "disc_yellow": 0.9, "cone": 5.0, "cone_green": 5.0, "cone_orange": 5.0}


def check(name, make):
    layout = make()
    parts, limit = layout["parts"], layout["baseRadius"] + 0.6
    items = [(k, i, s) for k, info in parts.items() if k in RADIUS for i, s in enumerate(info["slots"])]
    print(name, sum(len(v["slots"]) for v in parts.values()), {k: len(v["slots"]) for k, v in parts.items()})
    for k, i, s in items:
        if math.hypot(s[0], s[1]) + RADIUS[k] > limit:
            print("  받침 밖", k, i, s[:2], round(math.hypot(s[0], s[1]) + RADIUS[k] - limit, 1))
    for (a, i, p), (b, j, q) in itertools.combinations(items, 2):
        trees = a.startswith("cone") and b.startswith("cone")
        side = RADIUS[a] + RADIUS[b] - math.dist(p[:2], q[:2])
        up = (TALL.get(a, 3.0) + TALL.get(b, 3.0)) / 2 - abs(p[2] - q[2])
        # 층층이 겹친 나무는 같은 자리에 놓이고 사과 더미는 틈에 얹힘
        if a == b == "ball_red" and math.dist(p[:3], q[:3]) > 2.8:
            continue
        if side > 0.35 and up > 0.05 and not (trees and side > 4):
            print("  겹침", a, i, p[:3], b, j, q[:3], round(side, 1))


if __name__ == "__main__":
    check("우물", m.brick_well)
    check("오두막 안", m.country_cabin_v3)
