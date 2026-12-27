# CTRL/DRIFT — Kontroller

Giriş sistemi **Enhanced Input**. Input varlıkları `Content/Input/` altında
ve S01/S02'de **değiştirilmedi**.

---

## L_Sercu: okyanus ve sal

Bu haritadaki karakter C++ sınıfı `ARaftCharacter` (`Source/NAVRASJAM/RaftCharacter.*`).
Aşağıdaki izometrik bölümler `BP_ThirdPersonCharacter` içindir, burada geçerli değildir.

| Giriş | Ne yapar |
|---|---|
| **W A S D** | Kameranın baktığı yöne göre yürür. |
| Fare | Kamerayı çevirir. Dümende veya motorda fare 1,5 saniye durunca kamera öne döner; sal dümenciye göre yan ya da geri gidiyorsa dönmez. Dümende iki yana en çok 110° bakılır. |
| **Space** | Zıplama. |
| **C** | Üçüncü şahıs ↔ birinci şahıs. |
| **E** | Dümene ya da motorun başına geçer, tekrar basınca bırakır. Fren kolunu çeker ve bırakır. |
| **F** | Yakındaki modülü söker ya da yerden alır. Eli doluysa yere bırakır. |
| **R** | Elindeki modülü yakındaki yuvaya takar. Kapı yuvasında ilk basış uyarı gösterir, ikincisi modülü verir. |
| **Fare tekerleği** | Elindeki motoru ya da dümeni takmadan önce çevirir. Yuvadaki silüet varacağı duruşu gösterir. |
| **Sağ tık** (basılı tut) | Harpunu atar, taşa, iskeleye ya da kapıya saplanınca tutunduğun yere çekilirsin. Saldayken salı çeker, kıyıdayken yalnız seni. |
| **Sol tık** | Harpunla balık yakalar. |
| **T** (basılı tut) | Son kayıt noktasına döner. |
| **P** / **Esc** | Duraklatır. |

Dümen veya motorun başındayken:

| Giriş | Ne yapar |
|---|---|
| **W / S** | İleri ve geri gaz (motor kıçta, dümen öne bakarken). Bırakınca kol olduğu yerde kalır. Boşta durur, ters yöne geçmek için tuşa yeniden basılır. |
| **A / D** | Dümeni sola ve sağa çevirir, bırakınca ortaya döner. Yalnızca dümenin başında. Kamera dönüşe katılır, ufuk yatar, ekranın altındaki çubuk dümen açısını gösterir. |
| **Left Shift** | Freni çeker ve bırakır. |

Modül yalnızca yuvasına takılıyken çalışır:

| Modül | Takılıyken | Sökülünce |
|---|---|---|
| Dümen | Salı döndürür, motoru da birlikte çevirir. Gaz kapalı ve sal duruyorsa etkisi azdır. | Döndürülemez, motor ve fren çalışmaya devam eder. |
| Motor | Salı ileri ve geri iter, bataryaya bağlı değildir. | İtme durur, sal akıntıyla sürüklenir. |
| Fren | Salı neredeyse durdurur. | Yavaşlatılamaz; çekili fren de o anda bırakılır. |
| Batarya | Salın ışığını ve ekrandaki akıntı okunu besler. | Işık ve ok kapanır. |

Saldaki her boş yuvaya her modül takılır. `RaftSocket` aktörünün `AcceptedModule` ayarı salda modülün asıl
yerini, kapıda ise kabul edilen tek türü belirtir.

Motorun pervanesi suya sarktığı için kenar yuvasında tek, köşede iki yöne takılır; sal motorun karşısına gider.
Dümen dört yöne döner. Tuşlar dümencinin baktığı yöne göredir:

| Motor | Dümen öne bakarken ileri | Dümen gidiş yönüne çevrilince |
|---|---|---|
| Kıçta | **W** | **W** |
| Sağda | **A** | **W** |
| Solda | **D** | **W** |
| Burunda | **S** | **W** |

### Harpun

Baştan sırttadır; kumandadayken ve eli doluyken atılmaz. Menzili 25 m'dir. Nişangâh tutunacak yer varken halkaya döner,
balığın üstündeyken mercan rengi olur. Kayıt noktasına dönünce harpun sırta geri gelir.

- Salı çekiş zayıftır (suya göre en çok 1,2 m/sn): sakin suda salı yanaştırır, akıntıyı yenemez.
- Tutulan balıklar sayılır ve bitiş ekranında yazar. Köpek balığı saldırınca yem olacaklar, bu henüz yapılmadı.
- Ayarlar: `RaftHarpoon` sınıfının `Range`, `RaftPull` ve `PlayerPull` değerleri; balık sürüsü `FishSchool` sınıfında.

