# 방 23 롯데월드 실내 컨셉 그림: 상자·기둥·풍선을 원근 투영해 SVG 로 (화가 알고리즘)
import math, sys

W, H = 1920, 1080
CAM = (-60.0, 32.0, 60.0)
TGT = (22.0, 52.0, -22.0)
FOV = math.radians(88)

def sub(a, b): return (a[0]-b[0], a[1]-b[1], a[2]-b[2])
def dot(a, b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def norm(a):
    l = math.sqrt(dot(a, a)) or 1.0
    return (a[0]/l, a[1]/l, a[2]/l)

F = norm(sub(TGT, CAM)); R = norm(cross(F, (0, 1, 0))); U = cross(R, F)
FOC = (W * 0.5) / math.tan(FOV * 0.5)

def proj(p):
    d = sub(p, CAM)
    z = dot(d, F)
    if z < 0.5: return None
    return (W*0.5 + dot(d, R)/z*FOC, H*0.5 - dot(d, U)/z*FOC, z)

polys = []   # (depth, svg)
SUN = norm((0.35, 1.0, 0.25))

def shade(col, n, p, op=1.0):
    nl = max(dot(n, SUN), 0.0)
    k = 0.62 + 0.45*nl
    dist = math.sqrt(dot(sub(p, CAM), sub(p, CAM)))
    fog = 1.0 - math.exp(-dist*0.0024)
    haze = (236, 226, 214)
    c = [min(255, col[i]*k) * (1-fog) + haze[i]*fog for i in range(3)]
    return 'rgb(%d,%d,%d)' % tuple(int(v) for v in c)

def quad(pts, col, op=1.0, stroke=None, sw=0.6):
    n = norm(cross(sub(pts[1], pts[0]), sub(pts[2], pts[0])))
    c = tuple(sum(p[i] for p in pts)/len(pts) for i in range(3))
    if dot(n, sub(CAM, c)) < 0: n = (-n[0], -n[1], -n[2])
    pp = [proj(p) for p in pts]
    if any(q is None for q in pp): return
    depth = math.sqrt(dot(sub(c, CAM), sub(c, CAM)))
    fill = shade(col, n, c)
    st = stroke or fill
    s = '<polygon points="%s" fill="%s" fill-opacity="%.2f" stroke="%s" stroke-width="%.1f" stroke-linejoin="round"/>' % (
        ' '.join('%.1f,%.1f' % (q[0], q[1]) for q in pp), fill, op, st, sw)
    polys.append((depth, s))

def box(c, s, col, op=1.0, stroke=None):
    x0, y0, z0 = c[0]-s[0]/2, c[1]-s[1]/2, c[2]-s[2]/2
    x1, y1, z1 = c[0]+s[0]/2, c[1]+s[1]/2, c[2]+s[2]/2
    v = [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)]
    for f in [(0,1,2,3),(4,5,6,7),(0,1,5,4),(3,2,6,7),(0,3,7,4),(1,2,6,5)]:
        ctr = tuple(sum(v[i][k] for i in f)/4 for k in range(3))
        n = tuple(ctr[k]-c[k] for k in range(3))
        if dot(n, sub(CAM, ctr)) <= 0: continue   # 뒷면 버림
        quad([v[i] for i in f], col, op, stroke)

def seg(a, b, w, col):   # 두 점 사이 굵기 w 짜리 막대 (카메라를 보는 납작한 띠 2장)
    d = norm(sub(b, a)); side = norm(cross(d, (0, 1, 0)) if abs(d[1]) < 0.95 else cross(d, (1, 0, 0)))
    up = cross(side, d)
    for o in (side, up):
        h = (o[0]*w/2, o[1]*w/2, o[2]*w/2)
        quad([(a[0]-h[0],a[1]-h[1],a[2]-h[2]), (b[0]-h[0],b[1]-h[1],b[2]-h[2]), (b[0]+h[0],b[1]+h[1],b[2]+h[2]), (a[0]+h[0],a[1]+h[1],a[2]+h[2])], col)

