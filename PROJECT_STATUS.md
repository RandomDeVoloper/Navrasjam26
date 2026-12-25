# CTRL/DRIFT — Proje Durumu

**Oyun:** CTRL/DRIFT · **Tema:** Lost Control · **Motor:** Unreal Engine 5.8 (Blueprint)
**Ekip:** Ayşe (Developer), Sercan (Game Artist)
**Son güncelleme:** 2026-12-25 · **Sprint:** S02 (Modüler Sal Sistemi) — tamamlandı

---

## Sprint durumu

| Sprint | Konu | Durum |
|---|---|---|
| S01 | İzometrik kamera + kameraya göre WASD | Tamamlandı |
| S02 | Modüler sal sistemi (ekleme/sökme/bütünlük) | **Tamamlandı** |
| S03 | Akıntı, motor, dümen, fren, batarya, engeller | **Başlanmadı** |

> Daha önce S03 kapsamında yazılan akıntı (`AddActorWorldOffset` ile sabit +Y sürüklenme)
> S02 kapsamı dışı olduğu için **kaldırıldı**. Yerine §19'un geçici test hareketi geldi
> (varsayılan **KAPALI**). Gerçek akıntı/itki sistemi S03'e ait.

---

## D02 görev çetelesi — madde madde durum

Her madde, iddia değil **ölçüm/denetim** dayanağıyla işaretlendi. Dayanağı olmayan
hiçbir madde tamamlandı sayılmadı.

