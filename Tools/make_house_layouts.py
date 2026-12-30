"""집 조립 배치 생성. 결과는 Content/Data/houses.json

slots는 부품 중심 위치와 자세 [x, y, z, pitch, yaw, roll]. 메시 기준이며 단위는 cm
supports는 받침 부품별 내려앉는 높이. 먼저 놓인 것 중 앞에 적힌 받침을 따름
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


def clean(value):
    if isinstance(value, float):
        return round(value, 3)
    if isinstance(value, dict):
        return {k: clean(v) for k, v in value.items()}
    if isinstance(value, list):
        return [clean(v) for v in value]
    return value


def main():
    text = json.dumps({"houses": {"brick_well": clean(brick_well())}}, ensure_ascii=False, indent=1)
    # 숫자 배열은 한 줄로
    text = re.sub(r"\[\s*(-?[\d.]+(?:,\s*-?[\d.]+)*)\s*\]", lambda m: "[" + re.sub(r"\s+", " ", m.group(1)) + "]", text)
    OUT.write_text(text + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
