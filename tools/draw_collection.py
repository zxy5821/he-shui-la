"""Nine original companion designs and the complete in-app collection sheet."""
import math
import random

from PIL import Image, ImageDraw, ImageFont
from draw_stickers import Paper, OUT, bubble, S

THEMES = [
  [
    "sakura",
    "樱花茶绘",
    "日系动漫",
    "#844f61",
    "#edbdcf",
    "#fff1f5",
    "#e99bad"
  ],
  [
    "mage",
    "星见魔女",
    "奇幻动漫",
    "#544677",
    "#c2b5e0",
    "#f5efff",
    "#a591c8"
  ],
  [
    "dino",
    "方糖小龙",
    "像素游戏",
    "#314c45",
    "#9fcca0",
    "#eff8db",
    "#6ea779"
  ],
  [
    "bot",
    "发条邮差",
    "复古机械",
    "#50463c",
    "#d9b47b",
    "#fff3d8",
    "#cc915e"
  ],
  [
    "whale",
    "浮岛鲸",
    "水彩绘本",
    "#365a78",
    "#b3d5e5",
    "#effaff",
    "#87b7d0"
  ],
  [
    "fox",
    "纸山赤狐",
    "折纸几何",
    "#724233",
    "#e6b194",
    "#fff0dc",
    "#cb875e"
  ],
  [
    "jelly",
    "深海灯伞",
    "夜光霓虹",
    "#373552",
    "#9692c9",
    "#e6faff",
    "#7cd3d9"
  ],
  [
    "rabbit",
    "月饼玉兔",
    "中秋剪纸",
    "#8c3e36",
    "#edbe76",
    "#fff0c9",
    "#d08757"
  ],
  [
    "mushroom",
    "缝缝蘑菇",
    "布艺刺绣",
    "#66463c",
    "#e2b0a0",
    "#fff1e3",
    "#c68e78"
  ]
]
WHITE = "#fff7e9"


def shape(p, points, color, width=2):
    p.path("M " + " L ".join(f"{x} {y}" for x, y in points) + " Z", color, width)


def star(p, x, y, size, color):
    points = []
    for n in range(10):
        angle = n * math.pi / 5 - math.pi / 2
        radius = size if n % 2 == 0 else size * .45
        points.append((round(x+radius*math.cos(angle)), round(y+radius*math.sin(angle))))
    shape(p, points, color, 0)


def cup(p, x, y, color):
    p.path(f"M {x} {y} L {x+32} {y} L {x+28} {y+29} Q {x+15} {y+36} {x+5} {y+27} Z", color, 2)
    p.oval((x,y-3,x+32,y+4), WHITE, 1.6)
    p.path(f"M {x+7} {y+9} L {x+9} {y+18}", None, 2, WHITE)


def anime(witch):
    p = Paper(220,220,"#433347" if witch else "#613c50")
    hair, shine = ("#8f87c5","#bcb7e5") if witch else ("#a94c67","#ed98ac")
    dress = "#514975" if witch else "#fdc4cc"
    skin = "#ffdfc8"
    for x in (82,120):
        p.oval((x,164,x+19,199),skin,2)
        p.oval((x-4,189,x+22,202),p.ink)
    p.path("M 77 114 Q 104 105 136 114 L 161 174 Q 118 193 61 172 Z",dress)
    p.path("M 77 131 Q 108 154 143 130 L 135 120 L 89 118 Z",WHITE,1.8)
    p.oval((48,43,164,154),hair,3)
    if not witch:
        for x,y in [(51,68),(146,63)]:
            p.oval((x-19,y-17,x+16,y+19),hair,2.5)
            p.path(f"M {x-13} {y+6} Q {x+2} {y-15} {x+11} {y-5}",None,2.5,shine)
    p.oval((59,54,156,141),skin,2.4)
    for x in (84,126):
        p.oval((x-5,99,x+7,116),p.ink)
        p.oval((x-2,106,x+5,114),shine)
        p.oval((x-3,100,x+1,104),"white")
        p.path(f"M {x-8} 101 Q {x} 95 {x+8} 102",None,2.4)
        p.oval((x-12,116,x-1,120),"#efa8a3")
    p.path("M 101 122 Q 107 127 114 121",None,1.8)
    p.path("M 52 99 Q 53 44 100 41 Q 153 37 163 88 L 152 112 L 143 77 Q 136 94 125 97 L 128 76 Q 109 96 92 97 L 97 80 Q 80 99 67 99 L 68 87 Z",hair,2.5)
    p.path("M 66 77 Q 75 58 94 56",None,3,shine)
    if witch:
        p.path("M 35 81 Q 51 71 69 66 L 96 18 Q 101 11 112 17 L 150 37 L 124 36 L 140 65 Q 169 62 182 71 Q 166 87 102 85 Q 49 92 35 81 Z","#4f4775")
        p.path("M 70 64 Q 98 69 134 58 L 140 66 Q 107 76 66 72 Z","#d6a65d",1)
        star(p,118,66,8,"#fff2ab")
        p.path("M 158 172 L 174 114",None,4,"#87694e")
        star(p,175,109,12,"#f5cd71")
    else:
        for k in range(5):
            a=k*2*math.pi/5
            x,y=150+7*math.cos(a),80+7*math.sin(a)
            p.oval((x-5,y-5,x+5,y+5),"#fff3e9",1)
        p.oval((147,77,153,83),"#e8ba57")
        p.path("M 71 164 Q 108 176 147 164",None,3,"#dc798c")
    cup(p,94,144,"#a4dbd1" if not witch else "#d6b9e7")
    for x in (86,123): p.oval((x,150,x+12,161),skin,1.8)
    p.save("mage" if witch else "sakura")


