"""집 렌더를 빛바랜 수채 엽서 그림으로. 결과는 SourceAssets/UI"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SOURCES = {
    "brick_well": "brick_well_house_view_clay_v2", "country_cabin": "country_cabin_house_view_clay_v2", "alley_bakery": "alley_bakery_house_view_clay_v1",
    "hanok": "hanok_house_view_clay_v1", "lighthouse": "lighthouse_house_view_clay_v1", "greenhouse": "greenhouse_house_view_clay_v1", "cliff": "cliff_house_view_clay_v1",
}
SIZE = (1056, 594)


def blur(field, radius):
    image = Image.fromarray(np.uint8(np.clip(field, 0, 1) * 255))
    return np.asarray(image.filter(ImageFilter.GaussianBlur(radius)), dtype=float) / 255


def paint(name, file):
    rng = np.random.default_rng(len(name))
    image = Image.open(ROOT / "Docs" / "renders" / f"{file}.png").convert("RGB").resize(SIZE, Image.LANCZOS)
    for size in (7, 5):
        image = image.filter(ImageFilter.ModeFilter(size))
    color = np.asarray(image.filter(ImageFilter.GaussianBlur(0.8)), dtype=float) / 255
    # 밝게 올리고 색을 빼서 오래된 인쇄물처럼
    color = np.clip(color * 1.35, 0, 1) ** 0.72
    grey = color.mean(axis=2, keepdims=True)
    color = grey + (color - grey) * 0.78
    paper = np.array([0.96, 0.91, 0.80])
    noise = rng.random((SIZE[1], SIZE[0]))
    wash = blur(noise, 26)
    wash = (wash - wash.min()) / np.ptp(wash)
    grain = blur(noise, 1.2) - 0.5
    amount = 0.80 + 0.16 * wash[..., None] + 0.25 * grain[..., None]
    result = paper * (1 - amount) + color * paper * amount
    # 물감이 마른 가장자리 선
    line = np.asarray(image.convert("L").filter(ImageFilter.FIND_EDGES).filter(ImageFilter.GaussianBlur(0.7)), dtype=float) / 255
    result *= 1 - 0.55 * np.clip(line[..., None] * 1.6, 0, 1)
    # 가장자리는 종이로 번짐
    y, x = np.mgrid[0:SIZE[1], 0:SIZE[0]]
    edge = np.minimum(np.minimum(x, SIZE[0] - 1 - x), np.minimum(y, SIZE[1] - 1 - y)) + 46 * (wash - 0.5)
    fade = np.clip((edge - 6) / 34, 0, 1)[..., None]
    result = paper * (1 - fade) + result * fade
    Image.fromarray(np.uint8(np.clip(result, 0, 1) * 255)).save(ROOT / "SourceAssets" / "UI" / f"T_postcard_{name}.png")


for item in SOURCES.items():
    paint(*item)
