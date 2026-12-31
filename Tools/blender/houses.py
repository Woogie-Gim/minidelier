"""집 7채의 배치와 화면 정보. 게임 데이터와 렌더가 함께 씀

view는 [카메라 거리, 초점 x, 초점 y], place는 작업대에서 집의 위치, high는 렌더에서 가운데로 둘 높이
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bakery_layout
import cliff_layout
import greenhouse_layout
import hanok_layout
import lighthouse_layout
import make_house_layouts


def early(make):
    """스테이지 1, 2의 배치. 자리만 꺼냄"""
    return lambda: {kind: info["slots"] for kind, info in make()["parts"].items()}


HOUSES = {
    "brick_well": {"layout": early(make_house_layouts.brick_well), "radius": 22.0, "yaw": 0.0, "view": (305, 12, -10), "place": (-6, -72), "high": 9},
    "country_cabin": {"layout": early(make_house_layouts.country_cabin), "radius": 31.0, "yaw": 35.0, "view": (375, 16, 0), "place": (-6, -72), "high": 9},
    "alley_bakery": {"layout": bakery_layout.bakery, "radius": 32.0, "yaw": bakery_layout.YAW, "view": (375, 16, 0), "place": (-6, -72), "high": 9},
    "hanok": {"layout": hanok_layout.layout, "radius": hanok_layout.RADIUS, "yaw": 35.0, "view": (390, 18, 2), "place": (-6, -76), "high": 6},
    "lighthouse": {"layout": lighthouse_layout.layout, "radius": lighthouse_layout.RADIUS, "yaw": 35.0, "view": (410, 20, 4), "place": (-8, -80), "high": 20},
    "greenhouse": {"layout": greenhouse_layout.layout, "radius": greenhouse_layout.RADIUS, "yaw": 35.0, "view": (440, 20, 4), "place": (-6, -90), "high": 10},
    "cliff": {"layout": cliff_layout.layout, "radius": cliff_layout.RADIUS, "yaw": 35.0, "view": (510, 24, 4), "place": (-2, -110), "high": 26},
}
