"""Bakes the escape keycard's texture atlas from design A (make_keycard_designs.py) and its inventory icon.
Atlas 1024x1024: front 1024x646 at the top, back 549x346 below it on the left, plain edge colour at the bottom right.
python make_keycard_textures.py"""
import math, random, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
F = "C:/Windows/Fonts/"
def font(n, s): return ImageFont.truetype(F + n, s)
front = Image.open(os.path.join(HERE, "Keycard_Design_A.png")).convert("RGBA")
W, H = front.size
# 둥근 모서리 밖(투명)은 메시 밖이라 보이지 않지만, 밉맵에서 번지지 않게 카드 색으로 채웁니다
base = Image.new("RGB", (W, H), (30, 27, 24)); base.paste(front, (0, 0), front)

# 뒷면: 어두운 플라스틱, 자기띠, 서명란, 작은 안내문
back = Image.new("RGB", (W, H), (38, 34, 30)); d = ImageDraw.Draw(back)
d.rectangle([0, 70, W, 200], fill=(14, 13, 12))
d.rectangle([60, 260, 620, 330], fill=(205, 196, 170)); d.text((70, 232), "AUTHORIZED SIGNATURE", font=font("consola.ttf", 22), fill=(150, 140, 120))
d.line([(90, 312), (200, 285), (260, 318), (380, 280)], fill=(40, 40, 90), width=4)
d.text((60, 380), "이 카드는 탈출 승강기 제어함 전용입니다.", font=font("malgun.ttf", 30), fill=(170, 160, 140))
d.text((60, 430), "습득 시 가까운 쉘터에 반납하십시오.", font=font("malgun.ttf", 30), fill=(170, 160, 140))
for i in range(-10, 30):
    x = i * 56; d.polygon([(x, H - 70), (x + 28, H - 70), (x + 28 - 70, H), (x - 70, H)], fill=(214, 128, 34))
r = random.Random(5)
for _ in range(60):
    x, y = r.randint(0, W), r.randint(0, H); a = r.uniform(0, math.pi); l = r.randint(10, 60)
    d.line([(x, y), (x + math.cos(a) * l, y + math.sin(a) * l)], fill=(90, 85, 75), width=1)

atlas = Image.new("RGB", (1024, 1024), (24, 22, 20))
atlas.paste(base, (0, 0))
atlas.paste(back.resize((549, 346), Image.LANCZOS), (0, 660))
atlas.save(os.path.join(HERE, "T_Keycard_BC.png"))
# ORM: 차폐 1, 거칠기 0.55(닳은 플라스틱), 금속 0. 칩 자리만 조금 금속
orm = Image.new("RGB", (1024, 1024), (255, 140, 0)); od = ImageDraw.Draw(orm)
od.rounded_rectangle([60, 200, 180, 292], 14, fill=(255, 90, 200))
orm.save(os.path.join(HERE, "T_Keycard_ORM.png"))

from PIL import Image, ImageFilter, ImageEnhance
import os
H="C:/unity/git/project-temp/SourceArt/Items/Keycard/"
front=Image.open(H+"Keycard_Design_A.png").convert("RGBA")
# 다른 아이콘처럼 채도를 낮추고 어둡게, 비스듬히 기운 카드
rgb=ImageEnhance.Color(front.convert("RGB")).enhance(0.55); rgb=ImageEnhance.Brightness(rgb).enhance(0.85)
card=rgb.convert("RGBA"); card.putalpha(front.split()[3])
w,h=card.size
# 원근: 윗변을 좁혀 비스듬히 놓인 느낌
def coeffs(pa,pb):
    import numpy as np
    m=[]
    for p1,p2 in zip(pa,pb):
        m.append([p1[0],p1[1],1,0,0,0,-p2[0]*p1[0],-p2[0]*p1[1]]); m.append([0,0,0,p1[0],p1[1],1,-p2[1]*p1[0],-p2[1]*p1[1]])
    A=np.matrix(m,dtype=float); B=np.array(pb).reshape(8)
    return np.array(np.dot(np.linalg.inv(A.T*A)*A.T,B)).reshape(8)
dst=[(110,0),(w-40,40),(w,h),(0,h-40)]
card=card.transform((w,h),Image.PERSPECTIVE,coeffs(dst,[(0,0),(w,0),(w,h),(0,h)]),Image.BICUBIC)
card=card.rotate(12,resample=Image.BICUBIC,expand=True)
S=1024; icon=Image.new("RGBA",(S,S),(0,0,0,0))
k=900/max(card.size); card=card.resize((int(card.size[0]*k),int(card.size[1]*k)),Image.LANCZOS)
sh=Image.new("RGBA",card.size,(0,0,0,0)); sh.putalpha(card.split()[3].point(lambda v:int(v*0.7))); sh=sh.filter(ImageFilter.GaussianBlur(14))
ox,oy=(S-card.size[0])//2,(S-card.size[1])//2
icon.paste(sh,(ox+14,oy+20),sh); icon.paste(card,(ox,oy),card)
icon.save(H+"T_Icon_keycard.png"); 

print("ok")
