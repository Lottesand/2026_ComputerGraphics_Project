"""10번 방 성수동: 브이월드 3D 건물 조각(vworld3d_fetch.py) → 방 좌표 OBJ. Blender 배경 실행 (Draco 풀기를 Blender glTF 가져오기에 맡긴다)

실행: "D:/SteamLibrary/steamapps/common/Blender/blender.exe" --background --factory-startup --python tools/vworld3d_to_obj.py
읽음: Cube/Cube/assets/rooms/10/raw/vtiles/*.glb + tiles.json (RTC 가운데)
씀:   Cube/Cube/assets/rooms/10/raw/vworld/vworld.obj (+ .mtl, 텍스처 png) + ground.json (땅 높이)
좌표: Blender 로 가져온 점(z 위, 조각 RTC 기준) + RTC = 지구 중심 좌표 → 디올 성수 기준 동·북·위 → 반시계 20도·북 45m 옮긴 방 좌표
      (seongsu_export.py 와 같은 틀). 땅 높이 = 방 가운데 둘레 건물 밑바닥 높이의 중앙값 → y = 0
무리: 방 안(가운데에서 MAIN_R 안에 걸친 건물) = vw (충돌), 그 밖 = vw_bg (충돌 없음)
"""
import bpy, json, math, os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import realmap_cfg as CFG       # 방마다 설정 (--room N)
RAW = CFG.RAW
SRC, OUT = os.path.join(RAW, "vtiles"), os.path.join(RAW, "vworld")
LAT0, LON0 = CFG.LAT0, CFG.LON0
ROT, CY, MAIN_R = math.radians(CFG.ROT_DEG), CFG.CY, CFG.EXT + 13.0


def ecef(lat, lon, h):
    a, e2 = 6378137.0, 6.69437999014e-3
    la, lo = math.radians(lat), math.radians(lon)
    N = a / math.sqrt(1 - e2 * math.sin(la) ** 2)
    return np.array([(N + h) * math.cos(la) * math.cos(lo), (N + h) * math.cos(la) * math.sin(lo), (N * (1 - e2) + h) * math.sin(la)])


O = ecef(LAT0, LON0, 0.0)
la, lo = math.radians(LAT0), math.radians(LON0)
E = np.array([-math.sin(lo), math.cos(lo), 0.0])
NN = np.array([-math.sin(la) * math.cos(lo), -math.sin(la) * math.sin(lo), math.cos(la)])
U = np.array([math.cos(la) * math.cos(lo), math.cos(la) * math.sin(lo), math.sin(la)])


def to_room(P):
    d = P - O
    e, n, u = d @ E, d @ NN, d @ U
    c, s = math.cos(ROT), math.sin(ROT)
    X, Y = e * c - n * s, e * s + n * c - CY
    return np.stack([X, u, -Y], 1)