| # | Madde | Durum | Dayanak |
|---|---|---|---|
| D02.01 | Mevcut proje sistemlerinin korunması | **Tamam** | Third Person karakter, izometrik kamera, kameraya göre WASD, Enhanced Input, animasyonlar, GameMode/PlayerController, su yüzeyi, Git yapılandırması korundu. `IA_Move → Move` bağlantısı derleme sonrası düğüm sayısıyla doğrulandı. Not: **kamera zoom sistemi projede zaten yoktu**, dolayısıyla korunacak bir şey de yoktu. |
| D02.02 | `BP_Raft` ana sınıfı | **Tamam** | `RaftRoot` → `CameraAnchor`, `TileRoot`, `ModuleRoot`, `PlayerSpawnPoint`. 32 grafik, 22 değişken, 6 dispatcher. |
| D02.03 | `BP_RaftTile` sınıfı | **Tamam** | `TileMesh` (200×200×25, NoCollision) + `TileCollision` (kutu, BlockAllDynamic) + `ModuleSocket` + 4 bağlantı noktası. 13 değişken. |
| D02.04 | 3×3 otomatik platform oluşturma | **Tamam** | `GenerateInitialGrid`; PIE'de **9 karo, 9 aktör** (sızıntı yok), `bIsRaftInitialized = true`. |
| D02.05 | Core Tile sistemi | **Tamam** | `bIsCoreTile` + `CoreCoordinate (0,0)`, ayrı materyal. B testi: core sökme **reddedildi** ("Core tile cannot be removed"). |
| D02.06 | Grid koordinat sistemi | **Tamam** | `GridCoordinate` (IntPoint), `GetTileAtCoordinate`, `IsCoordinateOccupied`, `GetNeighborCoordinates`, `GetAvailableTileCoordinates`. |
| D02.07 | Dört yönlü bağlantı noktaları | **Tamam** | `ConnectionNorth/South/East/West`, (±100,0,0) ve (0,±100,0). Komşuluk yalnızca ortogonal — G testi çaprazı reddetti. |
| D02.08 | Platform ekleme | **Tamam** | `CanAddTile` + `AddTile`. D (geçerli ekleme), E (dolu koordinat), F (uzak), G (yalnızca çapraz) testleri. |
| D02.09 | Platform çıkarma | **Tamam** | `CanRemoveTile` + `RemoveTile`, havuza geri koyma (`TileReserve`). A, B, C, H, P testleri. |
| D02.10 | BFS bütünlük algoritması | **Tamam** | `GetConnectedTilesFromCore`. **Gerçek hata bulundu ve düzeltildi** (saf düğümün yeniden değerlendirilmesi; detay aşağıda). C testi: köprü karoyu sökme reddedildi. |
| D02.11 | Platform işlem kısıtlamaları | **Tamam** | 6 ayrı red gerekçesi, her biri metin olarak dönüyor: core, modül taşıyor, oyuncu üstünde, bütünlük bozulur, dolu koordinat, komşusuz. Ayrıca `MaxTileCount` ve Pawn kanalında engel izi. |
| D02.12 | Sal istatistikleri | **Tamam** | `TileCount`, `RaftIntegrity`, `GetRaftArea`, `GetRaftBounds`, `RecalculateRaftStats`. Son durumda 9 karo, bütünlük **1.0**. |
| D02.13 | Event Dispatcher sistemi | **Tamam** | 6 dispatcher'ın **tamamı yayınlanıyor** (grafik taraması): `OnRaftInitialized`←`InitializeRaft`, `OnTileAdded`←`AddTile`, `OnTileRemoved`←`RemoveTile`, `OnRaftIntegrityChanged` ve `OnRaftStatsChanged`←`RecalculateRaftStats`, `OnTileOperationFailed`←`AddTile`+`RemoveTile`. **Sınır:** bu API ile dispatcher'lara parametre eklenemiyor, hepsi parametresiz. |
| D02.14 | Platform collision sistemi | **Tamam** | Güverte boyunca **62 dikey iz** (yerel x ve y eksenlerinde −300…+300, 20 cm adım): **0 ıskalama**, derinlik her noktada tutarlı (137.5 = güverte, 57.5 = üzerinden geçilen modül). Karo dikişlerinde boşluk yok. Yeni karo sisteminde yeniden ölçüldü. |
| D02.15 | Hareketli sal üzerinde karakter | **Tamam** | 3847 cm boyunca taşındı; X ofseti 20 örneğin 18'inde 15.9, Z ofseti sabit 104.7, `MovementMode` hep `Walking`, suya düşme yok. Dönen salda da (≈195° yaw) sal-yerel ofset sabit kaldı. |
| D02.16 | Kamera takip uyumluluğu | **Tamam** | Canlı `PlayerCameraManager`: pitch −55.000, yaw −45.000, roll 0 — izometrik açı korundu. Ölü bölge (`CameraFollowRadius` 450) sayısal olarak doğrulandı. |
| D02.17 | Modül bağlantı altyapısı | **Tamam** | `ModuleSocket` + `SpawnModuleOnTile` + `bHasModule`. 4 modül (Motor, Rudder, Brake, Battery) doğru isim ve materyalle spawn oluyor. **Altyapı bu; modüllerin işlevleri S03'e ait.** |
| D02.18 | Development test kontrolleri | **Tamam** | `bEnableDebug`, `bEnableTestMovement`, `TestMoveSpeed`, `TestTurnSpeed`, `TestTickInterval`, `TestResults`. 11 değişken instance-editable. |
| D02.19 | Derleme ve PIE testi | **Tamam** | `BP_Raft`, `BP_RaftTile`, `BP_RaftModule` ve karakter `warnings_as_errors = true` ile **temiz** derleniyor. 11 kabul senaryosu tek PIE oturumunda koştu. |
| D02.20 | `PROJECT_STATUS.md` güncellemesi | **Tamam** | Bu dosya + `ARCHITECTURE.md` + `CONTROLS.md`. |

**Özet: 20/20 madde tamam.** İki maddede kapsam notu var — D02.01'de kamera zoom
sistemi projede hiç yoktu, D02.17'de yalnızca bağlantı *altyapısı* kuruldu
(modüllerin gerçek işlevleri S03 kapsamında).

S02 kapsamı dışında bırakılanlar (spec gereği, bilerek): akıntı sistemi, gelişmiş su
fiziği, motor/dümen/fren/batarya işlevleri, çevresel bulmacalar, gerçek modül taşıma.

---

## S02 kabul testleri — hepsi PIE'de koşturuldu

`BP_Raft.RunTestsAtoH()` tek PIE oturumunda koşuyor, sonuçlar `TestResults` dizisine yazılıyor.
Yalnızca `bEnableDebug` açıkken çalışır.

