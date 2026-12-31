"""부품 모델 생성. 단위는 cm이고 가장 긴 변이 x축, 원점은 상자 가운데

재질 이름은 "바탕_색". 모서리를 둥글게 하고 손으로 만든 듯한 작은 어긋남을 넣음
"""
import json
import math
import random
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector, noise

ROOT = Path(__file__).resolve().parent.parent.parent
TEXTURES = ROOT / "SourceAssets" / "Textures"
PALETTE = json.loads((ROOT / "Tools" / "palette24.json").read_text(encoding="utf-8"))
TILE = 8.0
# 점토 화풍. 모든 상자의 모서리를 이만큼 더 굴림
SOFT = 1.7


def linear(code):
    values = [int(code[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in values]


def get_material(name):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    base, color = name.split("_")
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")

    def image(suffix):
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(TEXTURES / f"T_{base}_{suffix}.png"), check_existing=True)
        node.image.colorspace_settings.name = "Non-Color"
        split = nodes.new("ShaderNodeSeparateColor")
        links.new(node.outputs["Color"], split.inputs["Color"])
        return split

    masks, bumps = image("M"), image("N")
    # 부품마다 밝기를 조금씩 다르게
    info = nodes.new("ShaderNodeObjectInfo")
    vary = nodes.new("ShaderNodeMapRange")
    vary.inputs["To Min"].default_value, vary.inputs["To Max"].default_value = 1.92, 2.04
    links.new(info.outputs["Random"], vary.inputs["Value"])
    amount = nodes.new("ShaderNodeMath")
    amount.operation = "MULTIPLY"
    links.new(masks.outputs["Red"], amount.inputs[0])
    links.new(vary.outputs["Result"], amount.inputs[1])
    tint = nodes.new("ShaderNodeVectorMath")
    tint.operation = "SCALE"
    tint.inputs[0].default_value = linear(PALETTE[color])
    links.new(amount.outputs[0], tint.inputs["Scale"])
    links.new(tint.outputs[0], bsdf.inputs["Base Color"])
    links.new(masks.outputs["Green"], bsdf.inputs["Roughness"])

    # 언리얼 방식의 노멀을 블렌더 방식으로
    flip = nodes.new("ShaderNodeMath")
    flip.operation = "SUBTRACT"
    flip.inputs[0].default_value = 1.0
    links.new(bumps.outputs["Green"], flip.inputs[1])
    join = nodes.new("ShaderNodeCombineColor")
    links.new(bumps.outputs["Red"], join.inputs["Red"])
    links.new(flip.outputs[0], join.inputs["Green"])
    links.new(bumps.outputs["Blue"], join.inputs["Blue"])
    normal = nodes.new("ShaderNodeNormalMap")
    links.new(join.outputs["Color"], normal.inputs["Color"])
    links.new(normal.outputs["Normal"], bsdf.inputs["Normal"])

    if base == "Metal":
        bsdf.inputs["Metallic"].default_value = 1.0
    if base == "Glass":
        bsdf.inputs["Coat Weight"].default_value = 0.6
        bsdf.inputs["Emission Color"].default_value = (*linear("#FFB54D"), 1)
        bsdf.inputs["Emission Strength"].default_value = 0.0
    if name == "Glass_mint":
        # 온실 유리만 안이 비쳐 보임
        bsdf.inputs["Alpha"].default_value = 0.42
    if base in ("Cloth", "Plant"):
        bsdf.inputs["Sheen Weight"].default_value = 0.25
    return mat


class Shape:
    """조각을 모아 부품 하나를 만듦"""

    def __init__(self, seed=1):
        self.bm = bmesh.new()
        self.slots = []
        self.random = random.Random(seed)

    def _finish(self, verts, material, smooth=True):
        if material not in self.slots:
            self.slots.append(material)
        index = self.slots.index(material)
        chosen = set(verts)
        for face in self.bm.faces:
            if face.verts[0] in chosen and all(v in chosen for v in face.verts):
                face.material_index = index
                face.smooth = smooth
        return verts

    def paint(self, material, where):
        """가운데 점이 조건에 맞는 면의 재질을 바꿈"""
        if material not in self.slots:
            self.slots.append(material)
        for face in self.bm.faces:
            if where(face.calc_center_median()):
                face.material_index = self.slots.index(material)

    def box(self, size, at=(0, 0, 0), material="Wood_brown", bevel=0.12, segments=2, rot=(0, 0, 0), wobble=0.0, cuts=0):
        """모서리가 둥근 상자. wobble은 면을 흔드는 폭"""
        bevel = min(bevel * SOFT, 0.34 * min(size))
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=1.0, matrix=Matrix.Diagonal((*size, 1)))
        if cuts:
            longest = max(range(3), key=lambda i: size[i])
            edges = [e for e in part.edges if abs((e.verts[0].co - e.verts[1].co)[longest]) > size[longest] * 0.5]
            bmesh.ops.subdivide_edges(part, edges=edges, cuts=cuts, use_grid_fill=True)
        sharp = [e for e in part.edges if e.calc_face_angle(0) > 0.6]
        if wobble:
            for v in part.verts:
                v.co += Vector(self.random.uniform(-wobble, wobble) for _ in range(3))
        bmesh.ops.bevel(part, geom=sharp, offset=bevel, segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
        return self._merge(part, material, at, rot)

    def _merge(self, part, material, at=(0, 0, 0), rot=(0, 0, 0)):
        bmesh.ops.transform(part, matrix=Matrix.Translation(at) @ Euler([math.radians(a) for a in rot]).to_matrix().to_4x4(), verts=part.verts)
        table = {v: self.bm.verts.new(v.co) for v in part.verts}
        for face in part.faces:
            self.bm.faces.new([table[v] for v in face.verts])
        part.free()
        return self._finish(list(table.values()), material)

    def lathe(self, profile, material, sides=16, at=(0, 0, 0)):
        """(반지름, 높이) 목록을 돌려 만든 모양"""
        part = bmesh.new()
        rings = []
        for radius, z in profile:
            if radius <= 0:
                rings.append([part.verts.new((0, 0, z))])
            else:
                rings.append([part.verts.new((radius * math.cos(math.tau * i / sides), radius * math.sin(math.tau * i / sides), z)) for i in range(sides)])
        for a, b in zip(rings, rings[1:]):
            for i in range(sides):
                j = (i + 1) % sides
                face = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
                part.faces.new(list(dict.fromkeys(face)))
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        return self._merge(part, material, at)

    def pillow(self, size, material, power=2.6, u=18, v=10, at=(0, 0, 0), shape=None):
        """모서리가 뭉근한 덩어리. shape로 점을 움직임"""
        part = bmesh.new()
        bmesh.ops.create_uvsphere(part, u_segments=u, v_segments=v, radius=1.0)
        for vert in part.verts:
            # 극점이 긴 방향 끝으로 가게 눕힘
            d = Vector((vert.co.z, vert.co.y, vert.co.x))
            scale = sum(abs(c) ** power for c in d) ** (-1 / power)
            d *= scale
            if shape:
                d = shape(d)
            vert.co = Vector((d.x * size[0] / 2, d.y * size[1] / 2, d.z * size[2] / 2))
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        return self._merge(part, material, at)

    def _face_outward(self):
        """안쪽을 보는 닫힌 덩어리를 뒤집음. 게임은 한쪽 면만 그림"""
        for island in islands(self.bm):
            if is_closed(island) and volume(island) < 0:
                bmesh.ops.reverse_faces(self.bm, faces=island)

    def build(self, name, size):
        """크기를 정확히 맞추고 메시로 만듦"""
        low = Vector(min(v.co[i] for v in self.bm.verts) for i in range(3))
        high = Vector(max(v.co[i] for v in self.bm.verts) for i in range(3))
        for v in self.bm.verts:
            v.co = Vector((v.co[i] - (low[i] + high[i]) / 2) * size[i] / (high[i] - low[i]) for i in range(3))
        bmesh.ops.triangulate(self.bm, faces=self.bm.faces)
        self._face_outward()
        self.bm.normal_update()

        # 면이 향한 쪽에서 비춘 UV. 8cm마다 반복하고 결은 긴 방향
        layer = self.bm.loops.layers.uv.new("UVMap")
        shift = Vector((self.random.random(), self.random.random()))
        for face in self.bm.faces:
            n = face.normal
            axis = max(range(3), key=lambda i: abs(n[i]))
            for loop in face.loops:
                c = loop.vert.co
                uv = ((c.y, c.z), (c.x, c.z), (c.x, c.y))[axis]
                loop[layer].uv = Vector(uv) / TILE + shift + Vector((0.31, 0.17)) * axis
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        for slot in self.slots:
            mesh.materials.append(get_material(slot))

        # 넓은 면은 평평하게, 모서리만 부드럽게
        holder = bpy.data.objects.new(name + "_tmp", mesh)
        bpy.context.scene.collection.objects.link(holder)
        weight = holder.modifiers.new("Weighted", "WEIGHTED_NORMAL")
        weight.weight = 60
        final = bpy.data.meshes.new_from_object(holder.evaluated_get(bpy.context.evaluated_depsgraph_get()), preserve_all_data_layers=True, depsgraph=bpy.context.evaluated_depsgraph_get())
        bpy.data.objects.remove(holder)
        bpy.data.meshes.remove(mesh)
        final.name = name
        return final


def islands(bm):
    """이어진 면끼리 묶음"""
    bm.faces.index_update()
    seen, found = set(), []
    for first in bm.faces:
        if first.index in seen:
            continue
        seen.add(first.index)
        stack, island = [first], []
        while stack:
            face = stack.pop()
            island.append(face)
            for edge in face.edges:
                for other in edge.link_faces:
                    if other.index not in seen:
                        seen.add(other.index)
                        stack.append(other)
        found.append(island)
    return found


def is_closed(island):
    return all(len(edge.link_faces) == 2 for face in island for edge in face.edges)


def volume(island):
    """가운데에서 잰 부피. 음수면 면이 안쪽을 봄"""
    points = [v.co for face in island for v in face.verts]
    middle = sum(points, Vector()) / len(points)
    total = 0.0
    for face in island:
        v = [x.co - middle for x in face.verts]
        total += sum(v[0].dot(v[i].cross(v[i + 1])) for i in range(1, len(v) - 1)) / 6
    return total


def rounded(length, width, corner, steps=2):
    """모서리가 둥근 네모의 둘레 점. 긴 변 가운데에도 점을 둠"""
    points = []
    for quarter, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for k in range(steps + 1):
            a = math.radians(90 * (quarter + k / steps))
            points.append((sx * (length / 2 - corner) + corner * math.cos(a), sy * (width / 2 - corner) + corner * math.sin(a)))
        if quarter % 2 == 0:
            points.append((0.0, sy * width / 2))
    return points


def brick(size, seed, material="Brick_red"):
    """구운 벽돌. 모서리는 또렷하고 위아래에 움푹한 자리와 구멍이 있음"""
    def make(name):
        s = Shape(seed)
        long, wide, tall = size
        half, edge = tall / 2, 0.11
        frog, deep = min(0.52, wide * 0.21), 0.2
        # (안으로 들어간 폭, 높이, 모서리 반지름)
        outline = [(frog + 0.14, half - deep, 0.24), (frog, half - 0.05, 0.32), (frog - 0.07, half, 0.36), (edge, half, 0.12), (0.03, half - 0.04, 0.17), (0.0, half - edge, 0.18)]
        outline += [(i, -z, c) for i, z, c in reversed(outline)]
        part = bmesh.new()
        shift = Vector((seed * 3.1, seed * 1.7, seed))
        rings = []
        for inset, z, corner in outline:
            ring = []
            for x, y in rounded(long - 2 * inset, wide - 2 * inset, corner):
                v = Vector((x, y, z))
                # 손으로 찍어 낸 듯 면만 살짝 어긋남
                v += 0.07 * Vector((noise.noise(v * 0.7 + shift), noise.noise(v * 0.7 + shift + Vector((9, 0, 0))), 0.4 * noise.noise(v * 0.7 + shift + Vector((0, 9, 0)))))
                ring.append(part.verts.new(v))
            rings.append(ring)
        n = len(rings[0])
        for a, b in zip(rings, rings[1:]):
            for i in range(n):
                part.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
        part.faces.new(rings[0])
        part.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        s._merge(part, material)
        # 움푹한 자리의 구멍. 짙은 점토를 눌러 넣은 모양
        spots = (-1.15, 0.0, 1.15) if long > 4 else (-0.5, 0.5)
        for side in (-1, 1):
            z = side * (half - deep + 0.03)
            for x in spots:
                hole = bmesh.new()
                ring = [hole.verts.new((x + 0.32 * math.cos(math.tau * i / 10), side * 0.32 * math.sin(math.tau * i / 10), z)) for i in range(10)]
                hole.faces.new(ring)
                s._merge(hole, "Brick_umber")
        return s.build(name, size)
    return make


def plaster(size, seed):
    def make(name):
        s = Shape(seed)
        s.box(size, material="Clay_cream", bevel=0.2, segments=3, wobble=0.03, cuts=1)
        return s.build(name, size)
    return make


def timber(size, seed):
    def make(name):
        s = Shape(seed)
        s.box(size, material="Wood_brown", bevel=0.15, segments=2, wobble=0.03, cuts=1)
        return s.build(name, size)
    return make


def rooftile(name):
    size = (5.0, 3.6, 1.1)
    s = Shape(5)
    part = bmesh.new()
    rows, cols = 4, 9
    top, bottom = [], []
    for r in range(rows + 1):
        x = (r / rows - 0.5) * 5.0
        up, down = [], []
        for c in range(cols + 1):
            t = c / cols
            y = (t - 0.5) * 3.6
            # 볼록과 오목이 이어진 기와
            z = 0.36 * math.sin(t * math.tau * 0.94 + 0.2) + 0.02 * math.sin(r * 2.0)
            up.append(part.verts.new((x, y, z + 0.17)))
            down.append(part.verts.new((x, y, z - 0.17)))
        top.append(up)
        bottom.append(down)
    for r in range(rows):
        for c in range(cols):
            part.faces.new((top[r][c], top[r + 1][c], top[r + 1][c + 1], top[r][c + 1]))
            part.faces.new((bottom[r][c], bottom[r][c + 1], bottom[r + 1][c + 1], bottom[r + 1][c]))
    for c in range(cols):
        part.faces.new((top[0][c], top[0][c + 1], bottom[0][c + 1], bottom[0][c]))
        part.faces.new((top[-1][c], bottom[-1][c], bottom[-1][c + 1], top[-1][c + 1]))
    for r in range(rows):
        part.faces.new((top[r][0], bottom[r][0], bottom[r + 1][0], top[r + 1][0]))
        part.faces.new((top[r][-1], top[r + 1][-1], bottom[r + 1][-1], bottom[r][-1]))
    bmesh.ops.recalc_face_normals(part, faces=part.faces)
    rim = [e for e in part.edges if e.calc_face_angle(0) > 1.0]
    bmesh.ops.bevel(part, geom=rim, offset=0.09, segments=1, profile=0.5, affect="EDGES", clamp_overlap=True)
    s._merge(part, "Clay_terracotta")
    return s.build(name, size)


def window(size, columns, rows):
    def make(name):
        w, d, h = size
        s = Shape(7)
        bar = 0.55 if w > 6 else 0.45
        s.box((w - bar, 0.16, h - bar), material="Glass_sky", bevel=0.03, segments=1)
        for side in (-1, 1):
            s.box((w, d, bar), (0, 0, side * (h - bar) / 2), "Wood_white", 0.1)
            s.box((bar, d * 0.94, h - bar), (side * (w - bar) / 2, 0, 0), "Wood_white", 0.1)
        for i in range(1, columns):
            s.box((0.26, d * 0.6, h - bar), (-w / 2 + w * i / columns, 0, 0), "Wood_white", 0.06, 1)
        for i in range(1, rows):
            s.box((w - bar, d * 0.6, 0.26), (0, 0, -h / 2 + h * i / rows), "Wood_white", 0.06, 1)
        return s.build(name, size)
    return make


def awning(color, seed):
    def make(name):
        size = (5.0, 2.0, 0.9)
        s = Shape(seed)
        part = bmesh.new()
        rows, cols = 8, 4
        grid = []
        for r in range(rows + 1):
            t = r / rows
            # 끝이 둥글게 늘어진 천
            x = t * 5.0
            for_z = -0.75 * max(0.0, t - 0.72) ** 1.6 * 9 + 0.12 * math.sin(math.pi * min(t / 0.72, 1))
            row = []
            for c in range(cols + 1):
                u = c / cols * 2 - 1
                end = (1 - u * u) * 0.35 if r == rows else 0
                row.append(part.verts.new((x + end * 0.4, u, for_z - end + 0.08 * (1 - u * u))))
            grid.append(row)
        faces = [part.faces.new((grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1])) for r in range(rows) for c in range(cols)]
        bmesh.ops.solidify(part, geom=faces, thickness=0.14)
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        s._merge(part, color)
        return s.build(name, size)
    return make


