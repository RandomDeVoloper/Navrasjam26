# CTRL/DRIFT — Mimari

Unreal Engine 5.8, **Blueprint-only** (Source klasörü yok). Bu belge S02 sonundaki
gerçek yapıyı anlatır; planlanan değil, projede **var olan** sınıfları.

---

## Varlık düzeni

```
Content/CtrlDrift/
├── Blueprints/
│   ├── Raft/BP_Raft            Sal yöneticisi — ızgara, ekleme/sökme, bütünlük
│   ├── Raft/BP_RaftTile        Tek platform (200×200×25 cm)
│   ├── Modules/BP_RaftModule   Modül işaretçisi (80×80×80 cm) — şu an yalnızca görsel
│   ├── Interactions/           (boş)
│   └── Obstacles/              (boş — S03)
├── Art/Materials/              MI_RaftTile_A, MI_RaftTile_B,
│                               MI_Module_{Motor,Rudder,Brake,Battery}
├── Core/BP_SpikeTest           GEÇİCİ yetenek testi — elle silinmeli (MCP delete tutmuyor)
└── Characters, Maps, UI, VFX, Audio, Art/{Meshes,Textures,Animations}  (boş)

Content/ThirdPerson/
├── Blueprints/BP_ThirdPersonCharacter   İzometrik kamera + kameraya göre WASD
└── Lvl_ThirdPerson                      Geliştirme haritası (L_RaftTest açılmadı)
```

Bütün materyaller `/Game/LevelPrototyping/Materials/M_FlatCol` türevi MIC'ler
("Base Color" parametresi). Sercan'ın modelleri geldiğinde `TileMesh` /`ModuleMesh`
değiştirilebilir — çarpışma ayrı bileşende olduğu için mesh değişimi collision'ı bozmaz.

---

## BP_RaftTile

Bileşenler:

```
DefaultSceneRoot
├── TileMesh          200×200×25 cm, Movable, collision KAPALI (sadece görsel)
├── TileCollision      Box 100×100×12.5, Movable, BlockAllDynamic, görünmez
├── ModuleSocket       (0, 0, 12.5) — modül buraya oturur
├── ConnectionNorth    (+100, 0, 0)
├── ConnectionSouth    (−100, 0, 0)
├── ConnectionEast     (0, +100, 0)
└── ConnectionWest     (0, −100, 0)
```

Mesh'in collision'ı kapalı, çarpışmayı **yalnızca** `TileCollision` taşıyor. Böylece
sanatçı mesh'i serbestçe değiştirebilir ve güverte yüzeyi kesintisiz kalır.

Değişkenler: `Health`, `MaxHealth`, `TileMaterial`, `GridCoordinate` (IntPoint),
`TileType` (int: 0 normal, 1 core), `bIsCoreTile`, `bIsAttached`, `bCanDetach`,
`bHasModule`, `bIsPlayerStanding`, `TileWeight`, `TileSize`, `ParentRaft` (BP_Raft ref).

**`InitTile(InParentRaft, InCoord, bInIsCore, InMaterial)`** — platformun tek kurulum yolu.
BeginPlay'de kurulum yapılmıyor: `SpawnActor` BeginPlay'i değişkenler atanmadan
önce çalıştırdığı için materyal ve sahip bilgisi orada kaybolurdu.

---

## BP_Raft

Bileşen hiyerarşisi:

```
RaftRoot (kök)
├── CameraAnchor       aktif platformların sınır merkezine taşınır
├── TileRoot           platform aktörleri buraya attach edilir
├── ModuleRoot
└── PlayerSpawnPoint
```

### Veri modeli

`Tiles : Array<BP_RaftTile>` tek kayıt kaynağı. **MAP kullanılamadı** (bkz.
PROJECT_STATUS "Bilinen sınırlar" 2) — koordinat araması `GetTileAtCoordinate` ile
dizi üzerinde yapılıyor, 25 platform sınırında maliyeti önemsiz.

`TileReserve : Array<BP_RaftTile>` — sökülen platformlar silinmez, buraya alınır
(gizlenir, collision kapanır, detach edilir). Böylece `Health` gibi karo verisi korunur
ve yeniden ekleme spawn yerine havuzdan tekrar kullanır.

### Fonksiyonlar (19 + 2 hata ayıklama)

| Fonksiyon | İşi |
|---|---|
| `InitializeRaft` | Izgara + 4 modül + kamera çapası; tekrar çağrılsa çoğaltmaz |
| `GenerateInitialGrid` | Önce Core, sonra Manhattan uzaklığına göre halka halka |
| `GetTileAtCoordinate` | Koordinattan platform |
| `IsCoordinateOccupied` | Koordinat dolu mu |
| `GetNeighborCoordinates` | 4 ortogonal komşu (çapraz **yok**) |
| `GetConnectedNeighbors` | Var olan ortogonal komşu platformlar |
| `GetConnectedTilesFromCore` | **BFS** — Core'dan erişilebilenler; `bUseExclude` ile sökme simülasyonu |
| `CanAddTile` | Dolu → sınır → komşu → **Pawn kanallı kutu trace** (engel) |
| `AddTile` | Havuzdan geri al veya spawn, attach, `InitTile`, kayıt, dispatcher |
| `CanRemoveTile` | Core → sahip → `bCanDetach` → oyuncu → modül → bütünlük; her biri gerekçe döndürür |
| `RemoveTile` | Kayıttan çıkar, detach, gizle, `TileReserve`'e al |
| `ValidateRaftIntegrity` | Bağlı / toplam oranı (sıfıra bölme korumalı) |
| `RecalculateRaftStats` | `TileCount`, `RaftIntegrity` |
| `GetRaftBounds` | Min/maks yerel sınır |
| `GetRaftArea` | m² cinsinden alan |
| `GetAvailableTileCoordinates` | Eklenebilecek boş koordinatlar |
| `UpdatePlayerStandingTile` | `GetMovementBaseActor` ile hangi platformda durulduğu |
| `UpdateCameraAnchor` | Çapayı sınır merkezine taşı |
| `SpawnModuleOnTile` | Modülü `ModuleSocket`'e oturt, isim/materyal ata |
| `TestMoveStep` | Zamanlayıcıdan çağrılan test hareketi adımı (Event Tick yerine) |
| `RunTestsAtoH` | §15 kabul senaryoları (yalnızca `bEnableDebug`) |
| `DebugPlacePlayerOnTile` / `DebugCheckPlayerStanding` | Oyuncu-üstünde testi, iki aşamalı |

