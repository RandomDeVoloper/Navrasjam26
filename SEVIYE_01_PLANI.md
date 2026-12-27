# Level 01 planı: limandan fenere

Harita: `L_Sercu` · Durum: **plan, editörde henüz uygulanmadı** · 27 Aralık 2026

Referans görseldeki altı bölge `L_Sercu` haritasının ilerleme eksenine (+X, y ≈ -20000) oturuyor.
L01 ve L02 oynanıyor. L03 ve L04'ün kapısı, yuvası, iskelesi ve akıntısı konmuş ama çevreleri boş.
İş sıfırdan harita kurmak değil: boş yarıyı doldurmak, bölgeleri görseldeki kimliğe kavuşturmak.

![Yerleşim haritası](Docs/seviye01_harita.webp)

Haritada mevcut kayalıklar, ağaçlar ve kütükler gösterilmiyor. Koordinatlar harita dosyalarından okundu,
editörde açılarak doğrulanmadı.

## 1. Akış

Sal 9,7 × 8,9 m, kapı açıklığı 18 m, motorla en yüksek hız 9 m/sn.

| # | Bölge | X aralığı (cm) | Verilen modül | Oyuncu ne yapar |
|---|---|---|---|---|
| 1 | Başlangıç limanı | -39500 … -21000 | yok | Salı tanır, liman ağzındaki kapıya yanaşır |
| 2 | Akıntı | -21000 … -2000 | Dümen | S akıntısında gaz ve frenle iki hareketli bariyeri zamanlar |
| 3 | Enkaz | -2000 … 15300 | Motor | Enkaz arasından dümenle geçer, sonra yan akıntıyı frenle bekler |
| 4 | Çapa | 15300 … 33000 | Fren | Vinci çalıştırır, dar kanyonda durmadan direklerin arasından geçer |
| 5 | Fırtına | 33000 … 61000 | Batarya | Karanlıkta, akıntı oku olmadan köpüğe bakıp doğru kolu seçer |
| 6 | Final | 61000 … ~63900 | yok | Fener ışığını izleyip adaya yanaşır |

Verilen modül bölüm sonunda sala geri döner (karar: 27 Aralık 2026). Oyun zaten böyle çalışıyor; GDD'deki "kalıcı kayıp" bu seviye için geçerli değil.

## 2. Asset checklist: 30/30

| Grup | Projede var | Üretildi, Unreal'a alınacak | Eksik |
|---|---|---|---|
| Çevre 11/11 | zemin, rampa, direk, korkuluk, konteyner (3 tip, 7 renk), balıkçı evi, atölye, büyük/orta/küçük kaya, fener | | |
| Oynanış 8/8 | kütük (`Oak_Tree_Log`) | şamandıra, bariyer kolu, varil, çapa, vinç, gemi enkazı, jeneratör | |
| Dekorasyon 6/6 | liman lambası (`SM_Lantern01`), çalı ve bitki | kasa, halat yığını, can simidi, bayrak | |
| Efekt 5/5 | su köpüğü, akıntı izi (`M_CurrentFoam`), dönen fener ışığı | yağmur, şimşek (`StormZone`) | |

Yeni modelleri projeye almak için, `SourceArt/Cevre` içinde:

1. `python build_seviye01.py <fbx_klasoru>` (Python 3 ve numpy ister). 13 FBX üretir.
2. `CEVRE_FBX=<fbx_klasoru>` ortam değişkeniyle editörde `unreal_seviye01.py` çalışır.
   Üç yeni materyal örneği ile yağmur ve şimşek materyallerini ekler; var olan model ve materyallere dokunmaz.

Hareketli parçalar ayrı modeldir:

| Parça | Nasıl bağlanır |
|---|---|
| `SM_Bariyer_Kol` (18,5 m) | `SM_Samandira` ile aynı orijin, Z ekseninde döner |
| `SM_Vinc_Tambur` | `SM_Vinc` içinde (0, 0, 128), X ekseninde döner |
| `SM_Jenerator_Cekirdek` | `SM_Jenerator` ile aynı orijin; `MI_Cev_Enerji` `GlowStrength` 0 → 4 |
| `SM_Capa` | orijini asıldığı halka |

## 3. Bölge bölge yerleşim

Konumlar cm. Su yüzeyi z = 0. Yüzen her şey `FloatingDock` aktörüdür, dalgayla iner çıkar.