def shutter(name):
    size = (5.0, 2.0, 0.5)
    s = Shape(9)
    for side in (-1, 1):
        s.box((5.0, 0.36, 0.5), (0, side * 0.82, 0), "Wood_green", 0.08)
        s.box((0.4, 1.4, 0.46), (side * 2.3, 0, 0), "Wood_green", 0.08)
    s.box((0.34, 1.4, 0.44), (0, 0, 0), "Wood_green", 0.07, 1)
    for i in range(8):
        x = -1.86 + i * 0.44 + (0.64 if i > 3 else 0)
        s.box((0.5, 1.4, 0.1), (x, 0, 0), "Wood_green", 0.03, 1, rot=(0, 28, 0))
    return s.build(name, size)


def paver(size, seed):
    def make(name):
        s = Shape(seed)
        s.box(size, material="Stone_stone", bevel=0.2, segments=3, wobble=0.06, cuts=1)
        return s.build(name, size)
    return make


def loaf(name):
    size = (5.0, 2.2, 1.9)
    s = Shape(12)

    def shape(d):
        # 비스듬한 칼집 3개. 바닥은 납작하게
        if d.z > 0:
            for k in (-0.5, 0.0, 0.5):
                line = d.x - k - d.y * 0.28
                d.z -= 0.2 * math.exp(-(line / 0.075) ** 2) * max(0, 1 - abs(d.y) * 1.1)
        else:
            d.z = max(d.z, -0.55)
        return d

    s.pillow(size, "Clay_gold", 2.3, 16, 28, shape=shape)
    # 칼집 안쪽은 밝은 속살
    s.paint("Clay_cream", lambda c: c.z > 0.05 and abs(c.y) < 0.72 and min(abs(c.x / 2.5 - k - c.y / 1.1 * 0.28) for k in (-0.5, 0.0, 0.5)) < 0.062)
    return s.build(name, size)


