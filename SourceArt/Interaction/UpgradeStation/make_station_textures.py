"""Atlas 1024 for the upgrade machine, 4x4 cells of 256 px:
(0,0) painted metal  (1,0) dark metal  (2,0) hazard stripes  (3,0) gauge face
(0,1) rusty metal    (1,1) glass      (2,1) brass           (3,1) lamp glass
(0,2) rubber/black   (1,2) red paint  (2,2) stencil panel   (3,2) vent grille"""
import math, random, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); r = random.Random(9)
A = Image.new("RGB", (1024, 1024)); O = Image.new("RGB", (1024, 1024)); d = ImageDraw.Draw(A); od = ImageDraw.Draw(O)
def cell(cx, cy): return [cx * 256, cy * 256, cx * 256 + 255, cy * 256 + 255]
def noise(box, base, amt, n=2500):
    d.rectangle(box, fill=base)
    for _ in range(n):
        x, y = r.randint(box[0], box[2]), r.randint(box[1], box[3]); k = r.randint(-amt, amt)
        d.point((x, y), fill=tuple(max(0, min(255, c + k)) for c in base))
def orm(cx, cy, rough, metal): od.rectangle(cell(cx, cy), fill=(255, rough, metal))
noise(cell(0, 0), (58, 74, 62), 10); orm(0, 0, 150, 60)
for _ in range(25):  # 칠 벗겨짐
    x, y = r.randint(0, 255), r.randint(0, 255); s = r.randint(3, 14); d.ellipse([x - s, y - s, x + s, y + s], fill=(96, 80, 64))
noise(cell(1, 0), (44, 44, 46), 8); orm(1, 0, 120, 220)
d.rectangle(cell(2, 0), fill=(22, 20, 18))
for i in range(-4, 10):
    x = 512 + i * 48; d.polygon([(x, 0), (x + 24, 0), (x + 24 - 256, 256), (x - 256, 256)], fill=(214, 160, 30))
d.rectangle([512 - 1, 0, 511, 256], fill=(0, 0, 0)); orm(2, 0, 170, 0)
# 게이지
gx, gy = 768 + 128, 128; d.rectangle(cell(3, 0), fill=(30, 30, 30)); d.ellipse([gx - 118, gy - 118, gx + 118, gy + 118], fill=(226, 220, 200))
for k in range(11):
    a = math.radians(225 - k * 27); d.line([(gx + 80 * math.cos(a), gy - 80 * math.sin(a)), (gx + 104 * math.cos(a), gy - 104 * math.sin(a))], fill=(20, 20, 20), width=5)
d.arc([gx - 104, gy - 104, gx + 104, gy + 104], -45, 10, fill=(180, 30, 30), width=12)
a = math.radians(70); d.line([(gx, gy), (gx + 90 * math.cos(a), gy - 90 * math.sin(a))], fill=(160, 20, 20), width=7); d.ellipse([gx - 10, gy - 10, gx + 10, gy + 10], fill=(20, 20, 20))
orm(3, 0, 60, 0)
noise(cell(0, 1), (96, 62, 40), 18, 5000); orm(0, 1, 230, 40)
d.rectangle(cell(1, 1), fill=(22, 34, 36)); d.line([(270, 270), (330, 500)], fill=(70, 90, 92), width=10); orm(1, 1, 20, 0)
noise(cell(2, 1), (170, 130, 60), 14); orm(2, 1, 90, 255)
d.rectangle(cell(3, 1), fill=(255, 150, 50)); orm(3, 1, 40, 0)
noise(cell(0, 2), (20, 20, 20), 6); orm(0, 2, 220, 0)
noise(cell(1, 2), (140, 28, 22), 10); orm(1, 2, 140, 0)
# 글씨 없는 판: 화살표 그림과 리벳
noise(cell(2, 2), (64, 80, 68), 8); orm(2, 2, 150, 60)
d.polygon([(512 + 128, 512 + 40), (512 + 200, 512 + 120), (512 + 160, 512 + 120), (512 + 160, 512 + 210), (512 + 96, 512 + 210), (512 + 96, 512 + 120), (512 + 56, 512 + 120)], fill=(220, 210, 180))
for x in (520, 760):
    for y in (520, 760): d.ellipse([x - 6, y - 6, x + 6, y + 6], fill=(130, 130, 120))
d.rectangle(cell(3, 2), fill=(30, 30, 30))
for y in range(520, 768, 22): d.rectangle([780, y, 1010, y + 10], fill=(8, 8, 8))
orm(3, 2, 160, 200)
# 낡은 느낌: 바램, 때, 녹물 자국, 긁힘, 가장자리 녹
import numpy as np
a = np.asarray(A).astype(np.float32); o = np.asarray(O).astype(np.float32)
g = a.mean(axis=2, keepdims=True); a = a * 0.5 + g * 0.5            # 색 바램
n = np.asarray(Image.effect_noise((1024, 1024), 60).filter(ImageFilter.GaussianBlur(10))).astype(np.float32) / 255.0
a *= (0.45 + 0.55 * n[..., None])                                       # 얼룩덜룩한 때
L = Image.new("L", (1024, 1024), 0); ld = ImageDraw.Draw(L)
for cx in range(4):
    for cy in range(3):
        if (cx, cy) in ((1, 1), (3, 1), (3, 0)): continue                 # 유리·전구·게이지는 덜
        x0, y0 = cx * 256, cy * 256
        for _ in range(10):                                                 # 녹 번짐
            x, y, s = x0 + r.randint(0, 255), y0 + r.randint(0, 255), r.randint(8, 40)
            ld.ellipse([x - s, y - s, x + s, y + s], fill=r.randint(120, 230))
        for _ in range(10):                                                 # 흘러내린 녹물
            x, y = x0 + r.randint(5, 250), y0 + r.randint(0, 120)
            ld.line([(x, y), (x + r.randint(-4, 4), y + r.randint(50, 130))], fill=r.randint(90, 170), width=r.randint(3, 8))
        ld.rectangle([x0, y0, x0 + 255, y0 + 255], outline=200, width=14)   # 모서리 녹
L = L.filter(ImageFilter.GaussianBlur(5)); m = np.asarray(L).astype(np.float32)[..., None] / 255.0
rust = np.array([92, 50, 26], np.float32); m = m * (0.55 + 0.55 * n[..., None]); m = np.clip(m, 0, 1)
a = a * (1 - m) + rust * (0.7 + 0.5 * n[..., None]) * m
o[..., 1:2] = np.clip(o[..., 1:2] * (1 - m) + 235 * m, 0, 255)         # 녹은 거칠게
o[..., 2:3] = o[..., 2:3] * (1 - m * 0.9)                               # 녹은 금속 아님
A = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)); d = ImageDraw.Draw(A)
for _ in range(140):                                                    # 긁힘(밝은 금속 드러남)
    x, y = r.randint(0, 1023), r.randint(0, 767); ang = r.uniform(0, math.pi); ln = r.randint(6, 30)
    d.line([(x, y), (x + ln * math.cos(ang), y + ln * math.sin(ang))], fill=(96, 90, 80), width=1)
O = Image.fromarray(np.clip(o, 0, 255).astype(np.uint8))
A.save(os.path.join(HERE, "T_UpgradeStation_BC.png")); O.save(os.path.join(HERE, "T_UpgradeStation_ORM.png")); print("STATION textures ok")