### 1. Başlangıç limanı
Ekibin yerleşimi kalır, taşınan veya silinen bir şey olmaz. Yalnız küçük eşya eklenir:
8 kasa, 4 halat yığını, 3 varil, 2 can simidi, 1 bayrak. Yükseklikleri iskeleye ışın atılarak bulunur.
Amaç: ilk kadrajda sıcak ışıklı liman ve ufukta fener.

### 2. Akıntı
| Obje | Konum (x, y) | Yön / ölçek |
|---|---|---|
| Bariyer 1 | -14043, -17850 | akışa dik, akış yaw -35 |
| Bariyer 2 | -9947, -20718 | aynı, ters fazda |
| Bariyer şamandıraları (4) | her bariyerin ortasından ±1000 | `SwingBarrier` içinde gelir, ayrıca konmaz |
| `Kaya_Orta` (4) | her bariyerin ortasından ±1650 | ×1.3, kenardan dolanmayı keser |

Bariyer 10 sn açık, 8 sn kapalı. Kapalıyken sal kola yaslanıp bekler, hasar yok; erken gelen takılıp kalmaz.

### 3. Enkaz
| Obje | Konum (x, y, yaw) |
|---|---|
| Gemi enkazı, 26 m, yan yatık | 900, -24050, 20 |
| Konteyner ×1.3 (4) | -500, -20350, 35 · 2300, -18650, -20 · 3100, -22700, 60 · 900, -19100, 80 |
| Kütük (6) | 1500, -22750, 15 · 700, -20050, -40 · -200, -18300, 70 · 2900, -19150, 10 · 3900, -21500, -25 · -1000, -23700, 50 |
| Varil (6) | 250, -22900 · 1900, -19700 · 2500, -22000 · 3700, -18500 · -900, -19400 · 2700, -23700 |

L02 kapısından sonrasına (x > 6500) engel konmaz: yan akıntı zamanlaması zaten yeterince zor.

### 4. Çapa
| Obje | Konum (x, y) | Not |
|---|---|---|
| Kanyon, `Kaya_Ucurum` ×1.5 (8) | x 25600, 27750, 29900, 32050 · y -17450 ve -22550 | yaw ~0 ve ~180 |
| `Kaya_Orta` ×1.4 (4) | 18000, -17600 · 20500, -22300 · 16800, -22200 · 21400, -17500 | yaklaşma |
| Direk kapıları (3) | 26500, -19500 · 28500, -20500 · 30500, -19500 | ortadan ±1000; her yanda 2 direk, ×3 |
| `Rihtim_On` + vinç | 22750, -18600 | yaw 180, önü kanala bakar; mevcut L03 iskelesinin arkası |
| Çapa | 24350, -20000 | kapı açıldıkça vinç sarar, çapa su üstüne z +1400'e çıkar |
| Yeni akıntı | 18400, -20000 · yarı boy 3500 × 1900 · hız 120 | L02 bitişi ile L03 arasındaki boşluk |

### 5. Fırtına
| Obje | Konum (x, y) | Not |
|---|---|---|
| Fırtına alanı | x 38000 … 60500 | kenarları yumuşak: kararma, yağmur, şimşek |
| Şamandıra (4) | 36000, -20900 · 39500, -19000 · 43000, -21000 · 46500, -19000 | sürekli yanan ışık, bataryasız da okunur |
| `Kaya_Orta` ×1.5 (4) | 37000, -18200 · 40500, -21900 · 44500, -18000 · 47500, -22000 | |
| Platform, `Rihtim_On` (2) | 50350 ve 51150, -18700 | yaw 180; mevcut L04 iskelesinin arkası |
| Jeneratör / atölye ×0.9 | 50350, -18700 / 51250, -18650 | yaw 180; batarya takılınca jeneratör turkuaz yanar |
| Ayırıcı kaya, `Kaya_Ucurum` ×0.8 (3) | x 55300, 56500, 57700 · y -20000 | akıntıyı ikiye böler |
| Dış kayalık ×1.5 (6) | x 54300, 56500, 58700 · y -16250 ve -23750 | |

Akıntılar:

| Akıntı | Merkez | Yarı boy | Yaw | Hız |
|---|---|---|---|---|
| Uzun yol | 41000, -20000 | 8500 × 2200 | 0 | 150 |
| Doğru kol (`CurrentZone_L04_B` buraya taşınır) | 56500, -18000 | 3200 × 1500 | 0 | 180 |
| Yanlış kol, geri getirir | 56500, -22000 | 3200 × 1500 | 180 | 220 |
| Çıkış | 60300, -19300 | 2200 × 2600 | 0 | 150 |