def bun(name):
    size = (3.0, 3.0, 1.9)
    s = Shape(13)
    s.lathe([(0, 0), (1.15, 0.0), (1.42, 0.22), (1.5, 0.62), (1.4, 1.05), (1.12, 1.45), (0.68, 1.74), (0, 1.86)], "Clay_gold", 24)
    for v in s.bm.verts:
        # 윗면의 십자 칼집
        if v.co.z > 1.0:
            v.co.z -= 0.24 * max(math.exp(-(v.co.x / 0.22) ** 2), math.exp(-(v.co.y / 0.22) ** 2))
    s.paint("Clay_cream", lambda c: c.z > 1.3 and min(abs(c.x), abs(c.y)) < 0.2)
    return s.build(name, size)


def sack(name):
    size = (5.0, 3.4, 2.4)
    s = Shape(14)

    def shape(d):
        pinch = 1 - 0.32 * abs(d.x) ** 5
        n = noise.noise(d * 1.7) * 0.1
        return Vector((d.x, d.y * pinch * (1 + n), d.z * (pinch - 0.12 * abs(d.x) ** 3) * (1 + n)))

    s.pillow((4.6, 3.4, 2.4), "Cloth_tan", 2.9, 16, 14, shape=shape)
    # 꿰맨 양 끝
    for side in (-1, 1):
        s.box((0.5, 2.0, 0.34), (side * 2.28, 0, 0), "Cloth_tan", 0.12, 2)
    return s.build(name, size)


