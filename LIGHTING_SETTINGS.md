# CTRL/DRIFT — Işık ve Atmosfer Ayarları

Harita: `L_Sercu` · Motor: UE 5.8.4 · Son güncelleme: 26 Aralık 2026

Hedef: saat 16:30, hafif melankolik öğleden sonra. Derin mavi deniz, sıcak ahşap,
bulutların arkasından gelen güneş.

---

## Lumen uyarısı: neden çıkıyordu, nasıl düzeldi

`Exposure: -6.8, Safe range: [-4.0, 16.0]` uyarısının iki nedeni vardı:

1. **Eklenti:** Açık olan ama hiçbir asset'in kullanmadığı **CelestialVault**, açılışta
   `r.EyeAdaptation.CachedLightingPreExposure` değerini kodla 4'ten 8'e çekiyor.
2. **Saat:** Güneş 18:00'de ufuktaydı, 5 dakikalık döngü geceye ilerliyordu. Sahne EV -6'nın altına düşüyordu.

Güvenli aralık `[değer - 12, değer + 8]` formülüyle hesaplanır.

| Değer | Güvenli aralık | Sonuç |
|---|---|---|
| 8 (eklenti) | [-4, 16] | Gece ışığı kırpılıyor |
| 16 (elle denenen) | [4, 24] | Her şey kırpılıyor, su kırmızı oluyor |
| **2 (şimdiki)** | **[-10, 10]** | Gündüz ölçülen EV ≈ -1, gece ölçülen EV -6.8: ikisi de içeride |

Değer `Config/DefaultEngine.ini` içinde, `[SystemSettings]` altında. Proje dosyasında tanımlı olduğu
için eklenti artık değiştirmiyor (temiz açılışta `LastSetBy: SystemSettingsIni` olarak doğrulandı).
Güneş gerçek lüks değerlerine (ör. 75.000) çıkarılırsa bu sayı yeniden hesaplanmalı.

## Gün döngüsü (SunMoonDaySequenceActor)

| Ayar | Eski | Yeni |
|---|---|---|
| Run Day Cycle | açık (5 dk) | **kapalı**, saat sabit |
| Initial Time Of Day | 18:00 | **16:30** |
| Collection | eklentinin `DSCA_24hr`'i | `/Game/CtrlDrift/Art/Sky/DSCA_CtrlDrift` |
| Tarih / konum | 5 Kasım, 35.8° K | **28 Eylül, 41° K 29° D, UTC+3** |
| Key Count | 24 | **289** |
| SunRoot yaw | 0 | **60** (güneş ilerleme yönünün ~58° solunda) |

- Güneş yüksekliği 16:30'da yaklaşık 25°.
- **Key Count:** Eklenti anahtarları hafif kaydırarak yazıyor. 24 anahtarda güneş saatin ~40 dakika gerisinde kalıyor, 289'da ~3 dakika.
- Güneşin konumunu sequence yönetir. Yönü değiştirmek için `Sun`'ı değil `SunRoot`'u döndür.

## Işık, sis, bulut

| Bileşen | Ayar | Eski | Yeni |
|---|---|---|---|
| Sun | Intensity | 10 | **11** lüks |
| Sun | Temperature | kapalı | **5400 K** |
| Sun | Source Angle | 0.54 | **1.0** (yumuşak gölge) |
| Moon | Visible / Cast Shadows | açık | **kapalı** (gündüz işe yaramıyordu) |
| Height Fog | Density | 0.02 | **0.012** |
| Height Fog | Volumetric Fog | açık | **kapalı** (1.55 ms, görünür katkısı yoktu) |
| Volumetric Cloud | View Sample Scale | 1.0 | **0.6** |
| Volumetric Cloud | Shadow / Reflection / Shadow Reflection | 1 / 1 / 1 | **0.5 / 0.4 / 0.3** |

Sky Light (1.0, real-time capture) ve Sky Atmosphere varsayılan değerlerinde bırakıldı.

## Materyaller

| Materyal | Değişiklik |
|---|---|
| `Art/Sky/MI_Bulut` (yeni) | Global Density 0.008 → 0.0045, Noise Strength (0.8, 0.08, 0.03) → (1.7, 0.16, 0.04) |
| `Art/Sky/MI_Gokyuzu` (yeni) | Stars Coordinates B 0.09 → 0. Eklenti gündüz de yıldız gösteriyordu |
| `Art/Ocean/MI_Okyanus` | Scattering (0.45, 0.60, 0.70, 0.35) → (0.28, 0.50, 0.66, 0.22) |
| | Absorption (8, 70, 170, 8) → (8, 62, 165, 8) |

## Post Process (`PP_CtrlDrift`, unbound, Outliner: `Isik`)

| Ayar | Değer |
|---|---|
| Auto Exposure | Histogram, Min EV -0.6, Max EV 0.8, Compensation 0.5 |
| Uyum hızı (up / down) | 2.0 / 1.0 |
| Bloom | 0.45 |
| Vignette | 0.30 |
| Contrast / Saturation | 1.05 / 0.94 |
| White Temp | 6300 |

Lumen GI ve yansımalar açık, kalite değerleri değiştirilmedi.

## Performans

**60 FPS hedefine bu ölçümde ulaşılmadı.** Test bilgisayarı: RTX 4060 Laptop, i5-13420H, 16 GB RAM.
Ölçümler editör içinde alındı. Ekran kartı 86-88 °C'de ısı sınırına takılmıştı
(3105 MHz yerine 1140-1350 MHz) ve bellek doluydu.

| | İlk ölçüm (1875×~805) | Bulut ve sis ayarından sonra (1920×1020) |
|---|---|---|
| Medyan FPS | 26.3 | 24.8 |
| GPU | 31.1 ms | 29.9 ms |
| Volumetric Cloud | 3.22 ms | 2.68 ms |
| Volumetric Fog | 1.55 ms | 0 |

İki ölçümün çözünürlüğü ve kart hızı aynı değil, FPS'ler birebir karşılaştırılamaz.
En pahalı kalemler: TSR 3.3 ms, bulut 2.7 ms, gölge 2.6 ms, su 2.3 ms, Lumen yansıma 1.9 ms.

## Kontrol edilmeyenler

- Editör kapalıyken, soğuk bilgisayarda bağımsız 1080p FPS ölçümü ve RTX 4050 testi.
- L02 bölgesinin ve birinci şahıs kameranın yeni ışıktaki görünümü.

## Dikkat

- **MCP ile düzenlenemeyen:** `DS_24hr` içindeki eğriler (bulut örtüsü, yıldız, ay parlaklığı). Bu yüzden değişiklikler proje materyallerinde yapıldı.
- **Materyal değiştirirken:** Sequence önizlemesi açıkken bulut ve gök kubbe materyali geri yazılır. Önce `Day Sequence Collections`'ı boşalt, materyali değiştir, sonra geri ekle.
- **Gece döngüsü açılırsa:** `Moon`'u görünür yap, `MI_Gokyuzu` B değerini 0.09'a al, Min EV'yi düşür. L02'de fren zamanı köpüğe bakılarak ayarlandığı için gece okunabilirliği ayrıca denenmeli.