def dino():
    pal = {"x":"#243e3e","g":"#70b27a","h":"#b4d883","e":"#26393a","w":"#f3edbe",
           "c":"#72c9ca","s":"#42776c","p":"#eab58d"}
    rows = [
        "          xxx  xxx", "         xhhxxxxhgxxx", "        xggggggggggggx",
        "       xggghhgggggggggx", "       xgghgggggeggeggx", "       xggggggggewgewgx",
        "      xhggggggggggggggxx", "      xgggggggggppgggggx", "     xhgggggggwwwggggwwx",
        "     xgggggggwwwwwwwwwx", "    xhggggggggwwwwwwxx", " x  xggggggggwwwwwwx",
        "xgxxggggggggwwggxwwwx", "xgggggggggggwwggxcwwwx", " xggggggggggwwwxcccccx",
        "  xssggggggggwwxwccccx", "   xxssgggggggwwxcccxx", "     xxgggxxxgggxxxx",
        "      xgggx  xgggx", "      xxxxx  xxxxx"]
    im=Image.new("RGBA",(32,32))
    draw=ImageDraw.Draw(im)
    for y,row in enumerate(rows):
        for x,c in enumerate(row):
            if c!=" ": draw.point((x+3,y+6),pal[c])
    im.resize((220,220),Image.Resampling.NEAREST).save(OUT/"dino.png",optimize=True)


def bot():
    p=Paper(220,220,"#434548")
    for x in (69,122):
        p.path(f"M {x} 164 L {x+20} 164 L {x+16} 187 L {x-3} 187 Z","#627476")
        p.oval((x-10,183,x+24,197),"#495756",2)
    p.path("M 68 108 L 146 107 L 157 167 Q 117 184 60 166 Z","#d99857")
    p.path("M 64 126 L 145 109 L 149 117 L 66 140 Z","#8c5f47",2)
    p.path("M 103 57 L 105 34",None,4)
    p.oval((97,21,113,37),"#e7815f",2)
    for x in (39,159): p.oval((x,78,x+20,105),"#6e8581",3)
    p.path("M 55 59 Q 103 43 156 57 Q 171 61 168 85 L 165 114 Q 162 122 150 124 L 62 125 Q 50 122 49 111 L 47 77 Q 47 64 55 59 Z","#eccb8f")
    p.path("M 62 75 Q 105 65 154 72 L 153 105 Q 109 113 62 108 Z","#435759",2)
    for x in (77,127):
        p.oval((x,81,x+14,96),"#a2e1c8")
        p.oval((x+3,82,x+7,87),WHITE)
    p.path("M 96 98 Q 109 106 120 96",None,2.5,"#b7e4c0")
    for x in (57,156): p.oval((x,114,x+4,118),"#776b52")
    cup(p,103,141,"#8ac9c6")
    p.oval((94,147,108,157),"#7a9693",2)
    p.oval((132,146,147,156),"#7a9693",2)
    p.save("bot")


