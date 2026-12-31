"""도구 아이콘 렌더. 배경은 투명. 사용: blender --background --factory-startup --python 이파일 -- 저장폴더"""
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import furniture

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.preferences.addon_enable(module="cycles")
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.render.resolution_x = scene.render.resolution_y = 320
scene.render.film_transparent = True
scene.cycles.samples, scene.cycles.use_denoising = 96, True
scene.view_settings.view_transform = "Standard"
world = bpy.data.worlds.new("Icon")
world.use_nodes = True
next(n for n in world.node_tree.nodes if n.type == "BACKGROUND").inputs[0].default_value = (0.55, 0.6, 0.7, 1)
scene.world = world
sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
sun.data.energy, sun.data.color, sun.data.angle = 3.4, (1, 0.86, 0.68), 0.2
sun.rotation_euler = Vector((0.45, -0.5, -0.9)).to_track_quat("-Z", "Y").to_euler()
scene.collection.objects.link(sun)
camera = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
camera.data.type, camera.data.clip_end = "ORTHO", 1000
scene.collection.objects.link(camera)
scene.camera = camera
for name in [n for n in furniture.FURNITURE if n.startswith("tool_")]:
    obj = bpy.data.objects.new(name, furniture.make(name))
    scene.collection.objects.link(obj)
    corners = [Vector(c) for c in obj.bound_box]
    middle = sum(corners, Vector()) / 8
    way = Vector((-0.62, -0.42, 1.05)).normalized()
    camera.location = middle + way * 100
    camera.rotation_euler = (-way).to_track_quat("-Z", "Y").to_euler()
    bpy.context.view_layer.update()
    seen = [camera.matrix_world.inverted() @ c for c in corners]
    camera.data.ortho_scale = 2.12 * max(max(abs(v.x), abs(v.y)) for v in seen)
    scene.render.filepath = str(out / f"T_icon_{name[5:]}.png")
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(obj)