def cyl(x, z, y0, y1, r0, r1, col, n=16, stroke=None):
    for i in range(n):
        a0, a1 = 2*math.pi*i/n, 2*math.pi*(i+1)/n
        quad([(x+r0*math.cos(a0), y0, z+r0*math.sin(a0)), (x+r0*math.cos(a1), y0, z+r0*math.sin(a1)),
              (x+r1*math.cos(a1), y1, z+r1*math.sin(a1)), (x+r1*math.cos(a0), y1, z+r1*math.sin(a0))], col, stroke=stroke)
    if r1 > 0.01:
        cap = [(x+r1*math.cos(2*math.pi*i/n), y1, z+r1*math.sin(2*math.pi*i/n)) for i in range(n)]
        pp = [proj(p) for p in cap]
        if all(pp):
            d = math.sqrt(dot(sub((x, y1, z), CAM), sub((x, y1, z), CAM)))
            polys.append((d + r1, '<polygon points="%s" fill="%s"/>' % (' '.join('%.1f,%.1f' % (q[0], q[1]) for q in pp), shade(col, (0, 1, 0), (x, y1, z)))))

def balloon(c, r, cols):
    p = proj(c)
    if not p: return
    rr = r/p[2]*FOC
    d = math.sqrt(dot(sub(c, CAM), sub(c, CAM)))
    g = '<g><ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="%s"/>' % (p[0], p[1], rr, rr*1.12, shade(cols[0], (0, 0, 1), c))
    for k in range(1, 4):   # 세로 줄무늬
        g += '<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="none" stroke="%s" stroke-width="%.1f"/>' % (
            p[0], p[1], rr*(1-k*0.25), rr*1.12, shade(cols[1], (0, 0, 1), c), rr*0.12)
    g += '<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="url(#bhl)"/></g>' % (p[0]-rr*0.3, p[1]-rr*0.35, rr*0.5, rr*0.5)
    polys.append((d, g))

# ---------------- 장면 (방 좌표, 바닥 y=0, 벽 ±89.7, 천장 179.4) ----------------
HB = 89.7
CREAM, WHITE, GOLD = (238, 226, 204), (246, 243, 236), (224, 178, 82)
PASTEL = [(242, 214, 190), (236, 186, 170), (196, 222, 206), (246, 226, 160), (186, 210, 232), (232, 200, 220)]

# 바닥: 15m 타일 (화가 순서용 분할), 퍼레이드 길(사각 고리 34~46), 가운데 광장 모자이크
for i in range(-6, 6):
    for j in range(-6, 6):
        x, z = i*15+7.5, j*15+7.5
        m = max(abs(x), abs(z))
        col = (214, 120, 104) if 34 <= m <= 46 else ((226, 214, 192) if (i+j) % 2 else (218, 204, 182))
        if m < 15: col = (196, 214, 226) if (i+j) % 2 else (232, 220, 196)
        quad([(x-7.5, 0, z-7.5), (x+7.5, 0, z-7.5), (x+7.5, 0, z+7.5), (x-7.5, 0, z+7.5)], col, stroke='rgb(200,188,168)', sw=0.4)

# 네 벽 회랑: 64~89.7, 5층 (14m), 유럽풍 집 정면 + 난간 + 창
LV = [0, 14, 28, 42, 56]
for side in range(4):
    for li, y in enumerate(LV):
        for b in range(-6, 6):
            u = b*12 + 6
            def P(uu, vv, yy):   # 면 좌표 → 방 좌표 (vv = 벽에서 안쪽 거리)
                w = HB - vv
                return [(w, yy, uu), (-w, yy, -uu), (uu, yy, w), (-uu, yy, -w)][side]
            if abs(u) < 10 and 28 <= y <= 56: continue   # 벽 가운데 포털 자리
            col = PASTEL[(b*7 + li*3 + side) % 6] if li < 2 else CREAM
            fx, fy, fz = P(u, 26, y + 7)
            s = (0.6, 14, 11.6) if side < 2 else (11.6, 14, 0.6)
            box((fx, fy, fz), s, col)
            # 지붕 박공 (1층 집만)
            if li == 0:
                gx, gy, gz = P(u, 25.5, 14.6)
                box((gx, gy, gz), (s[0]+0.6, 1.2, s[2]+0.6) if side < 2 else (s[0]+0.6, 1.2, s[2]+0.6), (150, 84, 70))
            for wi in (-3, 3):   # 창 둘
                wx, wy, wz = P(u + wi, 25.6, y + (5 if li else 6))
                lit = (b + wi + li) % 3 == 0
                box((wx, wy, wz), (0.3, 3.4, 2.0) if side < 2 else (2.0, 3.4, 0.3), (255, 214, 150) if lit else (70, 80, 96))
        # 층 바닥판 + 흰 난간
        if y > 0:
            for b in range(-3, 3):
                u = b*30 + 15
                sx, sy, sz = P(u, 21, y - 0.5)
                box((sx, sy, sz), (10, 1.0, 29.6) if side < 2 else (29.6, 1.0, 10), WHITE)
                rx, ry, rz = P(u, 16.2, y + 0.6)
                box((rx, ry, rz), (0.3, 1.2, 29.6) if side < 2 else (29.6, 1.2, 0.3), (250, 250, 250), 0.85)

