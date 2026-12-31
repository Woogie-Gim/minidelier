"""집 조립 배치 생성. 결과는 Content/Data/houses.json

slots는 부품 중심 위치와 자세 [x, y, z, pitch, yaw, roll]. 메시 기준이며 단위는 cm
supports는 받침 부품별 내려앉는 높이. 먼저 놓인 것 중 앞에 적힌 받침을 따르고, 받침이 내려앉은 만큼 함께 내려감
"""
import json
import math
import re
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Content" / "Data" / "houses.json"
BASE = 0.6


def ring(count, radius, z, offset=0.0):
    """원을 따라 바깥을 보게 배치"""
    slots = []
    for i in range(count):
        a = 360.0 / count * i + offset
        r = math.radians(a)
        slots.append([radius * math.cos(r), radius * math.sin(r), z, 0, a, 0])
    return slots


def brick_well():
    parts = {}

    # 벽돌 5개씩 3단으로 우물 벽
    bricks = []
    for course in range(3):
        for x, y, z, p, yaw, r in ring(5, 4.8, BASE + 0.9 + 1.8 * course, 36.0 * (course % 2)):
            bricks.append([x, y, z, p, yaw + 90.0, r])
    parts["brick"] = {"slots": bricks}

    # 우물 둘레와 마당
    parts["cube"] = {"slots": ring(15, 8.3, BASE + 1.5)}
    parts["disc"] = {"slots": ring(15, 13.6, BASE + 0.45)}
    parts["cone"] = {"slots": ring(15, 18.8, BASE + 2.5)}
    parts["barrel"] = {"slots": ring(15, 19.4, BASE + 1.5, 12.0)}
    parts["ball"] = {
        "slots": ring(15, 19.4, BASE + 3.0 + 1.5, 12.0),
        "supports": [{"on": "barrel", "drop": 0.0}, {"on": None, "drop": 3.0}],
    }

    # 기둥 4개를 2단으로, 그 위에 들보
    sticks = [[sx * 3.9, sy * 9.9, BASE + 4.0 + 8.0 * level, 0, 0, 0] for level in range(2) for sx in (-1, 1) for sy in (-1, 1)]
    beam = BASE + 16.0 + 0.55
    sticks += [[sx * 3.9, y, beam, 0, 0, 90] for sx in (-1, 1) for y in (-8.0, 0.0, 8.0)]
    sticks.append([0, 0, beam, 90, 0, 0])
    parts["stick"] = {"slots": sticks}

    # 널빤지 지붕. 한쪽 7장과 마루 1장
    slope = 35.0
    top = beam + 0.55
    center = top + 0.8
    planks = [[side * 3.35, 3.0 * i, center, -side * slope, 0, 0] for side in (-1, 1) for i in range(-3, 4)]
    planks.append([0, 0, center + 3.35 * math.tan(math.radians(slope)) + 0.65, 0, 90, 0])
    parts["plank"] = {
        "slots": planks,
        "supports": [
            {"on": "stick", "drop": 0.0},
            {"on": "brick", "drop": top - (BASE + 5.4)},
            {"on": "cube", "drop": top - (BASE + 3.0)},
            {"on": None, "drop": top - BASE - 2.3},
        ],
    }
    return {"baseRadius": 22.0, "parts": parts}


