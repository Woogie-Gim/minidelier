"""집 배치와 부품 정의를 게임 데이터(Content/Data)로 내보냄. 블렌더 없이 실행

바꾸는 파일: parts.json, stages.json, houses.json, strings_ko.csv의 부품과 스테이지 문구
"""
import csv
import json
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "blender"))
import cliff_layout
import houses
from layout_kit import SIZES

DATA = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / "Content" / "Data"

# 서랍 순서. 비슷한 것끼리, 짝은 나란히. 이름, 놓이는 자세, 소리
FLAT = [0, 0, 90]
LYING = [90, 0, 0]
UP = [0, 0, 0]
PARTS = {
    "brick": ("황토 벽돌", UP, "brick"), "brick_red": ("빨간 벽돌", UP, "brick"), "brick_m": ("긴 벽돌", UP, "brick"), "brick_s": ("짧은 벽돌", UP, "brick"),
    "tower_white": ("하얀 탑돌", UP, "brick"), "tower_red": ("빨간 탑돌", UP, "brick"),
    "cube": ("네모 돌", UP, "stone"), "cube_white": ("하얀 네모 돌", UP, "stone"), "rock": ("바위", UP, "stone"), "disc": ("둥근 디딤돌", UP, "stone"),
    "paver_m": ("큰 바닥돌", UP, "stone"), "paver_s": ("작은 바닥돌", UP, "stone"),
    "plaster_l": ("긴 회벽", FLAT, "clay"), "plaster_m": ("짧은 회벽", FLAT, "clay"),
    "rooftile": ("붉은 기와", UP, "tile"), "tile_f": ("암키와", UP, "tile"), "tile_m": ("수키와", UP, "tile"),
    "plank": ("널빤지", UP, "wood"), "plank_red": ("빨간 널빤지", UP, "wood"), "plank_blue": ("파란 널빤지", UP, "wood"),
    "timber_l": ("긴 각목", UP, "wood"), "timber_m": ("짧은 각목", UP, "wood"),
    "stick": ("막대", LYING, "wood"), "log_brown": ("갈색 통나무", LYING, "wood"), "log_cream": ("크림색 통나무", LYING, "wood"),
    "door_l": ("왼쪽 창호 문", UP, "wood"), "door_r": ("오른쪽 창호 문", UP, "wood"),
    "window_l": ("큰 창문", FLAT, "glass"), "window_m": ("작은 창문", FLAT, "glass"), "shutter": ("덧문", UP, "wood"),
    "glass_pane": ("온실 유리", UP, "glass"), "glass_crack": ("금 간 유리", UP, "glass"), "iron_bar": ("쇠 막대", UP, "metal"), "rail": ("난간", FLAT, "metal"),
    "plate_anchor": ("닻 표지판", UP, "wood"), "plate_star": ("별 표지판", UP, "wood"),
    "awning_red": ("빨간 차양", UP, "soft"), "awning_cream": ("크림색 차양", UP, "soft"),
    "lamp": ("등불", UP, "metal"), "buoy": ("구명 튜브", UP, "soft"),
    "barrel": ("나무통", UP, "wood"), "barrel_brown": ("갈색 나무통", UP, "wood"), "crate": ("나무 상자", UP, "wood"), "sack": ("자루", UP, "soft"),
    "jar": ("장독", UP, "clay"), "jar_lid": ("장독 뚜껑", UP, "clay"), "pot": ("화분", UP, "clay"), "disc_yellow": ("짚단", UP, "soft"),
    "cone": ("둥근 나무", UP, "soft"), "cone_green": ("초록 나무", UP, "soft"), "cone_orange": ("단풍 나무", UP, "soft"),
    "bush": ("꽃덤불", UP, "soft"), "ball_green": ("연두 덤불", UP, "soft"), "flower_lilac": ("라일락", UP, "soft"), "fern": ("고사리", UP, "soft"),
    "ball": ("유리 구슬등", UP, "glass"), "ball_red": ("빨간 열매", UP, "soft"), "persimmon": ("감", UP, "soft"),
    "loaf": ("긴 빵", UP, "soft"), "bun": ("둥근 빵", UP, "soft"),
}
PAIRS = {"tile_f": "tile_m", "jar": "jar_lid", "door_l": "door_r"}
MARKS = {"plate_anchor": "anchor", "plate_star": "star"}
# 기계가 구별하지 못해 손으로 넣어야 하는 부품
MANUAL = ["plate_anchor", "plate_star", "glass_pane", "glass_crack"]