# 유리 돔: 계단식 고리 + 고리 사이 유리 + 갈빗대
RINGS = [(64, 70), (52, 98), (39, 122), (25, 142), (12, 156)]
def ringpts(r, y, n=8):
    return [(r*math.cos(2*math.pi*k/n + math.pi/8)*1.08, y, r*math.sin(2*math.pi*k/n + math.pi/8)*1.08) for k in range(n)]
for (r, y) in RINGS:
    pts = ringpts(r, y)
    for k in range(8): seg(pts[k], pts[(k+1) % 8], 1.6, WHITE)
for a, b in zip(RINGS, RINGS[1:]):
    pa, pb = ringpts(*a), ringpts(*b)
    for k in range(8):
        k2 = (k+1) % 8
        for t in range(3):   # 유리 칸 나눔
            f0, f1 = t/3, (t+1)/3
            L = lambda p, q, f: tuple(p[i]+(q[i]-p[i])*f for i in range(3))
            quad([L(pa[k], pa[k2], f0), L(pa[k], pa[k2], f1), L(pb[k], pb[k2], f1), L(pb[k], pb[k2], f0)], (190, 222, 238), 0.28, stroke='rgb(250,250,250)', sw=1.0)
        seg(pa[k], pb[k], 1.2, WHITE)
box((0, 160, 0), (14, 2, 14), (200, 226, 240), 0.4, stroke='rgb(250,250,250)')

# 가든스테이지 + 성 모양 무대 정면 (z = -50, +z 를 본다)
box((0, 1.5, -50), (34, 3, 14), (180, 60, 70))
box((0, 14, -57), (30, 22, 2), (240, 232, 246))
for tx, th in ((-15, 30), (15, 30), (-6, 36), (6, 36)):
    cyl(tx, -57, 0, th, 3.0, 3.0, (240, 232, 246), 12)
    cyl(tx, -57, th, th + 9, 3.6, 0.0, (70, 110, 200), 12)
box((0, 9, -55.8), (10, 12, 0.5), (60, 40, 70))

# 카멜롯 회전목마 (34, -30): 흰 말, 금 기둥, 분홍·흰 3단 지붕
KX, KZ = 20, -22
cyl(KX, KZ, 0, 1.2, 11, 11, WHITE, 24)
for k in range(16):
    a = 2*math.pi*k/16
    x, z = KX + 8*math.cos(a), KZ + 8*math.sin(a)
    seg((x, 1.2, z), (x, 10, z), 0.35, GOLD)
    box((x, 3.0 + (k % 2)*0.8, z), (1.0, 1.4, 2.2) if abs(math.cos(a)) < 0.7 else (2.2, 1.4, 1.0), (250, 250, 250))
cyl(KX, KZ, 1.2, 10.5, 2.6, 2.6, GOLD, 12)
cyl(KX, KZ, 10, 11.5, 12, 12, (236, 140, 170), 24)
cyl(KX, KZ, 11.5, 15, 12, 7, WHITE, 24)
cyl(KX, KZ, 15, 16.5, 7.5, 7.5, (236, 140, 170), 20)
cyl(KX, KZ, 16.5, 20, 7.5, 2, GOLD, 20)
cyl(KX, KZ, 20, 25, 0.5, 0.0, GOLD, 8)