def country_cabin():
    """앞은 -x. 용마루는 y 방향. 벽은 24 x 16"""
    parts = {}
    floor = BASE + 1.8
    course = 1.6
    side_y = 11.2
    front_x = 7.2

    # 기초와 마루
    z = BASE + 0.9
    bricks = [[sx * front_x, 4.8 * i, z, 0, 90, 0] for sx in (-1, 1) for i in range(-2, 3)]
    bricks += [[5.0 * i, sy * side_y, z, 0, 0, 0] for sy in (-1, 1) for i in (-1, 0, 1)]
    bricks += [[2.7 * (i - 1.5), 5.2 * j, z, 0, 90, 0] for i in range(4) for j in (-1, 0, 1)]
    parts["brick"] = {"slots": bricks}

    # 통나무 벽 6단. 앞 가운데 4단은 문
    def walls(levels):
        slots = []
        for level in levels:
            z = floor + course * (level + 0.5)
            for sx in (-1, 1):
                for i in (-1, 0, 1):
                    if not (sx == -1 and i == 0 and level < 4):
                        slots.append([sx * front_x, 8.0 * i, z, 0, 0, 90])
            slots += [[4.0 * sx, sy * side_y, z, 90, 0, 0] for sy in (-1, 1) for sx in (-1, 1)]
        return slots

    parts["log_brown"] = {"slots": walls(range(3)), "supports": [{"on": "brick", "drop": 0.0}, {"on": None, "drop": 1.8}]}
    gable = [[0, sy * side_y, floor + course * 6.5, 90, 0, 0] for sy in (-1, 1)]
    parts["log_cream"] = {
        "slots": walls(range(3, 6)) + gable,
        "supports": [{"on": "log_brown", "drop": 0.0}, {"on": "brick", "drop": 4.8}, {"on": None, "drop": 6.6}],
    }

    # 두 줄 지붕. 아랫줄 위에 윗줄이 겹침
    slope = math.radians(35.0)
    wall_top = floor + course * 6
    ridge = wall_top + 8.0 * math.tan(slope)

    def roof(distance, lift):
        x = distance * math.cos(slope) + lift * math.sin(slope)
        z = ridge - distance * math.sin(slope) + lift * math.cos(slope)
        return [[side * x, 2.05 * i, z, -side * 35.0, 0, 0] for side in (-1, 1) for i in range(-6, 7)]

    top = ridge + 1.05 / math.cos(slope) + 0.5
    parts["plank_blue"] = {
        "slots": roof(10.0, 0.35) + [[0, 8.3 * i, top, 0, 90, 0] for i in (-1, 0, 1)],
        "supports": [{"on": "log_cream", "drop": 0.0}, {"on": "log_brown", "drop": 4.8}, {"on": None, "drop": 8.4}],
    }
    parts["plank_red"] = {
        "slots": roof(4.0, 1.05),
        "supports": [{"on": "plank_blue", "drop": 0.0}, {"on": "log_cream", "drop": 0.8}, {"on": "log_brown", "drop": 5.6}, {"on": None, "drop": 12.0}],
    }

    # 굴뚝. 단마다 엇갈림
    chimney = []
    for level in range(12):
        z = BASE + 0.9 + 1.8 * level
        for s in (-1.3, 1.3):
            chimney.append([s, 16.0, z, 0, 90, 0] if level % 2 else [0, 16.0 + s, z, 0, 0, 0])
    parts["brick_red"] = {"slots": chimney}

    # 앞길과 둘레 디딤돌. 짚단, 굴뚝, 길 자리는 비움
    stones = [[x, sy * 2.7, BASE + 0.45, 0, 0, 0] for x in (-14.0, -19.2, -24.4) for sy in (-1, 1)]
    for quarter in range(4):
        for i in range(-2, 3):
            if (quarter == 2 and abs(i) < 2) or (quarter == 1 and i == 0):
                continue
            a = math.radians(90.0 * quarter + 15.0 * i)
            stones.append([20.3 * math.cos(a), 20.3 * math.sin(a), BASE + 0.45, 0, 0, 0])
    parts["disc"] = {"slots": stones}
    hay = []
    for (x, y), count in zip(((-14.0, -14.6), (-14.0, 14.6), (14.0, -14.6), (14.0, 14.6)), (7, 7, 6, 6)):
        hay += [[x, y, BASE + 0.45 + 0.9 * i, 0, 0, 0] for i in range(count)]
    parts["disc_yellow"] = {"slots": hay}

    # 둘레 나무. 다섯 그루씩 묶고 사이는 잔디로 비움
    trees = []
    for center in (-140.0, -76.0, -14.0, 44.0, 112.0):
        trees += [(28.0, center + 9.4 * i) for i in (-1, 0, 1)] + [(24.4, center + 9.8 * i) for i in (-0.5, 0.5)]

    def tree(z):
        return [[d * math.cos(math.radians(a)), d * math.sin(math.radians(a)), z, 0, 40.0 * i, 0] for i, (d, a) in enumerate(trees)]

    parts["barrel_brown"] = {"slots": tree(BASE + 1.5)}
    parts["cone_green"] = {"slots": tree(BASE + 5.5), "supports": [{"on": "barrel_brown", "drop": 0.0}, {"on": None, "drop": 3.0}]}
    parts["cone_orange"] = {
        "slots": tree(BASE + 8.0),
        "supports": [{"on": "cone_green", "drop": 0.0}, {"on": "barrel_brown", "drop": 2.5}, {"on": None, "drop": 5.5}],
    }

    # 벽을 따라 덤불과 열매
    bushes = [(-10.1, y) for y in (-11, -8, -5, 5, 8, 11)] + [(10.1, -10.5 + 3.0 * i) for i in range(8)]
    bushes += [(x, -14.0) for x in (-6, -3, 0, 3, 6)] + [(-6.5, 14.0), (6.5, 14.0)]
    bushes += [(-13.2, -6.6), (-13.2, 6.6), (13.2, -5.0), (13.2, 5.0)]
    parts["ball_green"] = {"slots": [[x, y, BASE + 1.5, 0, 0, 0] for x, y in bushes]}
    parts["ball_red"] = {
        "slots": [[x, y, BASE + 4.5, 0, 0, 0] for x, y in bushes],
        "supports": [{"on": "ball_green", "drop": 0.0}, {"on": None, "drop": 3.0}],
    }

    # 문, 창문, 대문 기둥
    white = [[-7.0, sy * 1.5, floor + 1.5 + 3.0 * i, 0, 0, 0] for i in range(2) for sy in (-1, 1)]
    white += [[sx * 7.4, sy * 8.0 + d, 8.6, 0, 0, 0] for sx in (-1, 1) for sy in (-1, 1) for d in (-1.5, 1.5)]
    white += [[d, -11.4, 8.6, 0, 0, 0] for d in (-1.5, 1.5)]
    white += [[-24.5, sy * 7.0, BASE + 1.5 + 3.0 * i, 0, 0, 0] for sy in (-1, 1) for i in range(4)]
    parts["cube_white"] = {"slots": white}
    return {"baseRadius": 31.0, "parts": parts}