def whale():
    p=Paper(220,220,"#426784")
    body="M 40 124 Q 50 94 77 93 Q 105 87 137 104 Q 151 110 166 105 Q 165 87 183 77 Q 190 92 181 107 Q 195 99 204 105 Q 199 126 170 132 Q 142 166 101 172 Q 61 178 39 154 Q 27 140 40 124 Z"
    p.path(body,"#76acc8",2.4)
    p.path("M 36 139 Q 58 153 91 152 Q 125 153 155 140 Q 138 165 99 172 Q 56 177 38 153 Z","#d1e4e5",0)
    p.path("M 116 141 Q 129 145 144 138 Q 137 157 117 158 Z","#6a9fb9",1.6)
    rng=random.Random(27)
    for _ in range(160):
        x,y=rng.uniform(40,168),rng.uniform(99,159)
        if p.im.getpixel((int(x*S),int(y*S)))[:3] == (118,172,200):
            r=rng.uniform(.5,2.8);p.oval((x-r,y-r,x+r,y+r),rng.choice(["#86b6cd","#8ab9cf","#74a7c2"]))
    p.oval((55,126,61,134),"#344f68")
    p.path("M 38 140 Q 48 146 54 140",None,1.8)
    p.path("M 60 98 Q 86 80 122 98 L 134 103 Q 99 112 60 98 Z","#93aa75",1.5)
    for x,y,s in [(72,77,13),(112,79,12),(91,65,18)]:
        p.path(f"M {x} {y+18} L {x} {y-5}",None,2.3,"#745d4a")
        shape(p,[(x-s,y+8),(x,y-2*s),(x+s,y+8)],"#62988b",1)
    p.save("whale")


def fox():
    p=Paper(220,220,"#854d37")
    facets=[
        ([(113,173),(146,135),(185,102),(192,64),(205,120),(181,165),(141,187)],"#cd6635"),
        ([(185,102),(192,64),(205,120),(185,134),(177,118)],"#fff0cf"),
        ([(78,123),(125,118),(150,187),(68,187)],"#d47440"),
        ([(85,124),(121,122),(103,173)],"#f9dbaf"),
        ([(59,42),(91,66),(130,65),(170,41),(156,100),(111,137),(55,98)],"#ea9053"),
        ([(62,48),(82,65),(66,79)],"#93543f"), ([(161,50),(140,69),(151,75)],"#93543f"),
        ([(55,94),(106,103),(111,134)],"#fff0d0"), ([(159,94),(110,101),(111,134)],"#f6dab1"),
        ([(93,67),(130,65),(110,110)],"#ce703f"), ([(101,120),(118,119),(110,129)],"#513d38")]
    for points,color in facets: shape(p,points,color,.9)
    for x,y in [(79,93),(133,92)]: p.path(f"M {x-6} {y} L {x} {y+3} L {x+5} {y-2}",None,2.5,"#503b35")
    cup(p,92,145,"#aac8ba")
    p.save("fox")


def jelly():
    p=Paper(220,220,"#423a6c")
    for i,(x,c) in enumerate([(63,"#ab88c8"),(83,"#67ceda"),(106,"#df9fce"),(130,"#8d9ce2"),(151,"#7cd4d5")]):
        end=164+(i%3)*11
        line=f"M {x} 112 C {x+18} 141 {x-19} 151 {x-5} {end} Q {x+4} {end+11} {x+10} {end-2}"
        p.path(line,None,9,p.ink);p.path(line,None,5,c)
    p.path("M 37 114 C 42 70 65 43 104 40 C 150 34 176 76 182 112 Q 174 129 158 119 Q 145 134 130 121 Q 114 136 98 121 Q 82 132 68 119 Q 51 130 37 114 Z","#6967a7")
    p.path("M 48 98 Q 64 50 104 49 Q 72 64 69 101 Z","#9d95d2",0)
    p.path("M 46 112 Q 111 83 173 111",None,4,"#97eee1")
    for x in (80,126):
        p.oval((x,88,x+9,97),"#292d59");p.oval((x+1,88,x+4,91),"white")
    p.path("M 100 98 Q 108 106 117 97",None,2)
    for x,y,s in [(39,65,7),(171,52,6),(184,141,5),(66,36,3)]: star(p,x,y,s,"#a2e9e1")
    p.save("jelly")


