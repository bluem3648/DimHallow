"""Bakes the bandage roll's atlas (1024).
Left half: white gauze weave (outer wrap, loose tail). Right top: rolled layers (flat sides).
Right bottom: paper band with a red cross. Bottom-right corner: clip metal.
python make_bandage_textures.py"""
import math, random, os
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); r = random.Random(4)
A = Image.new("RGB", (1024, 1024), (178, 172, 156)); d = ImageDraw.Draw(A)
# 거즈: 성긴 실 사이로 어두운 틈이 보이게
G = Image.new("RGB", (512, 1024), (150, 144, 128)); g = ImageDraw.Draw(G)
for x in range(0, 512, 8): g.line([(x + r.choice((0, 0, 1)), 0), (x, 1024)], fill=(232, 228, 214), width=4)
for y in range(0, 1024, 8): g.line([(0, y), (512, y + r.choice((0, 0, 1)))], fill=(226, 222, 206), width=4)
for _ in range(400):  # 올 풀림
    x, y = r.randrange(512), r.randrange(1024); g.line([(x, y), (x + r.randint(-6, 6), y + r.randint(4, 14))], fill=(240, 236, 224), width=1)
A.paste(G.filter(ImageFilter.GaussianBlur(0.6)), (0, 0))
# 감긴 옆면: 촘촘한 층
for y in range(0, 640, 5):
    c = 214 + r.randint(-18, 10); d.line([(512, y), (1024, y)], fill=(c, c - 4, c - 16), width=3)
# 종이띠: 흰 바탕, 빨간 십자, 영어 글씨 없음
d.rectangle([512, 640, 1024, 900], fill=(236, 232, 222))
# 띠는 둘레 18.8 cm가 512 px, 높이 2.2 cm가 260 px라 가로로 늘어나 보입니다. 미리 좁게 그려 정사각 십자가 되게 합니다
for k in range(4):
    cx = 512 + 64 + k * 128; arm_w, arm_h = 22, 96   # 가로 1.6 cm, 세로 1.6 cm
    d.rectangle([cx - arm_w * 0.32, 770 - arm_h / 2, cx + arm_w * 0.32, 770 + arm_h / 2], fill=(180, 30, 30))
    d.rectangle([cx - arm_w, 770 - arm_h * 0.16, cx + arm_w, 770 + arm_h * 0.16], fill=(180, 30, 30))
d.rectangle([512, 650, 1024, 660], fill=(180, 30, 30)); d.rectangle([512, 880, 1024, 890], fill=(180, 30, 30))
# 클립 금속
d.rectangle([512, 900, 1024, 1024], fill=(150, 152, 156))
# 때
stain = Image.new("L", (1024, 1024), 0); sd = ImageDraw.Draw(stain)
for _ in range(10):
    x, y, s = r.randrange(512), r.randrange(1024), r.randint(20, 70); sd.ellipse([x - s, y - s, x + s, y + s], fill=r.randint(20, 55))
A = Image.composite(Image.new("RGB", A.size, (160, 140, 100)), A, stain.filter(ImageFilter.GaussianBlur(18)))
A.save(os.path.join(HERE, "T_Bandage_BC.png"))
O = Image.new("RGB", (1024, 1024), (255, 240, 0)); od = ImageDraw.Draw(O)
od.rectangle([512, 640, 1024, 900], fill=(255, 200, 0)); od.rectangle([512, 900, 1024, 1024], fill=(255, 90, 255))
O.save(os.path.join(HERE, "T_Bandage_ORM.png"))
print("BANDAGE textures ok")