def country_cabin_v2():
    """둘레 장식을 다시 놓은 개선안. 집과 부품 수는 그대로이고 확인 전에는 게임 데이터에 쓰지 않음"""
    result = country_cabin()
    parts = result["parts"]
    before = {kind: len(info["slots"]) for kind, info in parts.items()}
    flat = lambda x, y, z, yaw=0.0: [x, y, z, 0, yaw, 0]

    # 문에서 대문까지 굽은 길, 문 앞 쉼터, 짚단으로 가는 샛길
    path = [(-10.6, -2.6), (-10.6, 2.6), (-15.6, 0.4), (-20.0, 3.2), (-23.6, 7.2), (-26.0, 11.6)]
    yard = [(-15.4, -5.0), (-14.8, -10.4), (-13.8, -15.8), (-10.6, -20.2), (-5.4, -21.4)]
    back = [(-12.8, 17.4), (-8.6, 21.0), (-3.4, 22.6), (2.2, 23.4), (7.6, 22.4)]
    around = [(14.0, 9.6), (14.6, 4.4), (15.2, -0.8), (14.6, -6.0), (-20.6, -1.6), (-15.4, 6.0)]
    parts["disc"]["slots"] = [flat(x, y, BASE + 0.45, 47.0 * i) for i, (x, y) in enumerate(path + yard + back + around)]

    # 짚단은 한쪽에 모아 높이가 다른 더미로. 하나는 기대어 세움
    hay = []
    for x, y, count in ((-1.2, -26.4, 9), (4.2, -25.0, 6), (1.6, -20.0, 4), (9.0, -22.0, 3)):
        hay += [flat(x + 0.25 * math.sin(2.1 * i), y + 0.25 * math.cos(1.7 * i), BASE + 0.45 + 0.9 * i, 31.0 * i) for i in range(count)]
    hay += [flat(-6.4, -26.8, BASE + 0.45 + 0.9 * i, 20.0 * i) for i in range(before["disc_yellow"] - len(hay))]
    parts["disc_yellow"]["slots"] = hay

    # 나무. 뒤쪽 큰 숲, 오른쪽 작은 숲, 대문 옆 한 그루. 글자는 아래부터 나무통, 초록, 단풍
    spots = [
        (20.6, -14.8, "bggg"), (25.4, -11.0, "bo"), (20.4, -9.6, "bgg"), (25.8, -5.2, "bggo"), (21.0, -3.6, "bo"), (26.6, 0.6, "bggg"), (21.6, 2.2, "boo"),
        (26.0, 6.2, "bg"), (20.8, 7.8, "bgg"), (24.2, 11.8, "bggo"), (19.2, 13.4, "bo"), (15.6, -19.0, "bo"), (20.2, -20.0, "bg"),
        (14.4, 18.4, "booo"), (19.2, 19.4, "bg"), (13.0, 24.0, "bgg"), (8.0, 27.6, "bo"), (2.6, 28.4, "bggg"),
        (-18.6, 16.6, "boo"), (-15.4, 22.6, "bo"), (-20.6, 20.4, "bg"), (-9.6, 26.4, "booo"),
        (-19.4, -19.2, "boo"), (-24.2, -14.8, "bo"), (-14.4, -24.2, "bo"),
    ]
    height = {"barrel_brown": 3.0, "cone_green": 2.5, "cone_orange": 2.5}
    kind_of = {"b": "barrel_brown", "g": "cone_green", "o": "cone_orange"}
    trees = {kind: [] for kind in height}
    for i, (x, y, stack) in enumerate(spots):
        z = BASE
        for letter in stack:
            kind = kind_of[letter]
            trees[kind].append(flat(x, y, z + (1.5 if letter == "b" else 2.5), 53.0 * i))
            z += height[kind]
    # 남는 것은 나무 사이의 어린 나무
    young = [(-4.6, 27.8), (24.3, 16.0), (-23.2, 17.2), (28.0, -8.0), (16.4, -13.2)]
    for kind in ("cone_green", "cone_orange"):
        while len(trees[kind]) < before[kind]:
            x, y = young.pop(0)
            trees[kind].append(flat(x, y, BASE + 2.5, 61.0 * len(young)))
    for kind, slots in trees.items():
        parts[kind]["slots"] = slots

    # 앞뜰 텃밭 한 곳과 벽을 따라 무리 지은 덤불. 열매는 절반만 덤불 위에, 나머지는 수확해 모음
    beds = [(-19.6 - 3.3 * r, -5.8 - 3.2 * c) for r in range(2) for c in range(2)]
    wall = [(-10.2, 6.8), (-10.6, 9.9), (-10.0, 12.9), (-10.4, -6.6), (-10.0, -9.7), (-13.2, 9.2), (-13.4, 12.6)]
    side = [(12.0, -10.6), (12.2, 13.0), (10.4, 16.0), (-3.6, 18.6), (5.0, 18.8), (-6.8, 17.0), (12.0, -14.0), (6.8, -16.4), (3.6, -15.6)]
    gate = [(-28.4, 4.2), (-16.8, 13.6), (-28.6, 1.1), (-17.6, 10.6), (-10.2, -12.9)]
    bushes = beds + wall + side + gate
    parts["ball_green"]["slots"] = [flat(x, y, BASE + 1.5, 77.0 * i) for i, (x, y) in enumerate(bushes)]
    fruit = [flat(x, y, BASE + 4.5, 40.0 * i) for i, (x, y) in enumerate(beds + wall[:3] + side[3:5] + gate[:1])]
    pile = [(-21.8, -14.2), (-18.7, -14.6), (-20.4, -11.9)]
    fruit += [flat(x, y, BASE + 1.5, 70.0 * i) for i, (x, y) in enumerate(pile)] + [flat(-20.3, -13.4, BASE + 3.9, 15.0)]
    drops = [(-1.0, 25.8), (17.6, 10.2), (17.0, -9.4), (-15.0, 19.0), (-24.4, 2.2), (12.2, -17.2), (-2.0, -15.6), (16.4, 22.4), (5.6, 26.0), (9.6, 19.2), (-17.8, -23.0)]
    while len(fruit) < before["ball_red"]:
        x, y = drops.pop(0)
        fruit.append(flat(x, y, BASE + 1.5, 33.0 * len(drops)))
    parts["ball_red"]["slots"] = fruit

    # 대문 기둥은 두 단으로 낮추고 남은 돌은 길가의 낮은 담으로
    white = parts["cube_white"]["slots"][:-8]
    white += [flat(x, y, BASE + 1.5 + 3.0 * level, 40.0) for x, y in ((-28.2, 7.6), (-22.0, 13.4)) for level in range(2)]
    white += [flat(-27.4 + 0.4 * i, -1.6 - 3.3 * i, BASE + 1.5, -7.0) for i in range(4)]
    parts["cube_white"]["slots"] = white
    after = {kind: len(info["slots"]) for kind, info in parts.items()}
    assert before == after, {k: (before[k], after[k]) for k in before if before[k] != after[k]}
    return result


def clean(value):
    if isinstance(value, float):
        return round(value, 3)
    if isinstance(value, dict):
        return {k: clean(v) for k, v in value.items()}
    if isinstance(value, list):
        return [clean(v) for v in value]
    return value


def main():
    text = json.dumps({"houses": {"brick_well": clean(brick_well()), "country_cabin": clean(country_cabin())}}, ensure_ascii=False, indent=1)
    # 숫자 배열은 한 줄로
    text = re.sub(r"\[\s*(-?[\d.]+(?:,\s*-?[\d.]+)*)\s*\]", lambda m: "[" + re.sub(r"\s+", " ", m.group(1)) + "]", text)
    OUT.write_text(text + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
