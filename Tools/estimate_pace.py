"""새 가격과 완성 보너스로 살 수 있는 강화와 플레이 시간을 추정. 실제 플레이 측정이 아님

사는 순서: 살 수 있는 것 가운데 가장 싼 것부터. 코인은 부품을 넣는 만큼 들어옴
시간: 나르기, 집기, 넣기 시간을 더하고, 옛 가격의 값이 설계 평균과 같아지게 스테이지마다 비율을 맞춤
"""
import itertools
import json
import pathlib
import sys

sys.stdout.reconfigure(encoding="utf-8")
DATA = pathlib.Path(__file__).resolve().parent.parent / "Content/Data"
STAGES = json.loads((DATA / "stages.json").read_text(encoding="utf-8"))["stages"]
TOOLS = json.loads((DATA / "upgrades.json").read_text(encoding="utf-8"))["tools"]
RATE = json.loads((DATA / "tuning.json").read_text(encoding="utf-8"))["clearBonusRate"]
NEW = {t["id"]: t["costs"] for t in TOOLS}
OLD = {"palm": [30, 90, 200, 400, 700], "tweezers": [40, 120, 280, 500], "magnet": [0, 200, 460, 680],
       "magnifier": [0, 400], "tray": [0, 500, 820], "autosorter": [0, 300, 480]}
NAMES = {"palm": "손바닥", "tweezers": "핀셋", "magnet": "자석", "magnifier": "돋보기", "tray": "트레이", "autosorter": "분류기"}


def total(stage):
    counts = stage["parts"]
    return sum(counts.values()) if isinstance(counts, dict) else sum(p["count"] for p in counts)


def seconds(level, trip, pick):
    """부품 하나를 정리하는 데 걸리는 시간"""
    by = {t["id"]: t for t in TOOLS}
    hand = by["palm"]["values"][level["palm"]]
    gap = by["tweezers"]["values"][level["tweezers"]]
    # 자석은 집는 횟수를, 돋보기는 찾는 시간을, 트레이는 나르는 횟수를 줄인다고 봄
    grab = pick / (1 + level["magnet"] * 0.35) * (1 - 0.1 * level["magnifier"])
    carry = trip / hand / (1 + 0.15 * level["tray"])
    alone = by["autosorter"]["values"][level["autosorter"] - 1] / 60 if level["autosorter"] else 0
    return 1 / (1 / (carry + grab + gap) + alone)


def play(costs, rate, trip, pick):
    level = dict.fromkeys(costs, 0)
    coins, rows = 0, []
    for number, stage in enumerate(STAGES, 1):
        time, bought = 0.0, []

        def shop(at):
            nonlocal coins
            while True:
                offers = [(costs[t["id"]][level[t["id"]]], t["id"]) for t in TOOLS
                          if t["unlockStage"] <= number and level[t["id"]] < len(costs[t["id"]])
                          and ("requires" not in t or level["palm"] >= t["requires"]["level"])]
                if not offers or min(offers)[0] > coins:
                    return
                cost, tool = min(offers)
                coins -= cost
                level[tool] += 1
                bought.append((tool, level[tool], cost, at))

        shop(0)
        for part in range(1, total(stage) + 1):
            time += seconds(level, trip, pick)
            coins += 1
            shop(part)
        if number < len(STAGES):
            coins += round(total(stage) * rate)
        rows.append((time, bought, coins))
    return rows


if __name__ == "__main__":
    print("전체 비용", sum(map(sum, OLD.values())), "->", sum(map(sum, NEW.values())))
    for label, costs, rate in (("옛 가격", OLD, 0), ("새 가격과 보너스", NEW, RATE)):
        print(f"\n[{label}]")
        for stage, (_, bought, left) in zip(STAGES, play(costs, rate, 4.0, 0.9)):
            print(stage["number"], "부품", total(stage), "| 보너스", round(total(stage) * rate) if stage["number"] < 7 else 0, "| 쓴 코인", sum(b[2] for b in bought), "| 남음", left, "|",
                  ", ".join(f"{NAMES[t]} {n}({c}, {at}개째)" for t, n, c, at in bought))
    results = []
    for trip, pick in itertools.product((2.5, 4.0, 6.0), (0.5, 0.9, 1.4)):
        old, new = play(OLD, 0, trip, pick), play(NEW, RATE, trip, pick)
        results.append([s["averageMinutes"] * n[0] / o[0] for s, o, n in zip(STAGES, old, new)])
    print("\n스테이지별 추정(분) 설계 평균 -> 새 값의 범위")
    for index, stage in enumerate(STAGES):
        values = [r[index] for r in results]
        print(stage["number"], stage["averageMinutes"], "->", f"{results[4][index]:.1f} ({min(values):.1f}~{max(values):.1f})")
    sums = [sum(r) for r in results]
    print("합계", sum(s["averageMinutes"] for s in STAGES), "->", f"{sums[4]:.0f} ({min(sums):.0f}~{max(sums):.0f})")
