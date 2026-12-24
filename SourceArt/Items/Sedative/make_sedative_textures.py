"""Bakes the sedative bottle's texture atlas (1024x1024) and its inventory icon source.
Top half: the paper label, wrapped once round the bottle. Bottom left: amber plastic. Bottom right: the white cap.
python make_sedative_textures.py"""
import math, random, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
F = "C:/Windows/Fonts/"
def font(n, s): return ImageFont.truetype(F + n, s)
r = random.Random(7)

# 라벨: 낡은 약국 종이 라벨. 가로로 한 바퀴 감기므로 글씨는 가운데 앞쪽에 모읍니다
L = Image.new("RGB", (1024, 512), (226, 218, 196)); d = ImageDraw.Draw(L)
for _ in range(9000):  # 종이 결
    x, y = r.randrange(1024), r.randrange(512); c = r.randint(200, 232); d.point((x, y), fill=(c, c - 6, c - 26))
d.rectangle([0, 0, 1024, 46], fill=(64, 92, 120)); d.rectangle([0, 466, 1024, 512], fill=(64, 92, 120))
d.text((290, 4), "DIMHALLOW CLINIC PHARMACY", font=font("consolab.ttf", 30), fill=(222, 214, 190))
d.text((318, 74), "SEDATIVE", font=font("arialbd.ttf", 86), fill=(34, 30, 28))
d.text((322, 192), "CALMAZINE  5 mg TABLETS", font=font("consolab.ttf", 38), fill=(60, 52, 46))
d.line([(300, 255), (724, 255)], fill=(90, 80, 70), width=3)
d.text((310, 270), "TAKE 1 TABLET WHEN ANXIOUS", font=font("arial.ttf", 34), fill=(50, 44, 40))
d.text((310, 318), "DO NOT EXCEED STATED DOSE", font=font("arialbd.ttf", 30), fill=(120, 40, 34))
d.text((310, 366), "Rx 0471-22   QTY 30", font=font("consola.ttf", 30), fill=(70, 62, 54))
# 뒤쪽(뒤로 돌아가는 부분): 바코드와 경고 띠
for i in range(60):
    x = 40 + i * 4 + r.choice((0, 0, 1)); d.rectangle([x, 120, x + r.choice((1, 2, 3)), 330], fill=(30, 28, 26))
d.text((40, 340), "0 47122 30051 8", font=font("consola.ttf", 22), fill=(40, 36, 34))
d.rectangle([800, 90, 990, 420], fill=(214, 160, 40)); d.text((815, 100), "CAUTION", font=font("arialbd.ttf", 40), fill=(30, 24, 18))
d.text((815, 170), "MAY CAUSE", font=font("arial.ttf", 28), fill=(30, 24, 18)); d.text((815, 205), "DROWSINESS", font=font("arial.ttf", 28), fill=(30, 24, 18))
d.text((815, 270), "DO NOT DRIVE", font=font("arialbd.ttf", 26), fill=(30, 24, 18))
# 얼룩과 닳음
stain = Image.new("L", (1024, 512), 0); sd = ImageDraw.Draw(stain)
for _ in range(14):
    x, y, s = r.randrange(1024), r.randrange(512), r.randint(30, 120); sd.ellipse([x - s, y - s // 2, x + s, y + s // 2], fill=r.randint(30, 80))
stain = stain.filter(ImageFilter.GaussianBlur(28))
L = Image.composite(Image.new("RGB", L.size, (150, 120, 70)), L, stain)

A = Image.new("RGB", (1024, 1024), (90, 44, 12))
A.paste(L, (0, 0))
# 호박색 플라스틱: 결 약간
P = Image.new("RGB", (512, 512), (118, 56, 14)); pd = ImageDraw.Draw(P)
for y in range(512):
    c = 118 + int(10 * math.sin(y / 23.0)); pd.line([(0, y), (512, y)], fill=(c, 56 + (c - 118) // 2, 14))
A.paste(P.filter(ImageFilter.GaussianBlur(2)), (0, 512))
# 흰 뚜껑: 세로 홈은 메시로 만들고 여기는 더러운 흰색만
C = Image.new("RGB", (512, 512), (214, 210, 200)); cd = ImageDraw.Draw(C)
for _ in range(3000):
    x, y = r.randrange(512), r.randrange(512); c = r.randint(170, 215); cd.point((x, y), fill=(c, c - 2, c - 10))
A.paste(C.filter(ImageFilter.GaussianBlur(1)), (512, 512))
A.save(os.path.join(HERE, "T_Sedative_BC.png"))
# ORM: 라벨 종이 거칠기 0.85, 플라스틱 0.35, 뚜껑 0.5. 금속 없음
O = Image.new("RGB", (1024, 1024), (255, 217, 0)); od = ImageDraw.Draw(O)
od.rectangle([0, 512, 511, 1023], fill=(255, 90, 0)); od.rectangle([512, 512, 1023, 1023], fill=(255, 128, 0))
O.save(os.path.join(HERE, "T_Sedative_ORM.png"))
print("SEDATIVE textures ok")
