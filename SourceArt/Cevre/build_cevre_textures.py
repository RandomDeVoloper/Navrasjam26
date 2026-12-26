"""Cevre materyallerinin texture'lari ve etiket atlasi.

Kullanim: python build_cevre_textures.py <tarama_klasoru> <font_klasoru> <cikti_klasoru>
Taramalar CC0, 2K: Poly Haven rock_face_03 ve white_rough_plaster, ambientCG Moss002. Fontlar OFL: Saira Stencil One, Barlow Condensed.
Boya, pas ve ahsap icin mevcut T_Module* ve T_Raft* texture'lari kullanilir.
"""
import sys, glob
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

SRC, FONT, OUT = sys.argv[1:4]
ac = lambda p, m="RGB": np.asarray(Image.open(f"{SRC}/{p}").convert(m).resize((2048, 2048), Image.LANCZOS)).astype(np.float32) / 255
yaz = lambda a, ad: Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(f"{OUT}/{ad}.png")


def bulan(a, r): return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))).astype(np.float32) / 255


# --- tas: kahverengi tarama griye cekilir, buyuk acik/koyu farklari azaltilir (tekrar belli olmasin) ---
c = ac("rock_face_03_diff.jpg"); l = (c @ np.array([.3, .59, .11], np.float32)); gen = bulan(l, 160); l2 = np.clip(l - (gen - gen.mean()) * .75, 0, 1); g = (l2 / l2.mean() * .40)[..., None]
renk = c / np.maximum(l[..., None], .02); renk = 1 + (renk - renk.mean((0, 1))) * .55; yaz(np.clip(g * renk * np.array([1.03, 1.0, .95], np.float32), 0, 1), "T_Kaya_BC"); yaz(ac("rock_face_03_nor_dx.jpg"), "T_Kaya_N"); yaz(ac("rock_face_03_arm.jpg"), "T_Kaya_ORM")
yaz(ac("Moss002/Moss002_2K-JPG_Color.jpg"), "T_Yosun_BC"); yaz(ac("Moss002/Moss002_2K-JPG_NormalDX.jpg"), "T_Yosun_N")
yaz(ac("white_rough_plaster_diff.jpg"), "T_Siva_BC"); yaz(ac("white_rough_plaster_nor_dx.jpg"), "T_Siva_N")

# --- etiket atlasi: 2048 x 2048, zemin saydam ---
bul = lambda k: next(f for f in sorted(glob.glob(FONT + "/*.ttf")) if k in f.lower())
F = lambda k, s: ImageFont.truetype(bul(k), s); A = Image.new("RGBA", (2048, 2048), (235, 235, 230, 0)); rng = np.random.default_rng(4)
BEYAZ, LACI, KIZIL = (232, 230, 222, 255), (18, 40, 62, 255), (150, 26, 18, 255)


def koy(im, x, y, asinma=.10):
    """Boya yer yer dokulmus: alfa gurultuyle delinir."""
    a = np.asarray(im).astype(np.float32).copy(); h, w = a.shape[:2]; n = sum(np.asarray(Image.fromarray(rng.uniform(0, 255, (max(2, h // k), max(2, w // k))).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(np.float32) / 255 * g for k, g in ((3, .25), (9, .35), (34, .4)))
    a[..., 3] *= np.clip((n - np.quantile(n, asinma)) * 14 + .5, 0, 1); a[:3, :, 3] = a[-3:, :, 3] = 0; a[:, :3, 3] = a[:, -3:, 3] = 0; A.paste(Image.fromarray(a.astype(np.uint8), "RGBA"), (x, y))       # saydam yerin rengi yaziyla ayni kalsin: mip kuculunce yazi solmasin


bos = lambda w, h: Image.new("RGBA", (w, h), (235, 235, 230, 0))
im = bos(1216, 288); d = ImageDraw.Draw(im); d.text((300, 144), "DRIFT LINE", font=F("saira", 172), fill=BEYAZ, anchor="lm"); d.ellipse((24, 28, 256, 260), outline=BEYAZ, width=16)                      # logo: dalgali daire
for k in range(3): x = np.linspace(58, 222, 60); y = 108 + k * 40 + 13 * np.sin((x - 58) / 164 * 4 * np.pi); d.line(list(zip(x, y)), fill=BEYAZ, width=15, joint="curve")
koy(im, 32, 32, .13)
im = bos(736, 176); d = ImageDraw.Draw(im); d.text((14, 48), "CDLU 402618", font=F("bold", 104), fill=BEYAZ, anchor="lm"); d.rectangle((596, 6, 668, 88), outline=BEYAZ, width=7); d.text((632, 48), "5", font=F("bold", 84), fill=BEYAZ, anchor="mm"); d.text((14, 134), "22G1", font=F("bold", 84), fill=BEYAZ, anchor="lm"); koy(im, 1280, 32, .09)
im = bos(352, 416); d = ImageDraw.Draw(im)
for i, (a, b, e) in enumerate((("MAX GROSS", "30 480 KG", "67 200 LB"), ("TARE", "2 230 KG", "4 920 LB"), ("NET", "28 250 KG", "62 280 LB"), ("CU. CAP.", "33.2 CU.M", "1 172 CU.FT"))): y = 14 + i * 100; d.text((10, y), a, font=F("bold", 40), fill=BEYAZ); d.text((342, y), b, font=F("bold", 40), fill=BEYAZ, anchor="ra"); d.text((342, y + 42), e, font=F("bold", 40), fill=BEYAZ, anchor="ra"); d.line((10, y + 92, 342, y + 92), fill=BEYAZ, width=3)
koy(im, 1280, 224, .08)
im = Image.new("RGBA", (352, 224), (150, 152, 150, 255)); d = ImageDraw.Draw(im); d.rectangle((8, 8, 343, 215), outline=(20, 20, 20, 255), width=4); d.text((176, 34), "CSC SAFETY APPROVAL", font=F("bold", 32), fill=(20, 20, 20, 255), anchor="mm")
for i, t in enumerate(("DATE MANUFACTURED   06 / 2014", "IDENTIFICATION   CDLU 402618 5", "MAX GROSS 30 480 KG  67 200 LB", "STACKING 192 000 KG  RACKING 15 240 KG")): d.text((20, 62 + i * 37), t, font=F("bold", 22), fill=(20, 20, 20, 255))
koy(im, 1664, 224, .03)
im = Image.new("RGBA", (992, 224), LACI[:3] + (0,)); d = ImageDraw.Draw(im); d.text((496, 108), "TAZE BALIK", font=F("saira", 134), fill=LACI, anchor="mm")
for s in (-1, 1): x = 496 + s * 440; d.ellipse((x - 40, 86, x + 26, 134), fill=KIZIL) if s > 0 else d.ellipse((x - 26, 86, x + 40, 134), fill=KIZIL); d.polygon([(x + s * 18, 110), (x + s * 48, 84), (x + s * 48, 136)], fill=KIZIL)
koy(im, 32, 704, .10); im = Image.new("RGBA", (960, 224), LACI[:3] + (0,)); d = ImageDraw.Draw(im); d.text((480, 110), "TEKNE ATÖLYESİ", font=F("saira", 112), fill=LACI, anchor="mm"); d.line((30, 196, 930, 196), fill=KIZIL, width=10); koy(im, 1056, 704, .10)
A.save(f"{OUT}/T_CevreEtiket.png"); Image.alpha_composite(Image.new("RGBA", A.size, (90, 100, 110, 255)), A).convert("RGB").crop((0, 0, 2048, 1024)).resize((1024, 512)).save(f"{OUT}/onizleme_etiket.jpg")
