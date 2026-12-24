"""Bakes the crowbar's texture (1024). U runs round the hexagonal bar (6 faces), V along its length (bottom = 1, hook end = 0).
One texel is about 12x longer along V than across U, so marks are drawn 12x wider than tall to look round on the bar.
Red paint worn through to steel where hands and hits rub it, rust in the scratches, a little dried blood on the hook.
python make_crowbar_textures.py"""
import random, os
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); r = random.Random(7); S = 1024; K = 1.0 / 12.0
PAINT, STEEL, RUST, BLOOD = (150, 28, 22), (128, 128, 134), (104, 52, 28), (52, 10, 8)
# 0 = paint, 255 = bare steel
wear = Image.new("L", (S, S), 0); wd = ImageDraw.Draw(wear)
def blob(img_draw, v, h, val, x=None):
    x = r.randrange(S) if x is None else x
    for dx in (-S, 0, S): img_draw.ellipse([x + dx - h, v - h * K, x + dx + h, v + h * K], fill=val)
# 양 끝(갈고리 끝, 뾰족한 끝)은 거의 다 벗겨짐
for v in range(0, 70): wd.line([(0, v), (S, v)], fill=int(255 * (1 - v / 70) ** 0.6))
for v in range(S - 60, S): wd.line([(0, v), (S, v)], fill=int(255 * ((v - (S - 60)) / 60) ** 0.6))
# 손잡이(아래쪽 1/4)는 손때로 많이 벗겨짐
for _ in range(260): blob(wd, r.randint(int(S * 0.70), S - 40), r.randint(20, 90), r.randint(140, 255))
# 몸통 곳곳 긁힘과 찍힘
for _ in range(220): blob(wd, r.randint(40, int(S * 0.75)), r.randint(8, 60), r.randint(160, 255))
for _ in range(120):
    v = r.randrange(S); x = r.randrange(S); wd.line([(x, v), (x + r.randint(-400, 400), v + r.randint(-3, 3))], fill=255, width=1)
wear = wear.filter(ImageFilter.GaussianBlur(1.2)).point(lambda p: 255 if p > 110 else int(p * 0.5))
# 녹: 벗겨진 곳 가장자리 위주
rust = wear.filter(ImageFilter.GaussianBlur(6)).point(lambda p: int(min(255, max(0, (p - 40) * 2.2))) if p < 200 else 120)
noise = Image.effect_noise((S, S), 60).point(lambda p: 255 if p > 150 else 0).filter(ImageFilter.GaussianBlur(2))
rust = Image.composite(rust, Image.new("L", (S, S), 0), noise)
# 피: 갈고리 쪽(위 1/5)에 몇 군데
blood = Image.new("L", (S, S), 0); bd = ImageDraw.Draw(blood)
for _ in range(26): blob(bd, r.randint(10, int(S * 0.22)), r.randint(15, 110), r.randint(120, 230))
blood = blood.filter(ImageFilter.GaussianBlur(3))
grain = Image.effect_noise((S, S), 18).convert("L")
A = Image.new("RGB", (S, S), PAINT)
A = Image.composite(Image.new("RGB", (S, S), STEEL), A, wear)
A = Image.composite(Image.new("RGB", (S, S), RUST), A, rust)
A = Image.composite(Image.new("RGB", (S, S), BLOOD), A, blood)
A = Image.blend(A, Image.merge("RGB", (grain, grain, grain)), 0.08)
A.save(os.path.join(HERE, "T_Crowbar_BC.png"))
# ORM: AO, 거칠기, 금속성
import numpy as np
w = np.asarray(wear, dtype=np.float32) / 255; ru = np.asarray(rust, dtype=np.float32) / 255; bl = np.asarray(blood, dtype=np.float32) / 255
rough = 0.62 * (1 - w) + 0.38 * w; rough = rough * (1 - ru) + 0.9 * ru; rough = rough * (1 - bl) + 0.45 * bl
metal = w * (1 - ru) * (1 - bl)
O = np.stack([np.full((S, S), 255, np.uint8), (rough * 255).astype(np.uint8), (metal * 255).astype(np.uint8)], -1)
Image.fromarray(O, "RGB").save(os.path.join(HERE, "T_Crowbar_ORM.png"))
print("CROWBAR textures ok")