### Sal kendiliğinden ne yapar

- Dümen ya da motor yokken burnunu yavaşça akıntıya çevirir, salı ters sürüklemez.
- 10 saniye ilerleyemezse kurtarma dalgası gelir ve salı en boş yöne iter.
- Kayanın içinden çıkarken fırlamaz: çıkış, dönme ve yükselme hızı sınırlıdır.
- Kayaya yaslanınca takılmaz, akıntıyla kenarından kayar.
- Bölüm hedefini yandan geçerse de (60 m'ye kadar) bölüm biter.

### Görüntü ayarları

Ana menü > **Ayarlar** > **Görüntü**: çözünürlük, tam ekran, kalite (Düşük, Orta, Yüksek, Epik), render ölçeği, kare sınırı ve
dikey eşitleme. İlk açılışta oyun bilgisayarı ölçer, ekranın kendi çözünürlüğünü ve en çok **Yüksek** kaliteyi seçer. Editörde değişmez.

### L01: Yönünü Bırak

1. Akıntı salı kapının önündeki cebe götürür, kapı onu orada hafifçe tutar.
2. Dümen sökülüp iskeledeki yuvaya verilir (iki kez **R**). Kapı açılır, dümen geri sökülemez.
3. Oyuncu sala dönünce sal serbest kalır. Yönü iki akıntı verir, hızı motor ve fren ayarlar.
4. Turuncu direklere varınca bölüm biter ve dümen saldaki yuvasına döner.

Kayıt noktaları: oyunun başı, sal kapıdan bırakılınca, bölüm bitince.

### L02: İtki Kaybı

L01 bitince başlar, `L02_SuKapagi` aktörünün `Previous` ayarı L01 kapısını gösterir.

1. Durmuş su çarkının önündeki kapak kapalıdır. Sal motorla iskeleye yanaştırılır.
2. Motor sökülüp iskeledeki yuvaya verilir (iki kez **R**). Çark döner, kapak açılır.
3. Gaz artık yoktur, salı akıntı taşır. Kavşakta yan akıntı yolu keser: 9 saniye akar, 15 saniye durur.
   Akarken frende beklenir, durunca fren bırakılır. Sal akıntı durmuşken kavşağa girdiyse akıntı o geçene kadar
   (en çok 14 saniye) yeniden başlamaz.
4. Yanlış anda bırakılırsa yan akıntı salı geri dönüş koluna atar, kol onu kavşağın başına getirir.
5. Turuncu direklere varınca bölüm biter ve motor saldaki yuvasına döner.

Yan akıntının süresi `L02_Akinti_Yan` aktörünün `FlowTime` ve `CalmTime` ayarlarıdır.
Fren çekiliyken ekranda **FREN ÇEKİLİ** yazar.

Hız ayarları: motorun `MaxSpeed` (900 cm/sn) ve `ReversePower` (0.6) değerleri. Akıntılar
`L01_Akinti_...` aktörlerinin `Speed` ayarından değişir.

Denize düşen karakter salın ortasına geri konur. Kamera uzaklığı, geçiş süresi, tuş ve
yürüme hızı `Oyuncu` aktörünün Details panelinden değişir.

---

## Oyuncu kontrolleri

| Giriş | Action | Ne yapar |
|---|---|---|
| **W A S D** | `IA_Move` | Karakteri hareket ettirir. Yön, kameranın dünya yaw'ından hesaplanır; ekranda gördüğün yöne gider (izometrik eşleme). |
| **Space** | `IA_Jump` | Zıplama. |
| Fare | `IA_Look` / `IA_MouseLook` | **Görünür etkisi yok.** Kamera sabit açılı; boom `Absolute Rotation` kullandığı için Control Rotation kamerayı döndürmez. Input varlıkları bilerek bozulmadı. |
| Dokunmatik | `EventPrimaryThumbstick` vb. | Şablondan geliyor, kullanılmıyor. |

**Zoom yok.** Projede zoom input action'ı veya grafiği bulunmuyor.

---

## Kamera davranışı

Kamera **oyuncuyu değil salı** takip eder. Oyuncu sal merkezinden
`CameraFollowRadius` (varsayılan **450 cm**) kadar uzaklaşana dek kamera **hiç kıpırdamaz**;
bu yarıçapı aşınca yalnızca aşan kadarı takip edilir, yani karakter kadrajın kenarında
kalır ama kaybolmaz. Geçiş süreklidir, sıçrama yoktur.

3×3 salın yarı-köşegeni 424 cm olduğu için, oyuncu salın **en uzak köşesinde** dahi
kamera sabit kalır. Sal büyütülürse bu değer elle artırılmalıdır.

---

## Geliştirici ayarları (BP_Raft, Details panelinde)

Hepsi artık instance-editable; level'daki `RaftMain` aktörü seçilip Details'ten
değiştirilebilir.

| Değişken | Varsayılan | Açıklama |
|---|---|---|
| `bEnableTestMovement` | **false** | Geçici test hareketi. Açılınca sal yerel **+X** yönünde ilerler ve yaw döner. Gerçek akıntı **değildir** — S03'e ait. İlk 2 saniye bekler (karakter güverteye bassın diye). Yön için aşağıya bakın. |
| `TestMoveSpeed` | 150 | cm/s |
| `TestTurnSpeed` | 15 | derece/s |
| `TestTickInterval` | 0.016667 | Test hareketi zamanlayıcısının aralığı (sn). Sal **Event Tick kullanmıyor**; hareket döngüsel zamanlayıcıdan geliyor. Büyütmek adımları seyrekleştirir (daha ucuz, daha basamaklı), küçültmek sıklaştırır. |
| `bEnableDebug` | **false** | Açılınca BeginPlay'de §15 kabul senaryoları (A–H + P) koşar, sonuçlar `TestResults` dizisine yazılır. |
| `InitialGridWidth` / `Height` | 3 / 3 | Başlangıç ızgarası |
| `MaxTileCount` | 25 | Üst sınır |
| `CoreCoordinate` | (0, 0) | Sökülemez merkez platform |
| `TileSize` / `TileThickness` | 200 / 25 | cm |
| `CameraLookAhead` | 200 | Boom'un ileri görüş ofseti (şu an doğrudan okunmuyor) |

`BP_ThirdPersonCharacter` → `CameraFollowRadius` (450) da instance-editable.

### Test hareketi açma/kapama — ÖNEMLİ

Zamanlayıcı **`BeginPlay`'de** kuruluyor. Dolayısıyla:

- `bEnableTestMovement` **Play'e basmadan önce** açık olmalı.
- Oyun sırasında açıp kapamak **işe yaramaz** — zamanlayıcı kurulmuş ya da kurulmamıştır.
  (Oyun içinde kapatmak yine de hareketi durdurur, çünkü `TestMoveStep` her adımda
  bayrağı kontrol eder; ama kapalıyken başlatıp oyun içinde açmak hareketi başlatmaz.)

Açmak için: Outliner'dan **`RaftMain`** aktörünü seç → Details → `bEnableTestMovement`
işaretle → Play. Blueprint'teki varsayılan (CDO) bilerek **kapalı** bırakıldı (§19).

### Test hareketinin yönü hakkında

Kamera yaw'ı −45° olduğu için ekran yönleri şöyle eşleşir:

| Dünya ekseni | Ekranda |
|---|---|
| **+X** | sağ-yukarı |
| +Y | sağ-aşağı |
| −X | sol-aşağı |
| −Y | sol-yukarı |

§19 yerel **+X** diyor, yani sal ekranda **sağ-yukarı** gider. S02 öncesinde kaldırılan
eski akıntı ise **+Y** yönündeydi (sağ-aşağı) — bu yüzden yön değişmiş görünür.
Ayrıca `RaftMain` aktörü ~13° yaw ile yerleştirilmiş ve test hareketi 15°/s dönüyor,
bu da gidiş yönünü sürekli değiştirir.

Yön değişecekse **test hareketi ile boom'un `TargetOffset`'i birlikte** güncellenmeli;
ileri görüş ofseti şu an (200, 0, 0), yani +X'e bakıyor.

### Test sonuçlarını okumak

`bEnableDebug` açıkken Play'e bas, ardından `RaftMain` aktörünün `TestResults`
dizisine bak. Her satır `<test> allowed=<bool> | <gerekçe>` biçiminde.

---

## Sal kuralları (oyuncuya yansıyan davranış)

- Platformlar yalnızca **ortogonal** olarak birleşir — çapraz temas sayılmaz.
- **Core platform sökülemez.**
- Üzerinde **modül** olan platform sökülemez.
- Üzerinde **oyuncu duran** platform sökülemez.
- Sökülünce sal **ikiye bölünecekse** sökme reddedilir.
- Dolu koordinata, komşusuz koordinata veya başka bir cisimle çakışan yere ekleme yapılamaz.

Her reddedilen işlem bir gerekçe metni döndürür (`CanAddTile` / `CanRemoveTile`).
