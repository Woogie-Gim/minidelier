"""앱 아이콘 후보 렌더. 배경은 투명. 사용: blender --background --factory-startup --python 이파일 -- 저장폴더 [후보이름]

게임에 놓인 부품 배치에서 건물만 남김. 작은 크기에서 뭉개지는 장식은 뺌
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import houses
import mdl_parts as mp
import world_parts

SMALL = {"crate", "bush", "pot", "loaf", "bun", "sack", "paver_s", "paver_m"}


def bakery(kind, x, y, z):
    return kind not in SMALL and -7 < x < 17 and abs(y) < 16


def well(kind, x, y, z):
    return math.hypot(x, y) < 13.5 and not kind.startswith(("tree", "lamp", "barrel", "disc", "stone_disc"))


def upper(kind, x, y, z):
    """지붕과 위층만. 16px에서 색 덩어리 세 개로 보이게 함"""
    return bakery(kind, x, y, z) and z > 13 and not kind.startswith(("awning", "shutter"))


# 이름: (집, 남길 부품, 카메라가 있는 방향)
VIEWS = {
    "bakery": ("alley_bakery", bakery, (-1.0, -0.62, 0.52)),
    "gable": ("alley_bakery", bakery, (-0.42, -1.0, 0.34)),
    "gable_small": ("alley_bakery", upper, (-0.62, -1.0, 0.5)),
    "well": ("brick_well", well, (-1.0, -0.38, 0.52)),
}


def unreal_matrix(slot):
    """언리얼 위치와 회전을 블렌더 좌표로. render_samples.py와 같음"""
    x, y, z, pitch, yaw, roll = slot
    sp, cp = math.sin(math.radians(pitch)), math.cos(math.radians(pitch))
    sy, cy = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    sr, cr = math.sin(math.radians(roll)), math.cos(math.radians(roll))
    axes = Matrix((
        (cp * cy, sr * sp * cy - cr * sy, -(cr * sp * cy + sr * sy)),
        (cp * sy, sr * sp * sy + cr * cy, cy * sr - cr * sp * sy),
        (sp, -sr * cp, cr * cp)))
    flip = Matrix.Diagonal((1, -1, 1))
    return Matrix.Translation((x, -y, z)) @ (flip @ axes @ flip).to_4x4()


def sun(scene, way, energy, color, angle):
    light = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    light.data.energy, light.data.color, light.data.angle = energy, color, angle
    light.rotation_euler = Vector(way).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(light)


def render(name, out):
    house, keep, way = VIEWS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.preferences.addon_enable(module="cycles")
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "OPTIX"
    prefs.get_devices()
    for device in prefs.devices:
        device.use = device.type == "OPTIX"
    scene.cycles.device = "GPU"
    scene.render.resolution_x = scene.render.resolution_y = 1024
    scene.render.film_transparent = True
    scene.cycles.samples, scene.cycles.use_denoising = 64, True
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("Icon")
    world.use_nodes = True
    back = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    back.inputs[0].default_value, back.inputs[1].default_value = (0.75, 0.8, 0.9, 1), 0.9
    scene.world = world
    way = Vector(way).normalized()
    side = way.cross(Vector((0, 0, 1)))
    # 앞면은 밝고 옆면은 어둡게 해 작은 크기에서도 면이 나뉨
    sun(scene, -way + side * 0.9 - Vector((0, 0, 0.8)), 3.6, (1, 0.9, 0.74), 0.15)
    points = []
    for kind, slots in houses.HOUSES[house]["layout"]().items():
        mesh = world_parts.PARTS[kind][1](kind)
        for slot in slots:
            if keep(kind, *slot[:3]):
                obj = bpy.data.objects.new(kind, mesh)
                obj.matrix_world = unreal_matrix(slot)
                scene.collection.objects.link(obj)
                points += [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    print("PARTS", name, len(points) // 8)
    for glass in ("Glass_sky", "Glass_yellow"):
        if glass in bpy.data.materials:
            bsdf = next(n for n in bpy.data.materials[glass].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
            bsdf.inputs["Emission Color"].default_value = (*mp.linear(mp.PALETTE["yellow"]), 1)
            bsdf.inputs["Emission Strength"].default_value = 1.2
    camera = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    camera.data.type, camera.data.clip_end = "ORTHO", 2000
    camera.rotation_euler = (-way).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(camera)
    scene.camera = camera
    turn = camera.rotation_euler.to_matrix()
    seen = [turn.inverted() @ p for p in points]
    low = [min(p[i] for p in seen) for i in range(2)]
    high = [max(p[i] for p in seen) for i in range(2)]
    middle = turn @ Vector(((low[0] + high[0]) / 2, (low[1] + high[1]) / 2, 0))
    camera.location = middle + way * 500
    camera.data.ortho_scale = 1.02 * max(high[0] - low[0], high[1] - low[1])
    scene.render.filepath = str(out / f"{name}.png")
    bpy.ops.render.render(write_still=True)


args = sys.argv[sys.argv.index("--") + 1:]
for view in args[1:] or VIEWS:
    render(view, Path(args[0]).resolve())
