"""Overwatch GLB (tools/ow_anim_to_glb.py 결과) 를 한 클립의 한 순간 자세로 굳힌다. 엔진에 뼈대 애니메이션이 없어서 쓴다.
라이브러리로 쓴다 (tools/bake_genji.py). 단독 실행하면 클립 목록과 손목 위치(카메라 기준)를 찍는다:
  python -E tools/ow_glb_pose.py <x.glb> [뼈 이름 ...]
"""
import json, struct, sys
import numpy as np


class Glb:
    def __init__(self, path):
        f = open(path, "rb").read()
        jl = struct.unpack("<I", f[12:16])[0]
        self.g = json.loads(f[20:20 + jl])
        self.b = f[20 + jl + 8:]
        g = self.g
        self.parent = {}
        for i, n in enumerate(g["nodes"]):
            for c in n.get("children", []):
                self.parent[c] = i
        self.byname = {n.get("name"): i for i, n in enumerate(g["nodes"])}
        self.anims = {a.get("name"): a for a in g.get("animations", [])}

    def view(self, i):
        v = self.g["bufferViews"][i]
        o = v.get("byteOffset", 0)
        return self.b[o:o + v["byteLength"]], v.get("byteStride")

    def acc(self, i):
        ac = self.g["accessors"][i]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[ac["type"]]
        t = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[ac["componentType"]]
        data, stride = self.view(ac["bufferView"])
        item = np.dtype(t).itemsize * n
        arr = np.frombuffer(data, np.uint8, offset=ac.get("byteOffset", 0))
        rows = np.lib.stride_tricks.as_strided(arr, (ac["count"], item), (stride or item, 1))
        out = np.ascontiguousarray(rows).view(t).reshape(ac["count"], n)
        if ac.get("normalized") and t != "<f4":
            out = out.astype(np.float64) / float(np.iinfo(np.dtype(t)).max)
        return out.astype(np.float64)

    def image(self, mat_index, key):
        m = self.g["materials"][mat_index]
        ti = m.get("pbrMetallicRoughness", {}).get(key) if key == "baseColorTexture" else m.get(key)
        if ti is None:
            return None
        data, _ = self.view(self.g["images"][self.g["textures"][ti["index"]]["source"]]["bufferView"])
        return data

    # ---- 자세 ----
    def local_trs(self, clip=None, t=0.0):
        trs = []
        for n in self.g["nodes"]:
            trs.append([np.array(n.get("translation", [0, 0, 0]), float),
                        np.array(n.get("rotation", [0, 0, 0, 1]), float),
                        np.array(n.get("scale", [1, 1, 1]), float)])
        if clip is not None:
            a = self.anims[clip]
            for ch in a["channels"]:
                s = a["samplers"][ch["sampler"]]
                tin = self.acc(s["input"]).ravel()
                val = self.acc(s["output"])
                path = ch["target"]["path"]
                if path not in ("translation", "rotation", "scale"):
                    continue
                if s.get("interpolation") == "CUBICSPLINE":
                    val = val[1::3]
                k = int(np.clip(np.searchsorted(tin, t, side="right") - 1, 0, len(tin) - 1))
                if k + 1 < len(tin) and s.get("interpolation", "LINEAR") != "STEP":
                    u = (t - tin[k]) / max(tin[k + 1] - tin[k], 1e-9)
                    u = min(max(u, 0.0), 1.0)
                    a0, a1 = val[k], val[k + 1]
                    if path == "rotation" and np.dot(a0, a1) < 0:
                        a1 = -a1
                    v = a0 * (1 - u) + a1 * u
                    if path == "rotation":
                        v = v / np.linalg.norm(v)
                else:
                    v = val[k]
                trs[ch["target"]["node"]][{"translation": 0, "rotation": 1, "scale": 2}[path]] = v
        return trs

    def globals(self, clip=None, t=0.0):
        trs = self.local_trs(clip, t)
        G = [None] * len(self.g["nodes"])

        def mat(i):
            tr, (x, y, z, w), sc = trs[i]
            n = self.g["nodes"][i]
            if "matrix" in n:
                L = np.array(n["matrix"], float).reshape(4, 4).T
            else:
                L = np.eye(4)
                L[:3, :3] = np.array([[1 - 2*(y*y + z*z), 2*(x*y - z*w), 2*(x*z + y*w)],
                                      [2*(x*y + z*w), 1 - 2*(x*x + z*z), 2*(y*z - x*w)],
                                      [2*(x*z - y*w), 2*(y*z + x*w), 1 - 2*(x*x + y*y)]]) * sc
                L[:3, 3] = tr
            return L

        def get(i):
            if G[i] is None:
                G[i] = (get(self.parent[i]) if i in self.parent else np.eye(4)) @ mat(i)
            return G[i]
        for i in range(len(G)):
            get(i)
        return G

    def posed_meshes(self, clip=None, t=0.0):
        """[(노드 이름, 재질 번호, 위치 N×3, 법선 N×3, UV N×2, 인덱스 M)] 모두 장면(루트) 좌표"""
        G = self.globals(clip, t)
        out = []
        for ni, n in enumerate(self.g["nodes"]):
            if "mesh" not in n:
                continue
            if "skin" in n:
                sk = self.g["skins"][n["skin"]]
                ibm = self.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
                J = np.stack([G[j] @ ibm[k] for k, j in enumerate(sk["joints"])])
            for p in self.g["meshes"][n["mesh"]]["primitives"]:
                at = p["attributes"]
                pos = self.acc(at["POSITION"])
                nor = self.acc(at["NORMAL"]) if "NORMAL" in at else np.zeros_like(pos)
                uv = self.acc(at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((len(pos), 2))
                idx = self.acc(p["indices"]).ravel().astype(np.int64) if "indices" in p else np.arange(len(pos))
                if "skin" in n:
                    jt = self.acc(at["JOINTS_0"]).astype(np.int64)
                    wt = self.acc(at["WEIGHTS_0"])
                    wt = wt / np.maximum(wt.sum(1, keepdims=True), 1e-9)
                    M = np.einsum("vk,vkij->vij", wt, J[jt])
                else:
                    M = np.broadcast_to(G[ni], (len(pos), 4, 4))
                P = np.einsum("vij,vj->vi", M[:, :3, :3], pos) + M[:, :3, 3]
                Nn = np.einsum("vij,vj->vi", np.linalg.inv(M[:, :3, :3]).transpose(0, 2, 1), nor)
                Nn /= np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)
                out.append((n.get("name"), p.get("material"), P, Nn, uv, idx))
        return out


if __name__ == "__main__":
    glb = Glb(sys.argv[1])
    bones = sys.argv[2:] or ["Wrist_R", "Wrist_L"]
    cam = glb.byname["Camera"]
    for name, a in glb.anims.items():
        dur = max(glb.acc(s["input"]).max() for s in a["samplers"])
        row = []
        for t in (0.0, dur * 0.5):
            G = glb.globals(name, t)
            C = np.linalg.inv(G[cam])
            for b in bones:
                p = (C @ G[glb.byname[b]])[:3, 3]
                row.append("%s(%5.2f %5.2f %5.2f)" % (b[-1], *p))
        print(name, "%.2f" % dur, " ".join(row))