# 후렌치 레볼루션: 돔 아래를 감는 궤도 + 체인 리프트 + 세로 루프 (x-y 평면)
def coaster(a):
    return (52*math.cos(a), 34 + 14*math.sin(2*a + 0.6) + 6*math.sin(5*a), 44*math.sin(a))
TRACK = (196, 32, 48)
N = 140
prev = coaster(0)
for i in range(1, N + 1):
    p = coaster(2*math.pi*i/N)
    seg(prev, p, 1.8, TRACK)
    if i % 7 == 0: seg((p[0], 0, p[2]), (p[0], p[1] - 0.9, p[2]), 0.9, WHITE)
    prev = p
LX, LY = 56, 46
prev = None
for k in range(33):
    a = 2*math.pi*k/32
    p = (LX - 10*math.sin(a), LY - 10*math.cos(a) + 10, 4 + k*0.25)
    if prev: seg(prev, p, 1.8, TRACK)
    prev = p
for c in range(4):   # 열차
    p = coaster(5.2 + c*0.045)
    box((p[0], p[1] + 1.1, p[2]), (2.4, 1.4, 2.4), (30, 60, 140) if c else GOLD)

# 열기구 여행: 천장 고리 레일 (R 30, 116m) 에 매달린 열기구 8개
RY = 116
rp = ringpts(32, RY)
for k in range(8): seg(rp[k], rp[(k+1) % 8], 1.0, GOLD)
BCOL = [((230, 70, 80), (250, 220, 120)), ((70, 140, 220), (250, 250, 250)), ((250, 190, 60), (230, 90, 70)),
        ((120, 190, 110), (250, 240, 200)), ((200, 110, 200), (250, 220, 240)), ((250, 140, 70), (250, 230, 160))]
for k in range(8):
    a = 2*math.pi*k/8
    x, z = 31*math.cos(a), 31*math.sin(a)
    seg((x, RY, z), (x, 109, z), 0.3, (120, 120, 130))
    balloon((x, 104, z), 5.0, BCOL[k % 6])
    box((x, 96.5, z), (3.0, 2.0, 3.0), (140, 96, 60))

# 모노레일 (3층 높이 28m, 회랑 앞 R 60 사각)
for side in range(4):
    for b in range(-2, 2):
        u0, u1 = b*30, (b+1)*30
        P = lambda uu: [(60, 30, uu), (-60, 30, -uu), (uu, 30, 60), (-uu, 30, -60)][side]
        seg(P(u0), P(u1), 1.4, (120, 180, 220))

# 광장 가로등·화분 (퍼레이드 길 가)
for k in range(16):
    a = 2*math.pi*k/16
    x, z = 48*math.cos(a), 48*math.sin(a)
    seg((x, 0, z), (x, 6, z), 0.35, (40, 50, 60))
    box((x, 6.4, z), (0.9, 0.9, 0.9), (255, 226, 150))

polys.sort(key=lambda t: -t[0])

