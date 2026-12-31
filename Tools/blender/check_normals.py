"""뒤집힌 면 검사. 닫힌 덩어리는 부피의 부호로, 열린 덩어리는 의심되는 것만 알림

사용: blender --background --factory-startup --python 이파일
"""
import sys
from pathlib import Path

import bmesh
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_models
from mdl_parts import is_closed, islands, volume

bpy.ops.wm.read_factory_settings(use_empty=True)
bad = 0
for path, make in export_models.jobs():
    bm = bmesh.new()
    mesh = make()
    bm.from_mesh(mesh)
    for island in islands(bm):
        amount = volume(island)
        # 두께가 거의 없는 잎은 양쪽이 모두 보임
        if amount < -0.001:
            closed = is_closed(island)
            bad += closed
            normal = sum((f.normal for f in island), island[0].normal * 0) / len(island)
            print("CHECK", path, "뒤집힘" if closed else "열린 면 의심", mesh.materials[island[0].material_index].name, "면", len(island), "부피", round(amount, 3), "법선", [round(v, 2) for v in normal])
    bm.free()
print("CHECK 뒤집힌 덩어리", bad)