def crate(name):
    size = (5.0, 3.6, 2.2)
    s = Shape(15)
    s.box((4.7, 3.3, 0.2), (0, 0, -0.95), "Wood_tan", 0.05, 1)
    for z in (-0.55, 0.12, 0.79):
        for side in (-1, 1):
            s.box((5.0, 0.2, 0.55), (0, side * 1.7, z), "Wood_tan", 0.06, 1)
            s.box((0.2, 3.2, 0.55), (side * 2.4, 0, z), "Wood_tan", 0.06, 1)
    for x in (-1, 1):
        for y in (-1, 1):
            s.box((0.34, 0.34, 2.1), (x * 2.15, y * 1.45, 0), "Wood_tan", 0.06, 1)
    return s.build(name, size)


def pot(name):
    size = (3.0, 3.0, 2.6)
    s = Shape(16)
    s.lathe([(0, 0), (0.85, 0), (0.98, 0.1), (1.26, 1.75), (1.4, 1.8), (1.5, 1.9), (1.5, 2.45), (1.42, 2.6), (1.26, 2.6), (1.16, 2.48), (1.14, 2.1)], "Clay_terracotta", 18)
    s.lathe([(0, 2.2), (1.16, 2.12)], "Stone_umber", 18)
    return s.build(name, size)