### Event Dispatcher'lar (6, hepsi parametresiz)

`OnRaftInitialized`, `OnTileAdded`, `OnTileRemoved`, `OnRaftIntegrityChanged`,
`OnRaftStatsChanged`, `OnTileOperationFailed`.

Araç setinde dispatcher'a parametre eklenemediği için dinleyen taraf ayrıntıyı
salın değişkenlerinden (`TileCount`, `RaftIntegrity`, …) okumalı.

### EventGraph — Event Tick YOK

```
BeginPlay → InitializeRaft
          → (bEnableDebug ise)        RunTestsAtoH
                                      + 1 sn sonra DebugPlacePlayerOnTile
          → (bEnableTestMovement ise) SetTimerByFunctionName("TestMoveStep",
                                        Time = TestTickInterval, Looping = true,
                                        InitialStartDelay = 2.0)
```

Sal **her kare tick atmıyor**: `PrimaryActorTick.bCanEverTick = false` ve
`bStartWithTickEnabled = false`. `EventTick` düğümü grafikten tamamen silindi.
Geçici test hareketi döngüsel bir zamanlayıcıya taşındı.

> **Dikkat:** `bCanEverTick` Blueprint her derlendiğinde **`true`'ya dönüyor**.
> Derlemeden sonra elle tekrar `false` yapılmalı (`bStartWithTickEnabled` false
> kaldığı için çalışma anında yine de tick atmaz, ama temiz tutmak gerekir).

`TestMoveStep` adım başına delta olarak `TestTickInterval` kullanır, çünkü zamanlayıcı
sabit aralıklarla atar. `bMaxOncePerFrame = false`, böylece kare süresi aralıktan
uzun olsa bile toplam yol gerçek zamanla orantılı kalır.

Bağlantı/BFS hesabı hiçbir zaman kare başına çalışmaz, yalnızca ekleme/sökme anında.

**Karakterin tick önceliği artık atıl:** sal tick atmadığı için
`AddTickPrerequisiteActor` dayanacak bir tick bulamıyor; sıralamayı zamanlayıcı
sağlıyor. Düğümler S03'te sal gerçekten kare başına hareket edeceği için duruyor.

---

## Kamera (BP_ThirdPersonCharacter)

- `CameraBoom`: arm **2600**, pitch −55, yaw −45, **Absolute Rotation**,
  Lag 8 / max 75, Do Collision Test kapalı, `TargetOffset` **(200, 0, 0)**
  (ileri eksen +X olduğu için; dünya uzayında uygulanır, sal dönünce savrulmaz).
- `FollowCamera`: FOV 35, `MotionBlurAmount` 0 (override açık).
- **`UpdateRaftCamera` (her tick):** hedef = sal merkezi +
  `delta − ClampVectorSize(delta, 0, CameraFollowRadius)`, burada `delta` = karakter − sal
  (yatay). Karakter yarıçapın içindeyken terim sıfır → kamera tamamen sabit; dışına
  çıkınca yalnızca aşan kadarı takip edilir. Z her zaman `Max(sal.z, 560)` ile
  su altına kilitlenir.
- `CameraFollowRadius` = **450**. 3×3 salın yarı-köşegeni 424 cm; oyuncu en uzak köşede
  dahi kamera kıpırdamasın diye. **Sabit** — sal büyürse elle artırılmalı.
- **Hareket:** `Move` yönü `FollowCamera`'nın dünya yaw'ından alınır (Control Rotation'dan
  değil), roll/pitch sıfırlanır. İzometrik eşleme bu yüzden doğru.
- **Tick önceliği:** BeginPlay'de sal hem pawn'a hem `CharacterMovement`'a ön koşul
  olarak ekleniyor → sal karakterden **önce** tick atıyor. Doğru sıralama için konuldu;
  etkisini tek başına ayıran bir ölçüm yapılmadı.

Karakter **sala attach edilmiyor**; taşıma UE'nin moving-base desteğiyle oluyor
(bütün bileşenler Movable).

---

## Kritik teknik notlar

1. **Saf düğüm yeniden değerlendirme tuzağı.** Saf (pure) bir düğüm, bağlandığı yerde
   her kullanımda yeniden çalışır. `Array Get`'i bir değişken artışının önünde okumak
   için, okumayı **exec pini olan** bir çağrının girdisi yapın. BFS'teki gerçek hata buydu.
2. **`SpawnActor` BeginPlay'i değişkenler atanmadan çalıştırır.** Kurulum ayrı bir
   init fonksiyonuna (`InitTile`) alınmalı.
3. **Karakterin EventGraph'ı asla DSL'den geçirilmemeli.** DSL yazıcısı Enhanced Input
   event gövdelerini boş görüyor; round-trip `IA_Move → Move` bağlantısını siler.
   O grafikte yalnızca cerrahi `create_node` / `connect_pins` kullanın.
4. **PIE açıkken Blueprint derlemeyin.** Aktörler yeniden örneklenirken sahte
   "Accessed None" hataları üretiyor.
