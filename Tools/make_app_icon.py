"""앱 아이콘 후보와 ico 만들기. 원본은 render_app_icon.py로 렌더한 SourceAssets/Icon의 그림

사용:
  python Tools/make_app_icon.py --sheet 저장경로.png   후보 3개를 크기별로 비교하는 그림
  python Tools/make_app_icon.py --use 이름             bakery, gable, well 가운데 하나를 적용. 적용한 뒤 다시 패키징해야 exe에 들어감
"""
import argparse
import io
import struct
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "SourceAssets" / "Icon"
TARGET = ROOT / "Build" / "Windows" / "Application.ico"
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)
UMBER = (62, 42, 32)
# 이름: (바탕색, 큰 크기의 그림, 32px 이하의 그림)
STYLES = {
    "bakery": (None, "bakery", "bakery"),
    "gable": ((147, 197, 110), "gable", "gable_small"),
    "well": ((147, 197, 110), "well", "well"),
}


def draw(name, size):
    tile, large, small = STYLES[name]
    work = 1024
    art = Image.open(SOURCE / f"{small if size <= 32 else large}.png").convert("RGBA")
    art = art.crop(art.getbbox())
    # 작을수록 테두리를 굵게 해 밝은 바탕과 어두운 바탕에서 모두 보이게 함
    line = round(work * (0.7 / size if size <= 32 else 0.018))
    room = work - 2 * line if tile is None else round(work * (0.92 if size <= 32 else 0.84))
    art.thumbnail((room, room), Image.LANCZOS)
    layer = Image.new("RGBA", (work, work))
    layer.paste(art, ((work - art.width) // 2, (work - art.height) // 2))
    alpha = layer.getchannel("A")
    grown = alpha.resize((256, 256)).filter(ImageFilter.MaxFilter(2 * max(1, line // 4) + 1)).filter(ImageFilter.GaussianBlur(0.8)).resize((work, work), Image.LANCZOS)
    out = Image.new("RGBA", (work, work), (*UMBER, 0))
    if tile:
        mask = Image.new("L", (work, work))
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, work - 1, work - 1), round(work * 0.2), fill=255)
        out = Image.new("RGBA", (work, work), (*tile, 255))
    edge = Image.new("RGBA", (work, work), (*UMBER, 255))
    edge.putalpha(grown)
    out = Image.alpha_composite(Image.alpha_composite(out, edge), layer)
    if tile:
        out.putalpha(ImageChops.multiply(out.getchannel("A"), mask))
    out = out.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA")
    return out.filter(ImageFilter.UnsharpMask(0.6, 60, 0)) if size <= 32 else out


def write_ico(name):
    """크기마다 다른 구도를 쓰므로 직접 묶음"""
    blobs = []
    for size in SIZES:
        data = io.BytesIO()
        image = draw(name, size)
        if size == 256:
            image.save(data, "PNG")
            blobs.append(data.getvalue())
        else:
            # 오래된 자리에서도 읽히게 256 말고는 32비트 비트맵으로 적음
            stride = (size + 31) // 32 * 4
            mask = b"\0" * (stride * size)
            pixels = image.transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
            blobs.append(struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0) + pixels + mask)
    out, at = struct.pack("<HHH", 0, 1, len(SIZES)), 6 + 16 * len(SIZES)
    for size, blob in zip(SIZES, blobs):
        out += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(blob), at)
        at += len(blob)
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    TARGET.write_bytes(out + b"".join(blobs))
    print("적용", name, TARGET)


def sheet(path):
    """왼쪽은 실제 크기, 아래는 16px과 32px를 확대한 모습. 밝은 바탕과 어두운 바탕"""
    out = Image.new("RGB", (1560, 1240), (255, 255, 255))
    pen = ImageDraw.Draw(out)
    for column, name in enumerate(STYLES):
        for row, back in enumerate(((243, 243, 243), (32, 32, 32))):
            x, y = 520 * column, 620 * row
            pen.rectangle((x, y, x + 519, y + 619), fill=back)
            big = draw(name, 256)
            out.paste(big, (x + 20, y + 40), big)
            top = y + 40
            for size in (64, 48, 32, 24, 16):
                icon = draw(name, size)
                out.paste(icon, (x + 310, top), icon)
                top += size + 14
            for i, size in enumerate((16, 32)):
                icon = draw(name, size).resize((224, 224), Image.NEAREST)
                out.paste(icon, (x + 20 + 244 * i, y + 350), icon)
            if row == 0:
                pen.text((x + 20, y + 8), f"{column + 1}. {name}", fill=(0, 0, 0), font_size=24)
    out.save(path)


parser = argparse.ArgumentParser()
parser.add_argument("--sheet")
parser.add_argument("--use", choices=STYLES)
args = parser.parse_args()
if args.sheet:
    sheet(args.sheet)
if args.use:
    write_ico(args.use)