# 이름, 새 규칙, 평균과 상한 시간, 서랍 줄 수, 더미 반폭
STAGES = {
    "brick_well": ("벽돌 우물", "shape", 10, 13, 1, None, "이 엽서를 읽는다면 공방의 새 주인이겠군요. 작은 우물부터 지어 보세요. 저도 처음에는 연습 삼아 이걸 지었답니다."),
    "country_cabin": ("시골 오두막", "color", 22, 28, 1, None, "어릴 적 방학이면 늘 가던 시골집이 있어요. 지금은 사라졌지만 한 번만 다시 보고 싶어요."),
    "alley_bakery": ("골목 빵집", "size", 30, 38, 2, 38, "학교 앞 골목 빵집이 지난달에 문을 닫았어요. 마지막 날 산 단팥빵이 자꾸 생각나요. 그 가게를 책상 위에 두고 싶습니다."),
    "hanok": ("마당 있는 한옥", "pair", 35, 45, 2, 40, "이사한 지 벌써 십 년인데 아이들은 아직도 마당의 감나무 이야기를 해요. 가을이면 온 가족이 감을 따던 그 집을 부탁드려요."),
    "lighthouse": ("바닷가 등대", "mark", 38, 48, 2, 44, "삼십 년 동안 등대에서 일했습니다. 이제는 불이 꺼졌지만 밤이면 습관처럼 창밖을 봅니다. 한 번만 더 불을 켜 주시겠습니까."),
    "greenhouse": ("유리 온실", "crack", 42, 54, 2, 48, "식물원이 헐리기 전에 찍은 사진 한 장을 함께 보냅니다. 금 간 유리도 버리지 말아 주세요. 모종을 덮는 데 쓰던 소중한 것이에요."),
    "cliff": ("폭포 절벽 집", "all", 48, 62, 2, 54, "폭포 소리가 들리는 절벽 위에 집 한 채를 지어 주세요. 서두르지 않아도 됩니다. 당신이라면 끝까지 지을 줄 알았습니다."),
}
RULES = {
    "shape": "모양이 같은 부품끼리 같은 서랍에 넣어요",
    "color": "모양이 같아도 색이 다르면 다른 서랍에 넣어요",
    "size": "모양과 색이 같아도 크기가 다르면 다른 서랍에 넣어요",
    "pair": "짝이 되는 두 부품은 나란한 서랍에 나눠 넣어요. 둘 다 차야 함께 닫혀요",
    "mark": "똑같아 보이는 표지판은 F 키로 뒤집어 뒷면 표식을 확인해요",
    "crack": "금이 간 유리는 골라서 다른 서랍에 넣어요",
    "all": "지금까지 배운 규칙이 모두 섞여 있어요",
}
TRAY = 15.0
ROW_GAP = 30.0


def order(kinds, columns):
    """정해진 순서로 늘어놓되 짝이 줄 끝에서 갈라지지 않게 함"""
    line = [k for k in PARTS if k in kinds]
    for i in range(len(line) - 1):
        if (i + 1) % columns == 0 and PAIRS.get(line[i]) == line[i + 1]:
            line[i - 1], line[i], line[i + 1] = line[i], line[i + 1], line[i - 1]
    return line


def turn(points, yaw):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return [[round(x * c - y * s, 2), round(x * s + y * c, 2)] for x, y in points]


def screen(x, y, z, focus, distance):
    """기본 시점에서 1920x1080 화면의 자리. 아래로 60도, 가로 시야 35도"""
    lens = math.tan(math.radians(17.5)) / 960
    ahead, down = x - focus + distance * 0.5, z - distance * math.sqrt(0.75)
    depth = ahead * 0.5 - down * math.sqrt(0.75)
    return 960 + y / depth / lens, 540 - (ahead * math.sqrt(0.75) + down * 0.5) / depth / lens


def frame(near, label, top):
    """앞끝이 화면 아래에 닿고 뒷줄 글자가 top 아래에 오는 가장 가까운 시점"""
    for distance in range(280, 700):
        focus = next(f / 10 for f in range(-1500, 1500) if screen(near, 0, 0, f / 10, distance)[1] >= 1057)
        if screen(label[0] + 1.7, 0, label[1], focus, distance)[1] >= top:
            return distance, focus
    raise ValueError("시점을 찾지 못함")


def plan(kinds, radius, rows, half):
    """집과 더미와 서랍장과 카메라 자리. 앞은 -x"""
    columns = math.ceil(kinds / rows)
    ring = radius + 6.0
    house = [round(20.0 - ring, 1), round(-(2 * ring + 4.0 + 2 * half) / 2 + ring, 1)]
    depth = min(ring - 2.0, 62.0)
    # 앞끝을 집에 맞춤. 뒤로 붙이면 높은 더미가 서랍 글자를 가림
    pile = [round(22.0 - 2 * ring + depth, 1), round((2 * ring + 4.0 + 2 * half) / 2 - half, 1)]
    pitch = {10: 15.0, 13: 14.0, 16: 13.0, 19: 12.6, 23: 12.2}[columns]
    near = 20.0 - 2 * ring
    # 뒷줄 개수 글자가 화면 위에 다 보이게. 왼쪽 위 글자판과 겹치는 너비면 그 아래로 내림
    label = (24.0 + (rows - 1) * ROW_GAP + 26.6, (rows - 1) * 8.0 + 12.1)
    distance, focus = frame(near, label, 26)
    if screen(label[0], -columns * pitch / 2, label[1], focus, distance)[0] < 375:
        distance, focus = frame(near, label, 86)
    return {
        "house": house, "pile": pile + [depth, half], "cabinet": {"rows": rows, "pitch": pitch},
        "viewDistance": distance, "viewFocus": [focus, 0.0],
    }