### 6. Final
- Fener ve ada ekibin koyduğu yerde ve ölçekte kalır. Kıyı yaklaşık (63900, -17500), L04 bitişinden 38 m ötede.
- Şu anki fener durağan mesh'lerden kurulu. Üstüne aynı yer ve ölçekte `Lighthouse` aktörü gelir, ışığı döner; eskisi gizlenir, silinmez.
- Kıyıya küçük bir iskele (`Iskele_Uzun`, `Iskele_Zemin`, 4 direk) ve 2 lamba. Kesin yeri kıyıya ışın atılarak bulunur.
- Sal iskeleye varınca bitiş yazısı çıkar, ekran kararır, ana menüye dönülür. Bugün son kapıdan sonra hiçbir şey olmuyor.

## 4. Kod: yazıldı, Unreal'da derlenmedi

Sıra: önce §2'deki alma betiği (modeller, yağmur ve şimşek materyalleri), sonra derleme.

| Sınıf | İş | Yerleştirirken |
|---|---|---|
| `SwingBarrier` | İki şamandıra ve kolu birlikte içerir, dalgayla yüzer. Sal yoldayken kapanmaz | Aktör iki şamandıranın ortasına, X'i akış yönüne (yaw -35). İkinci bariyerde `Phase` 0.5 |
| `RaftGateProp` | Kapı açıldıkça parçayı döndürür, taşır, parlatır | aşağıdaki tablo |
| `StormZone` | Kararma, yağmur, rüzgâr, şimşek | Merkez 49250, -20000, su yüzeyinde; `HalfSize` 11250 × 6000. Gök gürültüsü sesi projede yok, `Thunder` boş |
| `FinishZone` | Bitiş yazısı, kararma, ana menü (9 sn) | Fener iskelesine; `LastGate` = L04 |

| Parça | Mesh | Ayar |
|---|---|---|
| Vinç tamburu | `SM_Vinc_Tambur`, vincin (0, 0, 128) noktası | `Gate` L03, `Turns` 6 |
| Çapa | `SM_Capa` | `Gate` L03, `Travel` (0, 0, 1400), `bRope` açık; `Pulley` ve `Drum` noktaları editörde sürüklenir. Makaranın altına bir direk konur |
| Jeneratör çekirdeği | `SM_Jenerator_Cekirdek`, jeneratörle aynı yer | `Gate` L04, `bGlow` açık |

L03 ve L04'ün oyuncu yazıları editörde değişir. Şu an "rıhtım kolunu doğru anda çalıştır" ve "dört aletin hepsi
verildi" diyorlar; oyunda kol yok, modüller de geri dönüyor. Önerilen:

| Kapı | Alan | Yazı |
|---|---|---|
| L03 | `OpenText` | Vinç çapayı kaldırıyor. Sala dön |
| L04 | `OpenText` | Jeneratör çalışıyor. Sala dön |
| L04 | `DoneText` | Batarya geri döndü. Fenerin iskelesine yanaş |

## 5. Fırtına
| Obje | Konum (x, y) | Not |
|---|---|---|
| Fırtına alanı | x 38000 … 60500 | kenarları yumuşak: kararma, yağmur, şimşek |
| Şamandıra (4) | 36000, -20900 · 39500, -19000 · 43000, -21000 · 46500, -19000 | sürekli yanan ışık, bataryasız da okunur |
| `Kaya_Orta` ×1.5 (4) | 37000, -18200 · 40500, -21900 · 44500, -18000 · 47500, -22000 | |
| Platform, `Rihtim_On` (2) | 50350 ve 51150, -18700 | yaw 180; mevcut L04 iskelesinin arkası |
| Jeneratör / atölye ×0.9 | 50350, -18700 / 51250, -18650 | yaw 180; batarya takılınca jeneratör turkuaz yanar |
| Ayırıcı kaya, `Kaya_Ucurum` ×0.8 (3) | x 55300, 56500, 57700 · y -20000 | akıntıyı ikiye böler |
| Dış kayalık ×1.5 (6) | x 54300, 56500, 58700 · y -16250 ve -23750 | |

Akıntılar:

| Akıntı | Merkez | Yarı boy | Yaw | Hız |
|---|---|---|---|---|
| Uzun yol | 41000, -20000 | 8500 × 2200 | 0 | 150 |
| Doğru kol (`CurrentZone_L04_B` buraya taşınır) | 56500, -18000 | 3200 × 1500 | 0 | 180 |
| Yanlış kol, geri getirir | 56500, -22000 | 3200 × 1500 | 180 | 220 |
| Çıkış | 60300, -19300 | 2200 × 2600 | 0 | 150 |

### 6. Final
- Fener ve ada ekibin koyduğu yerde ve ölçekte kalır. Kıyı yaklaşık (63900, -17500), L04 bitişinden 38 m ötede.
- Şu anki fener durağan mesh'lerden kurulu. Üstüne aynı yer ve ölçekte `Lighthouse` aktörü gelir, ışığı döner; eskisi gizlenir, silinmez.
- Kıyıya küçük bir iskele (`Iskele_Uzun`, `Iskele_Zemin`, 4 direk) ve 2 lamba. Kesin yeri kıyıya ışın atılarak bulunur.
- Sal iskeleye varınca bitiş yazısı çıkar, ekran kararır, ana menüye dönülür. Bugün son kapıdan sonra hiçbir şey olmuyor.

## 4. Yazılacak kod

| Sınıf | İş |
|---|---|
| `SwingBarrier` | İki şamandıra arasında açılıp kapanan kol; açık/kapalı süresi ve faz ayarı |
| `RaftGateProp` | Bağlı kapı açıldıkça parçayı döndürür, kaldırır, parlatır: vinç, çapa, jeneratör tek sınıf |
| `StormZone` | Oyuncu alana girdikçe yağmur, şimşek, kararma |
| `FinishZone` | Bitiş yazısı ve ana menüye dönüş |

L03 ve L04'ün oyuncu yazıları da değişir. Şu an "rıhtım kolunu doğru anda çalıştır" ve "dört aletin hepsi
verildi" diyorlar; oyunda kol yok, modüller de geri dönüyor.

## 5. Uygulama sırası

1. **Editörde kontrol:** su ve ada kıyısı x = 64000'e kadar gerçekten var mı, L01 → L04 baştan sona geçiliyor mu.
2. **Gri kutu:** §3'teki akıntılar, kayalar, mevcut modeller. Yeni modeller henüz alınmadıysa yerlerine küp konur.
3. **Oyna ve ayarla:** bariyer süresi, direk aralığı, fırtına kolu. Buradan sonra yerleşim kilitlenir.
4. **Kod:** yazıldı; derlenir, §4'teki ayarlarla yerleştirilir.
5. **Modeller:** üretildi; Unreal'a alınır, 2. adımdaki küplerin yerine konur.
6. **Işık ve efekt:** fırtına, fener, lambalar.
7. **Son tur:** baştan sona oynanış ve FPS ölçümü.

Süre yetmezse atılacaklar: dekorasyon, sonra bariyer 2, sonra şimşek. Fener bitişi atılmaz.

## 6. Kurallar

- Yeni aktörler `Seviye01/<bölge>` klasöründe, adları `S01_` ile başlar. Betik tekrar çalışınca yalnız `S01_` olanları yeniler.
- Ekibin aktörleri silinmez. Değişecek mevcut şeyler: `CurrentZone_L04_B`'nin yeri, L03/L04 yazıları, eski fenerin görünürlüğü.
- `unreal_yerlesim_sercu.py` artık çalıştırılmaz: eski gri kutu düzenine göre yazılmış.
- Rotada engellere en az 8 m açıklık (salın ortasından). Yerleşim bu ölçüyle hesaplandı.
- Performans payı dar: son ölçüm RTX 4060 Laptop'ta editörde ~25 FPS. Yeni ışıklar gölgesiz, yeni kayalar mevcut Nanite modeller.

## 7. Karar bekleyenler

| Soru | Plandaki varsayım |
|---|---|
| Harita `L_Sercu` mu, kopyası mı? | `L_Sercu`. Her aktör ayrı dosyada durduğu için ekiple çakışma azdır |

## 8. Kabul ölçütü

- Baştan sona, kayda dönmeden bitirilebiliyor; hiçbir yerde sal kalıcı olarak sıkışmıyor.
- Bir bölgenin ekran görüntüsünden hangi bölge olduğu anlaşılıyor.
- Fırtınada bataryasız sal doğru kolu yalnız köpük ve şamandırayla bulabiliyor.
- Ortalama FPS, işe başlamadan aynı bilgisayarda alınan ölçümün en çok %10 altında.