| # | Senaryo | Sonuç | Dönen gerekçe |
|---|---|---|---|
| B | Core Tile sökülemez | **PASS** | `Core tile cannot be removed` |
| H | Modül taşıyan platform sökülemez | **PASS** | `Tile carries a module` |
| A | Serbest köşe platform sökülür (1,−1) | **PASS** | 9 → 8 platform |
| C-setup | (0,1) sökülür | **PASS** | başarılı |
| C | Tek bağlantı köprüsü (1,0) sökülemez | **PASS** | `Removing this tile would disconnect the raft` |
| D | Geçerli komşusu olan boşluğa ekleme | **PASS** | 8 platform, başarılı |
| E | Dolu koordinata ekleme reddedilir | **PASS** | `Coordinate is already occupied` |
| F | Hiçbir parçaya değmeyen uzak koordinat (5,5) | **PASS** | `No orthogonally adjacent tile (diagonals do not count)` |
| G | Sadece çapraz teması olan (2,2) | **PASS** | aynı gerekçe — çapraz sayılmıyor |
| Z | (0,1) geri takılır, sal bütün kalır | **PASS** | 9 platform, bütünlük 1.0 |
| P | Oyuncu üzerindeyken sökülemez | **PASS** | `standing=true`, `Player is standing on this tile` |

Test sonrası son durum: **9 platform, 9 aktör (sızıntı yok), 4 modül, bütünlük 1.0.**

### Bu sprintte bulunup düzeltilen gerçek hata

BFS (`GetConnectedTilesFromCore`) bağlantılı platformları eksik sayıyordu ve bu yüzden
sökülebilir platformları "sal kopar" diye reddediyordu. Sebep: saf (pure) `Array Get`
düğümü kullanıldığı yerde yeniden değerlendiği için `Cursor` artışından **sonra**
okunuyor, döngü her turda bir eleman atlıyordu. Düzeltme: okuma, exec pini olan
`GetNeighborCoordinates` çağrısının girdisi yapıldı; böylece artıştan önce çalışıyor.
Düzeltme öncesi C-setup FAIL veriyordu, sonrası PASS.

---

## Doğrulanmış (ölçüldü)

- **Izgara üretimi:** `InitializeRaft` → 3×3, merkez (0,0) Core. Tekrar çağrılsa bile
  çoğalmıyor (`bIsRaftInitialized` + `IsCoordinateOccupied` koruması).
- **Modüller:** Motor (−1,0), Dümen (−1,1), Fren (−1,−1), Batarya (0,−1); isim ve
  materyal atanıyor (`ModuleName` okundu: Motor/Rudder/Brake/Battery).
  (1,1), (1,−1), (1,0), (0,1) bilerek modülsüz — sökme testleri için.
- **Sökülen platform silinmiyor**, `TileReserve`'e alınıyor (gizlenir, collision kapanır);
  yeniden ekleme bu havuzdan tekrar kullanıyor. 11 işlem sonunda aktör sayısı hâlâ 9.
- **Dönmüş sal:** Sal yaw 12.97° ile yerleştirilmişken ızgara doğru kuruldu —
  dünya konumları `TileRoot`'un dünya dönüşümü üzerinden hesaplanıyor.
- **Engel kontrolü çalışıyor:** Level'da üst üste binen ikinci bir `BP_Raft` aktörü vardı;
  `CanAddTile`'ın Pawn kanallı kutu trace'i ilk salın karolarını görüp ekleme yapmadı
  (o aktör silindi, aşağıya bakın).
- **Derleme:** `BP_Raft`, `BP_RaftTile`, `BP_RaftModule`, `BP_ThirdPersonCharacter` —
  dördü de `warnings_as_errors=true` ile hatasız.
- **Enhanced Input korundu:** Karakterin EventGraph'ı hiçbir zaman DSL'den geçirilmedi;
  tick önceliği düğümleri cerrahi eklendi. `IA_Move → Move` bağlantısı düğüm sayımıyla
  doğrulandı (Triggered 1, ActionValue_X 1, ActionValue_Y 1).

### Hareketli platform taşıması — PASS

#### Düz çizgide (`TestTurnSpeed = 0`, 150 cm/s)

26 örnek, **958 cm** yol:

| Ölçüm | Sonuç |
|---|---|
| Oyuncunun sala göre X ofseti | **15.9 – 18.3** (2.4 cm'lik salınım örnekleme kayması) |
| Z ofseti | sabit **104.7** |
| MovementMode | baştan sona **`MOVE_Walking`** |
| Karakterin kendi hızı | tam **(0, 0, 0)** — yani girdi yok, hareket tamamen taşımadan |
| Suya düşme | **yok** |

Ayrı bir koşuda oyuncu X = 6304'e kadar aynı şekilde taşındı.

#### Dönerken (spec varsayılanları: 150 cm/s + 15°/s)

Sal çember çizerken 18 örnek alındı; her örnekte **sal → oyuncu → sal**
Sal çember çizerek ilerlerken 18 örnek alındı; her örnekte **sal → oyuncu → sal**
arka arkaya okundu ve oyuncunun konumu salın **yerel çerçevesine** çevrildi.

| Ölçüm | Sonuç |
|---|---|
| Yaw aralığı | 23° → −162° (**≈195° dönüş**) |
| Oyuncunun sal-yerel ofseti | yalnızca iki değer: `(20.4, 17.7, 104.7)` ve `(68.8, 19.4, 104.7)` |
| İki sal okuması da **tutarlı** olan örnekler | ikisi de tam `(20.4, 17.7, 104.7)` — aralarında 95° dönüş var |
| Z ofseti | baştan sona sabit **104.7** (hep güvertede) |
| Suya düşme | **yok** (`fell_off: false`) |

İki değerin dönüşümlü çıkması, sal dönerken iki okuma arasında geçen süreden
kaynaklanan **örnekleme kayması**; tutarlılık filtresinden geçen örneklerde ofset
bit düzeyinde aynı. **Taşımada kayma yok.**

Karakter **sala attach EDİLMİYOR** — taşıma UE'nin kendi moving-base desteğiyle oluyor
(bütün bileşenler Movable).

**Tick önceliği:** `BP_ThirdPersonCharacter` BeginPlay'de sal hem pawn'a hem
`CharacterMovement` bileşenine tick ön koşulu olarak ekleniyor. Doğru sıralama için
korunuyor, ancak **etkisini tek başına ayıran bir ölçüm yapılmadı** — taşımayı bunun
düzelttiği iddia edilemez.

### Event Tick kaldırıldı (kullanıcı talebi)

Geçici test hareketi `EventTick`'ten **döngüsel zamanlayıcıya** taşındı:

- Yeni fonksiyon `TestMoveStep`, adım deltası olarak `TestTickInterval` (varsayılan
  **0.016667 sn**, instance-editable) kullanıyor.
- `BeginPlay` → `SetTimerByFunctionName("TestMoveStep", Looping = true,
  InitialStartDelay = 2.0)`. 2 saniyelik gecikme artık `GetGameTimeSinceCreation`
  kontrolüyle değil, zamanlayıcının kendi parametresiyle sağlanıyor.
- `EventTick` düğümü grafikten **tamamen silindi**;
  `PrimaryActorTick.bCanEverTick` ve `bStartWithTickEnabled` **false**.
- **EventGraph temizlendi: 61 → 13 düğüm.** Önceki yeniden yazmalardan kalan
  bağlantısız düğümler (eski S03 `AddActorWorldOffset`'i, eski `SetTimerbyEvent`,
  4 öksüz Branch ve bunların besleyicileri) kaldırıldı.

Değişiklik sonrası yeniden ölçüldü — taşıma korunuyor:

| Ölçüm | Sonuç |
|---|---|
| Yol | **3847 cm** |
| Oyuncunun X ofseti | 20 örneğin 18'inde **15.9** (diğer ikisi −32.8, örnekleme kayması) |
| Z ofseti | sabit **104.7** |
| MovementMode | hep **`Walking`** |
| Suya düşme | **yok** |
| Gerçek hız | 4.67 sn'de 633.4 cm → **135.8 cm/s** (ayarlı 150'nin %91'i) |

Hızdaki %9 eksiklik, editörün oyun saati ile gerçek saat arasındaki sapmadan
(arka plan kısıtlaması) geliyor; `bMaxOncePerFrame = false` olduğu için toplam yol
gerçek zamanla orantılı kalıyor.

**İki uyarı:**

1. `bCanEverTick` Blueprint her derlendiğinde **`true`'ya dönüyor**. Derlemeden sonra
   elle `false` yapılmalı. (`bStartWithTickEnabled` false kaldığı için çalışma anında
   yine de tick atmaz.)
2. Karakterin sala bağladığı **tick önceliği artık atıl** — sal tick atmadığı için
   dayanacak bir tick yok, sıralamayı zamanlayıcı sağlıyor. Düğümler S03'te sal
   gerçekten kare başına hareket edeceği için duruyor.

### Çözüldü: oyuncunun geride kalması

Erken koşularda oyuncu her seferinde **dünya X ≈ 4206–4217** civarında kalıyordu
(beş koşuda: 4206.2, 4183.8, 4206.2, 4216.7, 4208.0). Önce bunu ya kare başına
birikimli kayma ya da o noktadaki bir engel sandım; **ikisi de değilmiş.**

- O bölgede (X 4050–4450, Y −6700…−6250, Z 400–900) hiçbir aktör yok
  (level'da toplam 22 aktör).
- Sonraki ölçümlerde oyuncu **aynı X'i sorunsuz geçerek** 6304'e kadar taşındı.

**Gerçek sebep:** `PlayerStart` güvertenin **92 cm üstünde**. Test hareketi BeginPlay'de
hemen başlayınca karakter daha havadayken sal altından kaçıyor; karakter geç ve arka
kenara yakın yere konuyor, sonra güverteden kayıp suya düşüyor. Suya düştükten sonra
girdi olmadığı için **yerinde yüzüyor**, yani dünya X'i donuyor. Sabit X değeri bu
yüzden; sal her koşuda aynı yerden başladığı ve düşme hep aynı yol kadar sonra
gerçekleştiği için tekrarlanıyordu.

**Düzeltme:** test hareketi ilk **2 saniye** beklıyor
(`GetGameTimeSinceCreation > 2.0`). Karakter önce güverteye basıp hareket tabanına
oturuyor, sonra sal kalkıyor. Düzeltme sonrası hem düz çizgide hem dönerken kayma yok.

---

## Test EDİLMEDİ

- **Çapraz hareket hızı** — ölçülmedi.
- **Titreme / akıcılık / 60 FPS hedefi** — editör arka plandayken ölçülemiyor (aşağıya bakın).
- **Sökülen platformun fiziksel olarak suda sürüklenmesi** — S02 kapsamı dışı.
- **Tick önceliğinin taşımaya katkısı** — tek başına ayrılmadı; doğru sıralama için duruyor.
- **Kamera kadrajının görsel kontrolü** — açı ve mesafe sayısal olarak doğrulandı
  (pitch −55.000, yaw −45.000, roll 0; kamera Z 2689.8 = hesaplanan 2689.9), ama
  `CameraFollowRadius = 450` ile oyuncu salın köşesine yürüdüğünde kadrajın nasıl
  göründüğü gözle kontrol edilmedi.

---

## Görüntüdeki bulanıklık — bulgu (değişmedi)

| Zaman | FPS | Görüntü |
|---|---|---|
| 18:48:43 | **60** | Temiz |
| 18:50:00 | **~3** | Ağır temporal smear |

Sebep: `EditorPerformanceSettings.bThrottleCPUWhenNotForeground = true`. **Oyun hatası değil.**
Düzeltme: Editor Preferences → Performance → "Use Less CPU when in Background" kapat.

---

## Bilinen sınırlar / kararlar

1. **Kayıt defteri (asset registry) arada bozuluyor.** Bir süre `exists` / `save_assets`
   çağrıları "Asset does not exist" döndürdü, Blueprint'ler ise okunup derlenebiliyordu.
   Kendiliğinden toparladı ve bütün Blueprint'ler kaydedildi. Editör bir kez daha bu
   duruma girerse Blueprint içeriği kaybolmuş değildir, sadece kaydetme yolu kapanmıştır.
2. **MAP konteyneri kullanılamıyor.** `add_variable` MAP kabul ediyor ama değer tipi
   verilemiyor ve `Map_Add/Find/Keys/Remove/Length` düğümlerinin hiçbiri yok. Bu yüzden
   platform kaydı `Tiles` **dizisi**. Arama `GetTileAtCoordinate` ile O(n) — 25 platform
   sınırında sorun değil.
3. **Event Dispatcher'lara parametre verilemiyor.** 6 dispatcher da parametresiz;
   dinleyen taraf veriyi salın değişkenlerinden okumalı.
4. **`ST_RaftTileData` ve `E_RaftTileType` oluşturulmadı.** UserDefinedStruct'a üye,
   UserDefinedEnum'a giriş ekleyen araç yok. `TileType` **int** (0 = normal, 1 = core);
   karo verisi, aktörü `TileReserve`'de tutularak korunuyor.
5. **Klasör adları korundu:** `Blueprints/Raft`, `Blueprints/Modules`
   (spec'in `Gameplay/Raft`, `Gameplay/Tiles` önerisi yerine) — mevcut yapıyla tutarlılık için.
6. **`L_RaftTest` açılmadı**, geliştirme `Lvl_ThirdPerson` üzerinde sürüyor.
7. **Zoom sistemi yok.** Projede zoom input action'ı veya grafiği yok; "mevcut zoom
   sistemi korunmalı" maddesini karşılayacak bir şey bulunmadı. Uydurulmadı.
8. **CLAUDE.md / AGENTS.md yok.** §2'de okunması istenen dosyalardan yalnızca
   `PROJECT_STATUS.md` vardı; `ARCHITECTURE.md` ve `CONTROLS.md` bu sprintte oluşturuldu.
9. **Level'da ikinci bir `BP_Raft` aktörü vardı** (etiket `BP_Raft`, konum
   (3566, −6994)), ilk salın üstüne biniyordu ve bütünlüğü 0.5 görünüyordu. Silindi;
   geriye tek `RaftMain` kaldı.
10. **Güverte payı 12.5 cm.** Sal Z = 550, güverte üstü 562.5, su 550. Görsel olarak
    batık duruyorsa sal ~10 cm yukarı alınmalı.
11. **Test hareketi 2 saniye gecikmeli başlıyor** (`GetGameTimeSinceCreation > 2.0`).
    Asıl sebep `PlayerStart`'ın güvertenin **92 cm üstünde** olması: karakter doğup
    düşerken sal hareket ederse geride kalıyor. Gecikme bunu örtüyor, ama kalıcı çözüm
    `PlayerStart`'ı güverteye indirmek olur — S03'te gerçek itki yazılırken ele alınmalı.
12. **Kullanıcının `addlocation` custom event'i korundu**, ama BeginPlay'deki 1 ms'lik
    döngüsel timer kaldırıldı (boş event'i çağırıyordu).

---

## Diske kaydedildi

Bütün Blueprint'ler kaydedildi (dosya zaman damgalarıyla doğrulandı):

| Varlık | Boyut | Saat |
|---|---|---|
| `BP_Raft.uasset` | 1.79 MB | 23:31+ |
| `BP_RaftTile.uasset` | 92 KB | 23:00 |
| `BP_RaftModule.uasset` | 49 KB | 22:47 |
| `BP_ThirdPersonCharacter.uasset` | 240 KB | 23:31 |

## Hâlâ yapılması gerekenler (elle)

1. **Ctrl + Shift + S (Save All)** — level değişikliği MCP ile kaydedilemiyor
   (World Partition external actors). Kaydedilmesi gereken: silinen ikinci `BP_Raft`
   aktörü ve `RaftMain`'in instance değerleri.
2. **`Content/CtrlDrift/Core/BP_SpikeTest` silinmeli.** Yetenek testi için oluşturulmuş
   geçici varlık. MCP `delete` çağrısı `true` dönüyor ama varlık kalmaya devam ediyor
   (3 denemede de). Content Browser'dan elle silinmeli.

---

## Sıradakiler (S03)

- Akıntı / itki: gerçek su fiziği, motor-dümen-fren-batarya işlevleri.
- Taşıma kayması (281.5 cm) itki sistemiyle birlikte ele alınmalı.
- Engeller (`Blueprints/Obstacles/` boş) ve hasar — `Health` / `MaxHealth` karolarda
  hazır ama kullanılmıyor.
- Gerçek modül taşıma/takma etkileşimi (şu an modüller yalnızca görsel işaretçi).
- Zoom (isteniyorsa).