# 앞의 두 스테이지는 확인받은 자리를 지킴
EARLY = {
    "brick_well": {"house": [-6, -72], "pile": [-12, 12, 32, 48], "cabinet": {"rows": 1, "pitch": 15}, "viewDistance": 305, "viewFocus": [12, -10]},
    "country_cabin": {"house": [-16, -76], "pile": [-12, 12, 32, 48], "cabinet": {"rows": 1, "pitch": 15}, "viewDistance": 375, "viewFocus": [19, 0]},
}


# 점토 화풍의 빛과 색. 모든 스테이지가 함께 씀
LOOK = {
    "saturation": 1.0, "standLux": 4.2, "standColor": [1.0, 0.92, 0.82], "standSoftness": 0.05,
    "skyIntensity": 1.4, "skyColor": [1.0, 0.94, 0.86], "eveningStand": 0.55, "eveningSky": 0.7,
}


def compact(data):
    """숫자 배열은 한 줄로"""
    text = json.dumps(data, ensure_ascii=False, indent=1)
    return re.sub(r"\[\s*(-?[\d.]+(?:,\s*-?[\d.]+)*)\s*\]", lambda m: "[" + re.sub(r"\s+", " ", m[1]) + "]", text) + "\n"


def write(name, text):
    (DATA / name).write_text(text, encoding="utf-8", newline="\n")


def main():
    assert set(PARTS) == set(SIZES), set(PARTS) ^ set(SIZES)
    classes = {8.0: "large", 5.0: "medium", 3.0: "small"}
    back = {b: a for a, b in PAIRS.items()}
    parts = []
    for kind, (_, rest, sound) in PARTS.items():
        parts.append({
            "id": kind, "nameKey": "part." + kind, "mesh": f"/Game/Parts/SM_{kind}.SM_{kind}", "sizeClass": classes[max(SIZES[kind])],
            "size": list(SIZES[kind]), "rest": rest, "sound": sound, "pair": PAIRS.get(kind) or back.get(kind), "backMark": MARKS.get(kind), "manual": kind in MANUAL,
        })
    write("parts.json", compact({"sizeClasses": {"small": 3.0, "medium": 5.0, "large": 8.0}, "parts": parts}))

    stages, homes, total = [], {}, 0
    for number, (house_id, (_, rule, average, longest, rows, half, _)) in enumerate(STAGES.items(), 1):
        info = houses.HOUSES[house_id]
        slots = info["layout"]()
        kinds = order(set(slots), math.ceil(len(slots) / rows))
        yaw = info["yaw"]
        count = sum(len(v) for v in slots.values())
        total += count
        place = EARLY.get(house_id) or plan(len(kinds), info["radius"], rows, half)
        stages.append({
            "id": house_id, "number": number, "nameKey": "stage." + house_id, "postcardKey": f"stage.{house_id}.postcard",
            "rule": rule, "averageMinutes": average, "maxMinutes": longest, "houseSteps": 4 if number == 1 else 8, "pileSeed": number * 1000 + 1, **place,
            "parts": [{"id": k, "count": len(slots[k])} for k in kinds],
        })
        home = {"base": f"/Game/Houses/SM_base_{house_id}.SM_base_{house_id}", "baseRadius": info["radius"], "parts": {}}
        if house_id == "cliff":
            c = cliff_layout
            home["terrain"] = [{"height": h, "points": turn(p, yaw)} for h, p in ((c.MID, c.MIDDLE), (c.TOP, c.SUMMIT))]
            home["water"] = "/Game/Houses/SM_water_cliff.SM_water_cliff"
        for k in kinds:
            home["parts"][k] = [[*turn([s[:2]], yaw)[0], round(s[2], 2), round(s[3], 1), round((s[4] + yaw) % 360, 1), round(s[5], 1)] for s in slots[k]]
        homes[house_id] = home
        print(number, house_id, len(kinds), count, place)
    print("부품 합계", total)
    write("stages.json", compact({"look": LOOK, "stages": stages}))
    write("houses.json", compact({"houses": homes}))

    # 부품과 스테이지와 규칙 문구만 새로 쓰고 나머지는 그대로 둠
    path = DATA / "strings_ko.csv"
    keep = [row for row in csv.reader(path.open(encoding="utf-8-sig")) if row and not row[0].startswith(("part.", "stage.", "rule."))]
    new = [["part." + k, v[0]] for k, v in PARTS.items()]
    for house_id, info in STAGES.items():
        new += [["stage." + house_id, info[0]], [f"stage.{house_id}.postcard", info[-1]]]
    new += [["rule." + k, v] for k, v in RULES.items()]
    with path.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(keep[:1] + new + keep[1:])


if __name__ == "__main__":
    main()
