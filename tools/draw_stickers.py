"""Draw the six original SipPet PNGs. Pillow is only used when rebuilding the art."""
from pathlib import Path
import math
import re

from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = Path(__file__).resolve().parents[1] / "assets"
OUT.mkdir(exist_ok=True)
S = 4


class Paper:
    """Small pen for closed cubic Bézier shapes in design coordinates."""
    def __init__(self, width, height, ink):
        self.size = width, height
        self.im = Image.new("RGBA", (width * S, height * S))
        self.pen = ImageDraw.Draw(self.im)
        self.ink = ink

    def path(self, data, fill=None, width=3.2, stroke=None):
        tokens = iter(re.findall(r"[MLCQZ]|-?\d+(?:\.\d+)?", data))
        points = []

        def point():
            return float(next(tokens)), float(next(tokens))

        for op in tokens:
            if op in ("M", "L"):
                points.append(point())
            elif op in ("Q", "C"):
                curve = [points[-1], point(), point()]
                if op == "C":
                    curve.append(point())
                count = max(8, math.ceil(sum(math.dist(a, b) for a, b in zip(curve, curve[1:])) / 2))
                for i in range(1, count + 1):
                    t = i / count
                    row = curve
                    while len(row) > 1:
                        row = [((1-t)*a[0]+t*b[0], (1-t)*a[1]+t*b[1]) for a, b in zip(row, row[1:])]
                    points.append(row[0])
            elif op == "Z":
                points.append(points[0])
        pts = [(round(x*S), round(y*S)) for x, y in points]
        if fill:
            self.pen.polygon(pts, fill)
        if width:
            color = stroke or self.ink
            self.pen.line(pts, fill=color, width=round(width*S), joint="curve")
            if points[0] != points[-1]:
                r = width*S/2
                for x, y in (pts[0], pts[-1]):
                    self.pen.ellipse((x-r,y-r,x+r,y+r),fill=color)

    def oval(self, box, fill, width=0, stroke=None):
        self.pen.ellipse(tuple(round(v*S) for v in box), fill=fill,
                         outline=stroke or self.ink if width else None, width=round(width*S))

    def save(self, name, rim=2.4):
        alpha = self.im.getchannel("A")
        edge = alpha.filter(ImageFilter.MaxFilter(2*round(rim*S)+1))
        paper = Image.new("RGBA", self.im.size, "#fffbec")
        paper.putalpha(edge)
        paper.alpha_composite(self.im)
        # Keep the alpha ramp at the contour. A palette makes a full skin only a few KiB.
        small = paper.resize(self.size, Image.Resampling.LANCZOS)
        small = small.quantize(colors=192, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        small.save(OUT / (name+".png"), optimize=True)


def eye(p, x, y):
    p.oval((x-3.5,y-4.5,x+3.5,y+4.5), p.ink)
    p.oval((x-2,y-3,x+.3,y-.8), "#fff9e8")


def glass(p, water):
    p.path("M 86 133 Q 86 130 89 130 L 139 130 Q 142 130 141 134 L 136 173 Q 135 178 130 179 Q 112 182 97 178 Q 93 177 92 173 Z", "#e0f9ee")
    p.path("M 90 144 Q 98 140 109 145 Q 120 149 138 143 L 134 172 Q 133 175 129 176 Q 113 179 97 175 Z",water,0)
    p.path("M 93 145 Q 102 142 109 146 Q 120 149 136 145",None,1.5,"#478a89")
    p.path("M 93 135 L 96 151",None,2.5,"#ffffff")
    p.oval((116,154,121,159),"#d4f5e9")
    p.oval((122,162,125,165),"#eaffef")
    p.path("M 87 131 Q 113 133 140 131",None,2)


def otter():
    p = Paper(220,220,"#593d38")
    # A broad swimming tail, tucked behind a seated body.
    p.path("M 88 160 C 67 160 55 150 46 138 C 39 129 32 131 33 142 C 34 165 50 183 77 190 Q 93 194 97 182 Z","#bb7952")
    p.path("M 40 143 Q 48 161 62 166",None,2.3,"#d6986b")
    p.path("M 79 115 C 65 129 59 156 64 177 C 66 190 80 197 107 198 C 135 199 157 192 161 179 C 164 158 157 135 147 119 Z","#c68b5f")
    p.path("M 83 149 C 87 132 128 126 143 151 Q 157 176 140 187 Q 110 199 83 183 Q 73 174 83 149 Z","#eed0a0",0)
    p.path("M 57 71 C 41 70 42 50 52 46 C 62 42 71 48 72 57 Z","#ba7f58")
    p.path("M 152 56 C 158 44 172 44 177 54 C 183 65 174 74 164 74 Z","#ba7f58")
    p.oval((50,51,64,65),"#d99b7d")
    p.oval((160,52,173,66),"#d99b7d")
    p.path("M 54 87 C 55 61 75 45 99 42 Q 102 36 111 35 Q 109 40 109 41 Q 116 35 121 36 L 119 42 C 145 42 166 57 171 82 C 179 107 170 124 151 132 C 128 143 91 143 68 129 C 52 120 47 106 54 87 Z","#d59a6c")
    p.path("M 65 75 Q 70 62 82 58",None,3.4,"#ecc39a")
    p.path("M 68 104 C 72 93 87 91 100 98 Q 111 104 120 98 C 140 84 161 97 158 112 C 151 133 86 140 70 119 Q 65 112 68 104 Z","#ffdfa9",0)
    p.oval((62,100,77,110),"#e79988"); p.oval((149,97,164,107),"#e79988")
    eye(p,87,89); eye(p,139,87)
    p.path("M 103 100 Q 111 95 119 100 Q 118 106 112 108 Q 105 106 103 100 Z",p.ink,1)
    p.path("M 112 107 Q 111 116 104 113",None,2.5)
    p.path("M 112 108 Q 115 115 122 111",None,2.5)
    for line in ("M 73 107 L 55 104","M 74 112 L 57 115","M 150 105 L 169 100","M 151 110 L 170 111"):
        p.path(line,None,1.7)
    glass(p,"#80cfc1")
    p.path("M 81 139 C 88 134 97 137 99 145 Q 101 152 95 155 Q 85 157 78 148", "#c88b61")
    p.path("M 151 138 C 145 134 136 136 132 144 Q 128 151 136 154 Q 146 155 152 147","#c88b61")
    p.path("M 71 181 Q 77 174 88 182 Q 100 189 94 195 Q 82 201 68 195 Q 62 189 71 181 Z","#b57c58")
    p.path("M 138 181 Q 148 174 156 181 Q 166 190 158 195 Q 145 200 133 194 Q 128 189 138 181 Z","#b57c58")
    p.save("otter")


def cat():
    p=Paper(220,220,"#614238")
    p.path("M 141 172 C 165 176 178 158 175 143 C 173 134 161 126 166 118 C 171 108 186 116 191 130 C 201 157 187 190 153 193 Z","#e9a363")
    p.path("M 179 117 Q 176 125 168 128",None,4,"#b8734f")
    p.path("M 189 137 Q 184 144 176 143",None,4,"#b8734f")
    p.path("M 192 154 Q 185 159 177 158",None,4,"#b8734f")
    p.path("M 76 119 Q 55 142 59 175 Q 60 199 108 199 Q 157 201 162 181 Q 168 147 147 118 Z","#efa966")
    p.path("M 81 145 Q 105 124 133 145 Q 153 162 140 187 Q 112 199 79 183 Q 69 165 81 145 Z","#fff0cf",0)
    p.path("M 48 92 Q 49 81 57 69 L 55 41 Q 54 28 64 33 L 89 48 Q 111 40 135 48 L 158 32 Q 168 25 169 37 L 170 69 Q 182 85 181 103 L 186 110 L 177 112 L 181 118 Q 158 141 117 142 Q 71 144 46 121 L 50 116 L 42 112 L 49 105 Z","#f2b775")
    p.path("M 62 42 L 82 53 L 64 62 Z","#ec9484",0)
    p.path("M 145 53 L 163 40 L 162 62 Z","#ec9484",0)
    p.path("M 93 48 Q 94 62 99 67 Q 102 64 101 47 Z","#c77d50",0)
    p.path("M 107 46 Q 110 67 115 68 Q 119 60 118 46 Z","#c77d50",0)
    p.path("M 124 47 Q 124 60 129 62 Q 134 57 134 48 Z","#c77d50",0)
    p.path("M 66 112 C 68 100 84 105 95 102 Q 109 89 118 98 Q 126 105 141 103 C 160 98 166 112 155 123 Q 119 148 80 128 Q 68 124 66 112 Z","#fff0d1",0)
    p.oval((56,99,74,109),"#f19883");p.oval((151,98,169,108),"#f19883")
    p.path("M 73 91 Q 82 79 92 89",None,4)
    p.path("M 133 88 Q 142 78 151 88",None,4)
    p.path("M 105 101 Q 112 97 119 101 Q 117 107 112 108 Q 108 106 105 101 Z","#b96d63",1.8)
    p.path("M 112 108 Q 111 117 103 113",None,2.5);p.path("M 112 108 Q 116 116 123 111",None,2.5)
    for line in ("M 62 107 L 44 103","M 62 114 L 44 116","M 163 105 L 180 101","M 162 112 L 180 114"):
        p.path(line,None,1.8)
    glass(p,"#86cdd4")
    p.path("M 78 139 Q 93 130 99 143 Q 104 151 96 155 Q 84 158 76 147","#ffcf92")
    p.path("M 151 138 Q 140 131 132 143 Q 126 152 135 155 Q 146 156 153 146","#ffcf92")
    p.path("M 67 182 Q 79 174 91 184 Q 100 193 92 197 Q 76 201 66 195 Q 60 189 67 182 Z","#ffdda8")
    p.path("M 137 182 Q 149 175 157 182 Q 166 190 159 196 Q 146 201 134 195 Q 129 190 137 182 Z","#ffdda8")
    p.save("cat")


def frog():
    p=Paper(220,220,"#3e5548")
    p.path("M 73 128 C 51 140 43 162 50 179 Q 34 185 45 193 Q 57 198 81 190 Q 109 203 143 193 C 156 195 174 197 177 190 Q 181 184 167 179 C 172 154 160 135 146 126 Z","#83b986")
    p.path("M 75 153 Q 82 131 111 132 Q 139 133 148 159 Q 156 184 134 191 Q 107 201 83 188 Q 68 178 75 153 Z","#dfedb9",0)
    p.path("M 53 83 C 45 61 56 41 75 38 C 90 35 103 42 108 53 Q 115 51 122 53 C 130 38 146 32 161 39 C 177 46 182 63 175 80 C 189 93 187 109 177 122 C 163 141 125 147 96 141 C 65 140 42 127 40 108 Q 38 92 53 83 Z","#a2ce91")
    p.oval((58,47,97,84),"#edf1c0");p.oval((128,46,167,83),"#edf1c0")
    p.oval((74,56,87,73),p.ink);p.oval((139,55,152,72),p.ink)
    p.oval((75,57,80,62),"#fffbe4");p.oval((140,56,145,61),"#fffbe4")
    p.path("M 51 96 Q 57 85 65 83",None,3,"#c8e5af")
    p.oval((53,100,77,112),"#e5ac91");p.oval((149,99,173,111),"#e5ac91")
    p.oval((85,97,89,100),"#789b70");p.oval((136,96,140,99),"#789b70")
    p.path("M 73 104 C 91 118 135 122 153 103",None,3)
    p.path("M 72 104 L 75 101",None,2);p.path("M 151 101 L 154 104",None,2)
    glass(p,"#92cbdc")
    p.path("M 73 143 Q 77 133 86 138 Q 88 132 93 135 L 98 142 Q 102 148 97 151 Q 96 158 89 156 Q 78 156 73 148","#a2ce91")
    p.path("M 154 141 Q 146 133 140 137 Q 135 131 132 138 L 129 145 Q 126 150 133 153 Q 135 159 142 155 Q 150 155 155 148","#a2ce91")
    p.path("M 59 178 Q 49 178 48 186 Q 42 187 45 192 Q 53 199 73 191", "#a2ce91")
    p.path("M 155 179 Q 164 174 171 183 Q 181 186 175 193 Q 164 198 150 192","#a2ce91")
    p.save("frog")


def bubble(name, outline, tint, paper, accent):
    p=Paper(294,145,outline)
    p.path("M 43 110 C 19 111 9 96 15 80 C 4 65 13 45 32 43 C 33 24 54 16 72 23 C 82 9 103 9 115 19 C 132 6 152 8 164 19 C 181 6 202 12 209 23 C 232 12 250 24 252 37 C 275 36 285 53 279 70 C 290 88 278 109 257 111 C 251 126 229 130 211 121 Q 192 134 171 124 Q 151 134 130 124 Q 107 133 90 123 Q 78 126 66 123 Q 55 134 37 137 Q 45 125 43 110 Z",tint,4)
    p.path("M 43 102 C 25 104 16 93 20 80 C 13 64 19 52 36 49 C 38 32 56 23 73 30 Q 91 12 114 26 Q 140 9 164 26 Q 189 13 208 30 Q 237 18 247 43 Q 274 44 274 68 Q 282 95 253 104 Q 238 121 212 113 Q 194 125 172 116 Q 152 127 130 116 Q 109 124 90 116 Q 74 121 64 116 L 46 128 Q 50 112 43 102 Z",paper,0)
    fontpath = Path("C:/Windows/Fonts/msyhbd.ttc")
    font = ImageFont.truetype(str(fontpath), 45*S)
    label="该喝水啦~"
    # A continuous baseline keeps four dense Chinese characters legible at desktop size.
    bounds=p.pen.textbbox((0,0),label,font=font)
    x=(294*S-(bounds[2]-bounds[0]))//2-bounds[0]
    y=67*S-(bounds[3]-bounds[1])//2-bounds[1]
    p.pen.text((x,y+S),label,font=font,fill=tint)
    p.pen.text((x,y),label,font=font,fill=outline)
    p.path("M 33 63 Q 33 56 41 54",None,2.7,accent)
    p.path("M 253 90 L 259 88",None,2.4,accent)
    p.save(name+"-cloud",1.8)


def save_preview():
    sheet = Image.new("RGB", (1080, 320), "#f5f2e9")
    for column, name in enumerate(("otter", "cat", "frog")):
        left = 13 + column * 360
        for suffix, size, position in (
            ("", (191, 191), (left, 101)),
            ("-cloud", (229, 113), (left+111, 26)),
        ):
            with Image.open(OUT / (name+suffix+".png")) as source:
                layer = source.convert("RGBA").resize(size, Image.Resampling.LANCZOS)
            sheet.paste(layer, position, layer)
    sheet.quantize(colors=192, dither=Image.Dither.NONE).save(
        OUT.parent / "套图预览.png", optimize=True)


if __name__ == "__main__":
    otter(); cat(); frog()
    bubble("otter","#684636","#f4cb90","#fff4d9","#e7ad6c")
    bubble("cat","#79464c","#f2bbc0","#fff1ee","#e6a1a6")
    bubble("frog","#3c6159","#b0d9c2","#f2fae5","#88bba1")
    with Image.open(OUT/"otter.png") as icon:
        icon.convert("RGBA").save(OUT/"sip.ico",sizes=[(16,16),(32,32),(48,48)])
    save_preview()