# ---------------- 배치도 (오른쪽 아래, 위에서 본 그림) ----------------
def plan():
    S, X0, Y0 = 2.0, 1540, 690
    def m(x, z): return (X0 + (x + HB)*S, Y0 + (z + HB)*S)
    o = ['<g font-family="Malgun Gothic, sans-serif">']
    a, b = m(-HB, -HB)
    o.append('<rect x="%.0f" y="%.0f" width="%.0f" height="%.0f" fill="#f6eee2" stroke="#5a4a3a" stroke-width="2" opacity="0.95"/>' % (a-10, b-26, HB*2*S+20, HB*2*S+36))
    o.append('<text x="%.0f" y="%.0f" font-size="14" fill="#3a2e24">배치도 (위에서, 1칸 = 15m)</text>' % (a, b-8))
    def rect(x0, z0, x1, z1, fill, sw=0, op=1.0):
        p, q = m(x0, z0), m(x1, z1)
        o.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s" opacity="%.2f" stroke="#6a5a48" stroke-width="%.1f"/>' % (p[0], p[1], q[0]-p[0], q[1]-p[1], fill, op, sw))
    rect(-HB, -HB, HB, HB, '#e4d6c0', 1)
    rect(-46, -46, 46, 46, '#d47868'); rect(-34, -34, 34, 34, '#e8dcc6')
    rect(-27, -27, 27, 27, '#efe4d0', 0.8); rect(-8, -8, 8, 8, '#c4dbe8')
    for s in ((-HB, -HB, HB, -64), (-HB, 64, HB, HB), (-HB, -64, -64, 64), (64, -64, HB, 64)): rect(*s, fill='#c7a98e', sw=0.5)
    for (cx, cz) in ((HB-6, 0), (-HB+6, 0), (0, HB-6), (0, -HB+6)): rect(cx-7, cz-7, cx+7, cz+7, '#7fb7d8')
    c = m(KX, KZ); o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#f2a6be" stroke="#b07a40" stroke-width="2"/>' % (c[0], c[1], 11*S))
    rect(-17, -57, 17, -43, '#b43c46')
    pts = ' '.join('%.1f,%.1f' % m(coaster(2*math.pi*i/60)[0], coaster(2*math.pi*i/60)[2]) for i in range(61))
    o.append('<polyline points="%s" fill="none" stroke="#c42030" stroke-width="3"/>' % pts)
    c = m(LX, 8); o.append('<circle cx="%.1f" cy="%.1f" r="6" fill="none" stroke="#c42030" stroke-width="3"/>' % c)
    pts = ' '.join('%.1f,%.1f' % m(*(lambda p: (p[0], p[2]))(rp[k % 8])) for k in range(9))
    o.append('<polyline points="%s" fill="none" stroke="#d0a040" stroke-width="2" stroke-dasharray="5 3"/>' % pts)
    for k in range(8):
        c = m(31*math.cos(2*math.pi*k/8), 31*math.sin(2*math.pi*k/8))
        o.append('<circle cx="%.1f" cy="%.1f" r="4" fill="#e85a60"/>' % c)
    labels = [((KX, KZ+2), '회전목마'), ((0, -50), '가든스테이지'), ((0, 40), '퍼레이드 길'), ((0, 2), '광장(전투)'),
              ((-77, 0), '회랑 5층'), ((40, 26), '코스터'), ((LX, 18), '루프'), ((-22, 30), "열기구 레일 116m"), ((0, HB-14), '포털')]
    for (x, z), t in labels:
        p = m(x, z)
        o.append('<text x="%.1f" y="%.1f" font-size="12" text-anchor="middle" fill="#1e1a16" stroke="#f6eee2" stroke-width="3" paint-order="stroke">%s</text>' % (p[0], p[1], t))
    o.append('</g>')
    return ''.join(o)

out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d">' % (W, H, W, H),
       '<defs><linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#d9ecf6"/><stop offset="0.5" stop-color="#f4ead8"/><stop offset="1" stop-color="#e6d2b8"/></linearGradient>',
       '<radialGradient id="sun" cx="0.55" cy="0.0" r="0.6"><stop offset="0" stop-color="#fffaf0" stop-opacity="0.75"/><stop offset="1" stop-color="#fffaf0" stop-opacity="0"/></radialGradient>',
       '<radialGradient id="bhl"><stop offset="0" stop-color="#fff" stop-opacity="0.45"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></radialGradient>',
       '<radialGradient id="vig" cx="0.5" cy="0.5" r="0.75"><stop offset="0.6" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#2a1a10" stop-opacity="0.45"/></radialGradient></defs>',
       '<rect width="%d" height="%d" fill="url(#sky)"/>' % (W, H)]
out += [s for _, s in polys]
out.append('<rect width="%d" height="%d" fill="url(#sun)"/><rect width="%d" height="%d" fill="url(#vig)"/>' % (W, H, W, H))
out.append('<g font-family="Malgun Gothic, sans-serif"><rect x="24" y="22" width="760" height="74" fill="#2a1f18" opacity="0.72" rx="6"/>'
           '<text x="44" y="56" font-size="28" fill="#fff4e0">방 23 · 롯데월드 실내 (컨셉)</text>'
           '<text x="44" y="84" font-size="16" fill="#f0dcc0">유리 돔 · 5층 유럽풍 회랑 · 회전목마 · 후렌치 레볼루션 · 열기구 여행 · 퍼레이드 길</text></g>')
out.append(plan())
out.append('</svg>')
open(sys.argv[1], 'w', encoding='utf-8').write('\n'.join(out))
print(len(polys), 'polys')