def rabbit():
    p=Paper(220,220,"#913e38")
    p.oval((39,40,178,179),"#e9af57",2)
    p.oval((48,49,168,169),None,1.8,"#fce4a4")
    p.path("M 67 164 Q 52 152 59 137 Q 64 125 75 124 Q 64 115 70 98 Q 75 87 88 81 Q 69 57 75 36 Q 78 26 84 34 Q 100 49 107 75 Q 111 41 131 29 Q 138 27 134 44 Q 131 64 119 82 Q 142 86 150 105 Q 158 119 141 133 Q 159 152 151 169 Q 126 192 87 173 Q 67 181 60 173 Z","#fff0ce",2.5)
    for pts in [[(79,37),(96,64),(101,76)],[(130,35),(121,63),(113,74)]]: shape(p,pts,"#d17b66",0)
    p.oval((126,103,134,111),p.ink);p.oval((127,104,130,107),WHITE)
    p.path("M 146 118 Q 142 125 136 124",None,2)
    for x,y in [(88,140),(103,153),(78,155)]:
        for k in range(4):
            a=k*math.pi/2
            xx,yy=x+4*math.cos(a),y+4*math.sin(a)
            p.oval((xx-2,yy-2,xx+2,yy+2),"#bb6557")
    p.path("M 132 159 L 170 159 Q 170 176 151 178 Q 135 176 132 159 Z","#bc5a44",2)
    p.save("rabbit")


def mushroom():
    p=Paper(220,220,"#61483d")
    for x in (72,117):
        p.oval((x,172,x+32,192),"#967758",2.4)
    p.path("M 81 99 Q 105 82 134 105 L 146 163 Q 148 187 111 187 Q 72 188 72 164 Z","#eddeb6")
    cap="M 32 106 Q 35 88 60 76 Q 66 42 96 36 Q 129 22 148 54 Q 154 71 170 78 Q 189 88 190 104 Q 181 123 143 117 Q 107 127 81 116 Q 45 124 32 106 Z"
    p.path(cap,"#bc6b5a")
    for x,y,r in [(86,65,10),(116,51,6),(136,78,12),(62,94,7),(167,96,5),(102,96,6)]:
        p.oval((x-r,y-r,x+r,y+r),"#f1d6ad",1,"#9c6857")
    for x in range(44,175,8):
        y=109+3*math.sin(x/10)
        p.path(f"M {x} {y:.1f} L {x+4} {y+1:.1f}",None,1.7,"#ebc9a4")
    for x in (91,124):
        p.path(f"M {x-3} 139 L {x+3} 145",None,2)
        p.path(f"M {x+3} 139 L {x-3} 145",None,2)
    p.path("M 103 149 Q 110 156 118 148",None,2)
    for x,y in [(81,158),(133,166),(92,174)]: p.path(f"M {x} {y} L {x+3} {y-4}",None,1.5,"#baa582")
    p.save("mushroom")


def gallery():
    base=[("otter","焦糖水獭","奶油手绘"),("cat","蜜桃小猫","奶油手绘"),("frog","薄荷青蛙","奶油手绘")]
    rows=base+[row[:3] for row in THEMES]
    sheet=Image.new("RGB",(1080,4*282),"#f5f2eb")
    pen=ImageDraw.Draw(sheet)
    title=ImageFont.truetype("C:/Windows/Fonts/msyhbd.ttc",21)
    caption=ImageFont.truetype("C:/Windows/Fonts/msyh.ttc",16)
    for i,(name,label,style) in enumerate(rows):
        x,y=(i%3)*360,(i//3)*282
        for suffix,size,at in [("",(177,177),(x+15,y+55)),("-cloud",(192,95),(x+143,y+13))]:
            with Image.open(OUT/(name+suffix+".png")) as source:
                layer=source.convert("RGBA").resize(size,Image.Resampling.LANCZOS)
            sheet.paste(layer,at,layer)
        pen.text((x+29,y+232),label,font=title,fill="#304541")
        pen.text((x+139,y+236),style,font=caption,fill="#586962")
    sheet.quantize(colors=256).save(OUT.parent/"套图预览.png",optimize=True)


if __name__=="__main__":
    anime(False)
    anime(True)
    for draw in (dino,bot,whale,fox,jelly,rabbit,mushroom): draw()
    for key,_,_,outline,tint,paper,accent in THEMES:
        bubble(key,outline,tint,paper,accent)
    gallery()