def lumps(seed, count, height=0.24):
    """둥근 잎 뭉치가 부푼 모양"""
    tops = []
    for i in range(count):
        z = 1 - 2 * (i + 0.5) / count
        a = i * 2.399963 + seed
        tops.append(Vector((math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z)))

    def shape(d):
        near = max(d.normalized().dot(t) for t in tops)
        return d * (1 - height + height * max(0.0, (near - 0.62) / 0.38) ** 0.6)
    return shape


def bush(name):
    size = (3.0, 3.0, 2.8)
    s = Shape(17)
    s.pillow((2.9, 2.9, 2.7), "Plant_green", 2.0, 14, 10, shape=lumps(17, 11, 0.36))
    for i in range(7):
        a = i * 2.05 + 0.4
        up = 0.95 - 0.13 * i
        flat = math.sqrt(max(0, 1 - up * up))
        part = bmesh.new()
        bmesh.ops.create_icosphere(part, subdivisions=1, radius=0.25)
        s._merge(part, "Plant_pink", (1.42 * flat * math.cos(a), 1.42 * flat * math.sin(a), 1.36 * up))
    return s.build(name, size)


# 부품: (크기 등급, 크기, 만드는 함수)
BAKERY = {
    "brick_m": ((5.0, 2.4, 1.6), brick((5.0, 2.4, 1.6), 1)),
    "brick_s": ((3.0, 2.4, 1.6), brick((3.0, 2.4, 1.6), 2)),
    "plaster_l": ((8.0, 2.0, 4.0), plaster((8.0, 2.0, 4.0), 3)),
    "plaster_m": ((5.0, 2.0, 4.0), plaster((5.0, 2.0, 4.0), 4)),
    "rooftile": ((5.0, 3.6, 1.1), rooftile),
    "timber_l": ((8.0, 1.2, 1.2), timber((8.0, 1.2, 1.2), 6)),
    "timber_m": ((5.0, 1.2, 1.2), timber((5.0, 1.2, 1.2), 8)),
    "window_l": ((8.0, 0.9, 6.4), window((8.0, 0.9, 6.4), 3, 2)),
    "window_m": ((5.0, 0.9, 4.0), window((5.0, 0.9, 4.0), 2, 2)),
    "awning_red": ((5.0, 2.0, 0.9), awning("Cloth_red", 10)),
    "awning_cream": ((5.0, 2.0, 0.9), awning("Cloth_cream", 11)),
    "shutter": ((5.0, 2.0, 0.5), shutter),
    "paver_s": ((3.0, 3.0, 1.0), paver((3.0, 3.0, 1.0), 18)),
    "paver_m": ((5.0, 5.0, 1.0), paver((5.0, 5.0, 1.0), 19)),
    "loaf": ((5.0, 2.2, 1.9), loaf),
    "bun": ((3.0, 3.0, 1.9), bun),
    "sack": ((5.0, 3.4, 2.4), sack),
    "crate": ((5.0, 3.6, 2.2), crate),
    "pot": ((3.0, 3.0, 2.6), pot),
    "bush": ((3.0, 3.0, 2.8), bush),
}
