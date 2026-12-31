"""견본 렌더. 사용: blender --background --factory-startup --python 이파일 -- 종류 저장경로 [초안]

종류: brick_before, brick_after, materials, palette, parts, house, house_game, house_view, house_screen
house_view는 게임 카메라와 같은 위치에서 집만 확대하고 house_screen은 게임 화면 전체 구도. --yaw=각도로 집과 받침을 돌림
같은 종류는 카메라와 조명이 항상 같음. 이미 있는 파일은 덮어쓰지 않음
"""
import json
import math
import sys
from pathlib import Path

import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bakery_layout
import mdl_parts as mp


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.preferences.addon_enable(module="io_scene_fbx")
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    import addon_utils
    addon_utils.enable("cycles")
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "OPTIX"
    prefs.get_devices()
    for device in prefs.devices:
        device.use = device.type == "OPTIX"
    scene.cycles.device = "GPU"
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    return scene


def lamp(kind, at, target, energy, color, size, name):
    data = bpy.data.lights.new(name, kind)
    data.energy, data.color = energy, color
    if kind == "SPOT":
        data.spot_size, data.spot_blend, data.shadow_soft_size = math.radians(95), 0.7, size
    else:
        data.size = size
    obj = bpy.data.objects.new(name, data)
    obj.location = at
    obj.rotation_euler = (Vector(target) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(obj)


def stage(radius, bench=True):
    """저녁 스탠드 조명과 작업대. radius는 보이는 물건의 크기"""
    world = bpy.data.worlds.new("Evening")
    bpy.context.scene.world = world
    world.use_nodes = True
    back = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    back.inputs[0].default_value, back.inputs[1].default_value = (0.32, 0.42, 0.62, 1), 0.8
    r = radius
    lamp("SPOT", (-1.5 * r, 1.9 * r, 2.9 * r), (0, 0, 0), 430 * r * r, (1.0, 0.76, 0.50), 0.22 * r, "Stand")
    lamp("AREA", (-2.2 * r, -2.4 * r, 1.7 * r), (0, 0, 0.1 * r), 26 * r * r, (0.66, 0.78, 1.0), 2.2 * r, "Window")
    if bench:
        s = mp.Shape(40)
        for i in range(-6, 7):
            s.box((r * 14, r * 1.004, 1.0), (0, i * r, -0.5), "Wood_brown", 0.012 * r, 2)
        place(s.build("Bench", (r * 14, r * 12.98, 1.0)), Matrix.Translation((0, 0, -0.5)))


def place(mesh, matrix):
    obj = bpy.data.objects.new(mesh.name, mesh)
    obj.matrix_world = matrix
    bpy.context.scene.collection.objects.link(obj)
    return obj


def camera(at, target, lens):
    data = bpy.data.cameras.new("Cam")
    data.lens, data.clip_end = lens, 5000
    obj = bpy.data.objects.new("Cam", data)
    obj.location = at
    obj.rotation_euler = (Vector(target) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.scene.camera = obj
    return data


def unreal_matrix(slot):
    """언리얼 위치와 회전을 블렌더 좌표로. y축을 뒤집음"""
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


def shot_brick(after):
    stage(5)
    if after:
        mesh = mp.BAKERY["brick_m"][1]("brick_m")
    else:
        # 지금 게임에 있는 기본 상자와 단색
        bpy.ops.mesh.primitive_cube_add(size=1)
        mesh = bpy.context.object.data
        mesh.transform(Matrix.Diagonal((5.0, 2.6, 1.8, 1)))
        bpy.data.objects.remove(bpy.context.object)
        mat = bpy.data.materials.new("Flat")
        mat.use_nodes = True
        bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        bsdf.inputs["Base Color"].default_value = (*mp.linear(mp.PALETTE["red"]), 1)
        bsdf.inputs["Roughness"].default_value = 0.65
        mesh.materials.append(mat)
    h = 0.8 if after else 0.9
    place(mesh, Matrix.Translation((-0.4, 0.6, h)) @ Matrix.Rotation(math.radians(24), 4, "Z"))
    place(mesh, Matrix.Translation((2.9, -2.6, h)) @ Matrix.Rotation(math.radians(-38), 4, "Z"))
    place(mesh, Matrix.Translation((-3.6, -2.4, 1.35)) @ Matrix.Rotation(math.radians(75), 4, "Z") @ Matrix.Rotation(math.radians(90), 4, "X"))
    camera((-1.5, -21, 14.5), (-0.4, -0.9, 0.7), 62)


def shot_materials():
    stage(12)
    pairs = ["Wood_brown", "Brick_red", "Clay_cream", "Glass_sky", "Metal_gold", "Stone_stone", "Cloth_tan", "Plant_green"]
    for i, name in enumerate(pairs):
        x, y = (i % 4 - 1.5) * 7.2, (0.5 - i // 4) * 7.6
        s = mp.Shape(50 + i)
        s.pillow((4.4, 4.4, 4.4), name, 2.0, 40, 24)
        place(s.build("Ball", (4.4, 4.4, 4.4)), Matrix.Translation((x - 0.9, y + 0.6, 2.2)))
        s = mp.Shape(70 + i)
        s.box((3.4, 2.4, 1.4), material=name, bevel=0.2, segments=3)
        place(s.build("Block", (3.4, 2.4, 1.4)), Matrix.Translation((x + 1.5, y - 2.2, 0.7)) @ Matrix.Rotation(0.35, 4, "Z"))
    camera((0, -42, 31), (0, -0.6, 0.6), 56)


def shot_palette():
    stage(14)
    for i, name in enumerate(mp.PALETTE):
        x, y = (i % 8 - 3.5) * 4.6, (1 - i // 8) * 4.6
        s = mp.Shape(100 + i)
        s.box((3.6, 3.6, 1.6), material=f"Clay_{name}", bevel=0.35, segments=4)
        place(s.build("Swatch", (3.6, 3.6, 1.6)), Matrix.Translation((x, y, 0.8)))
    camera((0, -30, 42), (0, -0.4, 0.5), 43)


def shot_parts():
    stage(18)
    for i, (name, (size, make)) in enumerate(mp.BAKERY.items()):
        x, y = (i % 5 - 2) * 10.4, (1.5 - i // 5) * 8.2
        upright = name.startswith("window")
        place(make(name), Matrix.Translation((x, y, size[2] / 2)) @ Matrix.Rotation(math.radians(-14 if upright else 22), 4, "Z"))
    camera((0, -54, 52), (0, -0.4, 0.5), 47)


def game_camera(zoom):
    """게임의 카메라. 집을 원점으로 옮긴 위치이고 값은 MdlWorkbenchPawn과 MdlGameMode에서 가져옴"""
    pitch, fov, distance, focus, house = 60.0, 35.0, 375.0, (16.0, 0.0), (-6.0, -72.0)
    fx, fy = focus[0] - house[0], -(focus[1] - house[1])
    at = (fx - distance * math.cos(math.radians(pitch)), fy, distance * math.sin(math.radians(pitch)))
    data = camera(at, (fx, fy, 0), 18.0 / math.tan(math.radians(fov / 2)))
    if zoom > 1:
        # 위치와 방향은 그대로 두고 화면 일부만 확대
        scene = bpy.context.scene
        bpy.context.view_layer.update()
        spot = world_to_camera_view(scene, scene.camera, Vector((0, 0, 9)))
        data.lens *= zoom
        data.shift_x = zoom * (spot.x - 0.5)
        data.shift_y = zoom * (spot.y - 0.5) * scene.render.resolution_y / scene.render.resolution_x


def shot_house(view, yaw=0.0):
    stage(32)
    s = mp.Shape(41)
    s.lathe([(0, 0), (32, 0), (32.6, 0.2), (32.6, 0.45), (32.2, 0.6), (0, 0.6)], "Plant_olive", 96)
    place(s.build("Base", (65.2, 65.2, 0.6)), Matrix.Translation((0, 0, 0.3)))
    count = 0
    # 언리얼의 yaw는 블렌더와 도는 방향이 반대
    turn = Matrix.Rotation(math.radians(-yaw), 4, "Z")
    for kind, slots in bakery_layout.bakery().items():
        mesh = mp.BAKERY[kind][1](kind)
        for slot in slots:
            place(mesh, turn @ unreal_matrix(slot))
            count += 1
    print("PARTS", count)
    # 창 안의 불빛
    for name in ("Glass_sky",):
        bsdf = next(n for n in bpy.data.materials[name].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        bsdf.inputs["Emission Strength"].default_value = 2.2
    if view in ("view", "screen"):
        game_camera(2.5 if view == "view" else 1.0)
    elif view == "game":
        # 게임 카메라처럼 높은 곳에서
        camera((-105, 0, 165), (1, 0, 6), 58)
    else:
        camera((-124, 66, 84), (0, 0, 13), 57)


def report():
    for name, (size, make) in mp.BAKERY.items():
        mesh = make(name)
        dims = [round(max(v.co[i] for v in mesh.vertices) - min(v.co[i] for v in mesh.vertices), 4) for i in range(3)]
        print("TRI", name, len(mesh.polygons), dims, [m.name for m in mesh.materials])


def export(out, name):
    """부품 하나를 언리얼용 FBX로"""
    out.parent.mkdir(parents=True, exist_ok=True)
    obj = place(mp.BAKERY[name][1](name), Matrix())
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(out), use_selection=True, object_types={"MESH"}, mesh_smooth_type="FACE", use_tspace=True, add_leaf_bones=False, bake_anim=False)
    print("EXPORT", out)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    yaw = sum(float(a[6:]) for a in args if a.startswith("--yaw="))
    args = [a for a in args if not a.startswith("--yaw=")]
    kind, out = args[0], Path(args[1]).resolve() if len(args) > 1 else None
    draft = len(args) > 2
    scene = reset()
    if kind == "report":
        return report()
    if kind == "export":
        return export(out, args[2])
    if out.exists():
        raise SystemExit(f"이미 있는 파일: {out}")
    # 게임 카메라는 화면 비율까지 맞춤
    full = (1920, 1080) if kind in ("house_view", "house_screen") else (1920, 1200)
    scene.render.resolution_x, scene.render.resolution_y = (full[0] * 11 // 20, full[1] * 11 // 20) if draft else full
    {
        "brick_before": lambda: shot_brick(False), "brick_after": lambda: shot_brick(True),
        "materials": shot_materials, "palette": shot_palette, "parts": shot_parts,
        "house": lambda: shot_house("front"), "house_game": lambda: shot_house("game", yaw),
        "house_view": lambda: shot_house("view", yaw), "house_screen": lambda: shot_house("screen", yaw),
    }[kind]()
    scene.cycles.samples = 48 if draft else 144
    scene.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)


main()