def main():
    os.makedirs(OUT, exist_ok=True)
    man = json.load(open(os.path.join(SRC, "tiles.json")))
    meshes = []          # (group, verts(n,3) room, uv per loop, tris(loop idx), image name)
    images, texmap = {}, {}
    for t in man:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        try:
            bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, t["file"]))
        except Exception as ex:
            print("import fail", t["file"], ex)
            continue
        rtc = np.array(t["rtc"], float)
        for ob in bpy.context.scene.objects:
            if ob.type != "MESH":
                continue
            me = ob.data
            me.calc_loop_triangles()
            nv = len(me.vertices)
            co = np.empty(nv * 3, np.float32); me.vertices.foreach_get("co", co)
            co = co.reshape(-1, 3).astype(np.float64)
            M = np.array(ob.matrix_world, np.float64)
            w = co @ M[:3, :3].T + M[:3, 3]
            R = to_room(w + rtc)
            uvl = me.uv_layers.active
            nl = len(me.loops)
            uv = np.zeros(nl * 2, np.float32)
            if uvl:
                uvl.data.foreach_get("uv", uv)
            uv = uv.reshape(-1, 2)
            lv = np.empty(nl, np.int32); me.loops.foreach_get("vertex_index", lv)
            ntri = len(me.loop_triangles)
            tl = np.empty(ntri * 3, np.int32); me.loop_triangles.foreach_get("loops", tl)
            tm = np.empty(ntri, np.int32); me.loop_triangles.foreach_get("material_index", tm)
            tl = tl.reshape(-1, 3)
            for mi in np.unique(tm):
                img = None
                if mi < len(me.materials) and me.materials[mi] and me.materials[mi].node_tree:
                    for nd in me.materials[mi].node_tree.nodes:
                        if nd.type == "TEX_IMAGE" and nd.image:
                            img = nd.image; break
                iname = None
                if img is not None:
                    # 진짜 텍스처는 KTX2(Basis) 라 Blender 가 못 읽고 1x1 PNG 대체 그림만 붙는다. Blender 그림 이름("Image_N", N = glTF 그림 번호)을
                    # 기록해 두고, 풀기는 tools/vworld_ktx_decode.py (브라우저 three.js KTX2Loader) 가 같은 이름 png 로 한다
                    iname = "%s_%s" % (t["file"][:-4], len(images))
                    images[iname] = iname + ".png"
                    texmap[iname] = [t["file"], me.materials[mi].name, me.name, ob.name]
                sel = tl[tm == mi]
                meshes.append((t["file"][:-4], R, lv, uv, sel, iname))
    # 땅 높이: 방 가운데 120m 안 건물마다 가장 낮은 점의 중앙값
    lows = []
    for name, R, lv, uv, sel, iname in meshes:
        v = R[np.unique(lv[sel.ravel()])]
        near = v[(np.abs(v[:, 0]) < 120) & (np.abs(v[:, 2]) < 120)]
        if len(near):
            lows.append(near[:, 1].min())
    g0 = float(np.median(lows)) if lows else 0.0
    print("ground", g0, "from", len(lows))
    json.dump({"ground": g0}, open(os.path.join(OUT, "ground.json"), "w"))
    json.dump(texmap, open(os.path.join(OUT, "texmap.json"), "w"), indent=0)
    # 방 안(vworld.obj, 텍스처 2048) 과 배경(vworld_bg.obj, 512) 을 따로: 굽는 쪽이 파일마다 텍스처 크기를 다르게 줄인다
    for fn in ("vworld.mtl", "vworld_bg.mtl"):
        with open(os.path.join(OUT, fn), "w") as fm:
            fm.write("newmtl vw_plain\n")
            for k, v in images.items():
                fm.write("newmtl %s\nmap_Kd %s\n" % (k, v))
    files = {True: open(os.path.join(OUT, "vworld.obj"), "w"), False: open(os.path.join(OUT, "vworld_bg.obj"), "w")}
    files[True].write("mtllib vworld.mtl\n"); files[False].write("mtllib vworld_bg.mtl\n")
    offs = {True: (1, 1), False: (1, 1)}
    if True:
        nmain = ntris = 0
        for name, R, lv, uv, sel, iname in meshes:
            used = np.unique(lv[sel.ravel()])
            v = R[used].copy(); v[:, 1] -= g0
            inside = bool(np.any((np.abs(v[:, 0]) < MAIN_R) & (np.abs(v[:, 2]) < MAIN_R)))
            nmain += inside
            f = files[inside]; vo, to = offs[inside]
            remap = {int(a): i for i, a in enumerate(used)}
            f.write("g %s\nusemtl %s\n" % ("vw" if inside else "vw_bg", iname or "vw_plain"))
            f.write("".join("v %.3f %.3f %.3f\n" % tuple(p) for p in v))
            loops = sel.ravel()
            f.write("".join("vt %.5f %.5f\n" % (uv[l][0], uv[l][1]) for l in loops))
            lines = []
            for j, (a, b, c) in enumerate(sel):
                ia, ib, ic = remap[int(lv[a])] + vo, remap[int(lv[b])] + vo, remap[int(lv[c])] + vo
                ta = to + j * 3
                lines.append("f %d/%d %d/%d %d/%d\n" % (ia, ta, ib, ta + 1, ic, ta + 2))
            f.write("".join(lines))
            offs[inside] = (vo + len(v), to + len(loops)); ntris += len(sel)
    for f in files.values():
        f.close()
    print("meshes %d (room %d) tris %d images %d" % (len(meshes), nmain, ntris, len(images)))


main()
