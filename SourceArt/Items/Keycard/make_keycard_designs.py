import random, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
W,H=1024,646
F="C:/Windows/Fonts/"
def font(n,s): return ImageFont.truetype(F+n,s)
rng=random.Random(7)
def grime(img,amount=60,seed=1):
    r=random.Random(seed)
    n=Image.new("L",(W//4,H//4)); px=n.load()
    for y in range(H//4):
        for x in range(W//4): px[x,y]=r.randint(0,255)
    n=n.resize((W,H),Image.BICUBIC).filter(ImageFilter.GaussianBlur(6))
    dark=Image.new("RGB",(W,H),(40,30,20))
    mask=n.point(lambda v:max(0,v-128)*amount//128)
    img=Image.composite(dark,img,mask)
    d=ImageDraw.Draw(img)
    for _ in range(40):  # scratches
        x,y=r.randint(0,W),r.randint(0,H); a=r.uniform(0,math.pi); l=r.randint(10,60)
        d.line([(x,y),(x+math.cos(a)*l,y+math.sin(a)*l)],fill=(170,165,150),width=1)
    for _ in range(14):  # stains
        x,y,s=r.randint(0,W),r.randint(0,H),r.randint(20,80)
        st=Image.new("L",(W,H)); ImageDraw.Draw(st).ellipse([x-s,y-s,x+s,y+s],fill=r.randint(40,90))
        img=Image.composite(Image.new("RGB",(W,H),(70,45,25)),img,st.filter(ImageFilter.GaussianBlur(12)))
    return img
def round_mask(img,rad=46):
    m=Image.new("L",(W,H)); ImageDraw.Draw(m).rounded_rectangle([0,0,W-1,H-1],rad,fill=255)
    out=Image.new("RGBA",(W,H)); out.paste(img,(0,0),m); return out
def chip(d,x,y):
    d.rounded_rectangle([x,y,x+120,y+92],14,fill=(176,150,88),outline=(110,90,50),width=3)
    for i in (1,2): d.line([(x,y+i*30),(x+120,y+i*30)],fill=(120,98,55),width=3)
    d.line([(x+60,y),(x+60,y+92)],fill=(120,98,55),width=3)
# A: hazard orange
a=Image.new("RGB",(W,H),(214,128,34)); d=ImageDraw.Draw(a)
for i in range(-10,30):
    x=i*56; d.polygon([(x,H-120),(x+28,H-120),(x+28-120,H),(x-120,H)],fill=(25,22,20))
d.rectangle([0,H-120,W,H-114],fill=(25,22,20))
d.rectangle([0,0,W,150],fill=(30,27,24))
d.text((48,38),"EXIT ACCESS",font=font("impact.ttf",78),fill=(232,200,120))
d.text((W-250,58),"LV.3",font=font("impact.ttf",60),fill=(214,128,34))
chip(d,60,200)
d.text((220,205),"탈출 승강기 제어",font=font("malgunbd.ttf",44),fill=(30,25,20))
d.text((220,265),"MAINTENANCE  /  NO. 0417",font=font("consolab.ttf",34),fill=(40,32,24))
d.text((220,330),"분실 시 즉시 신고",font=font("malgun.ttf",30),fill=(60,45,30))
d.ellipse([W-190,190,W-60,320],outline=(30,25,20),width=8); d.text((W-158,215),"!",font=font("impact.ttf",80),fill=(30,25,20))
a=round_mask(grime(a,70,1))
# B: phosphor green / dark (matches CRT monitors)
b=Image.new("RGB",(W,H),(22,30,26)); d=ImageDraw.Draw(b)
for y in range(0,H,6): d.line([(0,y),(W,y)],fill=(26,36,30))
d.rectangle([0,96,W,104],fill=(110,220,140))
d.text((50,24),"DIMHALLOW  ACCESS",font=font("consolab.ttf",56),fill=(130,235,160))
chip(d,60,170)
d.text((220,170),"KEYCARD",font=font("consolab.ttf",70),fill=(130,235,160))
d.text((222,255),"EXIT LIFT — AUTHORIZED",font=font("consola.ttf",34),fill=(90,170,115))
d.text((222,300),"탈출구 제어함에 꽂으십시오",font=font("malgun.ttf",32),fill=(90,170,115))
for i in range(28):  # barcode
    w=rng.choice([3,5,8]); x=60+i*16
    d.rectangle([x,H-150,x+w,H-60],fill=(130,235,160))
d.text((W-330,H-110),"ID 7F-03-11",font=font("consolab.ttf",40),fill=(130,235,160))
b=round_mask(grime(b,45,2))
# C: old forestry staff card (off-white, faded photo)
c=Image.new("RGB",(W,H),(226,218,196)); d=ImageDraw.Draw(c)
d.rectangle([0,0,W,130],fill=(60,86,62))
d.text((44,22),"딤할로우 산림관리소",font=font("malgunbd.ttf",52),fill=(232,226,205))
d.text((46,88),"DIMHALLOW FOREST SERVICE",font=font("bahnschrift.ttf",28),fill=(200,210,190))
d.rectangle([60,170,300,470],fill=(150,145,135),outline=(90,85,75),width=4)
d.ellipse([120,210,240,330],fill=(105,100,92)); d.rounded_rectangle([95,330,265,470],40,fill=(105,100,92))
d.line([(60,170),(300,470)],fill=(120,40,35),width=10)  # crossed-out photo
d.text((340,180),"출입 등급  : 탈출 승강기",font=font("malgun.ttf",36),fill=(40,40,35))
d.text((340,240),"성명      :",font=font("malgun.ttf",36),fill=(40,40,35)); d.rectangle([555,250,800,284],fill=(30,30,28))
d.text((340,300),"소속      : 정비반",font=font("malgun.ttf",36),fill=(40,40,35))
d.text((340,360),"유효기간  : 1987.10.31",font=font("malgun.ttf",36),fill=(40,40,35))
chip(d,W-200,H-150)
d.rectangle([0,H-26,W,H],fill=(60,86,62))
c=round_mask(grime(c,85,3))
out="C:/unity/git/project-temp/SourceArt/Items/Keycard/"
sheet=Image.new("RGBA",(W*3+80,H+120),(18,18,20,255)); sd=ImageDraw.Draw(sheet)
for i,(img,name) in enumerate([(a,"A"),(b,"B"),(c,"C")]):
    img.save(out+f"Keycard_Design_{name}.png")
    sheet.paste(img,(20+i*(W+20),20),img)
    sd.text((20+i*(W+20)+W//2-20,H+40),name,font=font("impact.ttf",60),fill=(230,230,230))
sheet.save(out+"Keycard_Designs.png")
