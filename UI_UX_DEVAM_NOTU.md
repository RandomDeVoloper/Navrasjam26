# CTRL/DRIFT UI/UX — Devam notu

Tarih: 26 Aralık 2026

## İstek
Referans görseldeki özgün, minimalist eskitilmiş endüstriyel denizcilik dilinde oyun içi UMG arayüzünü uygula. Mevcut hareket, kamera, input, modül, checkpoint ve oyun mekaniklerini koru; sahte veri kullanma.

## İncelenenler ve mevcut durum
- GDD.md, ARCHITECTURE.md, CONTROLS.md ve PROJECT_STATUS.md incelendi. Belgeler çelişiyor: PROJECT_STATUS.md S03'ü başlanmadı olarak anlatıyor; CONTROLS.md daha ileri mekanikleri belgeliyor. Güncel kaynak ve editör esas alınmalı.
- Unreal Editor açıkken MCP sunucusu http://127.0.0.1:8000/mcp üzerinden yanıt verdi. Codex global MCP kaydı `unreal` adıyla eklendi; yeni oturumda araçların görünmesi için yeniden başlatma gerekebilir.
- Editörde açık harita `/Game/ThirdPerson/L_Sercu`. Sahnede CurrentZone, RaftGate, RaftSocket, RaftCharacter, RaftMotor, RaftRudder, RaftBattery ve RaftBrake aktörleri görüldü.
- Mevcut HUD `Source/NAVRASJAM/RaftHUD.cpp` ve `.h` içinde Canvas ile çiziliyor; `RaftCharacter.cpp` HUD sınıfını atıyor. Hedef metni `RaftGate::GetObjective` üzerinden geliyor. Gerçek durumları ilgili kaynaklardan dikkatle izle.
- Görseller `Content/Images` altında Pusula, Ok, Fren, Engine, Dümen ve Charge texture varlıkları olarak mevcut. Alfa, kenar ve içe aktarma ayarları henüz doğrulanmadı.
- UI uygulaması, değişiklikler ve PIE testleri henüz yapılmadı. Mevcut kullanıcı değişiklikleri: `Config/DefaultEngine.ini` değiştirilmiş, `.claude/` izlenmiyor; bunları koru.

## Yapılacaklar
1. Kaynak kodundaki HUD, modül sahipliği/kayıp, akıntı vektörü, ekipman kontrolü, hedef ve checkpoint akışlarını oku; event ve veri kaynaklarını belirle. Input atamalarını koru.
2. Referans ve mevcut ikonlarla yeniden kullanılabilir UMG Widget Blueprint bileşenleri oluştur: sol üstte dört durum ikonu; sol altta sabit pusula ve merkezi (0.5, 0.5) olan, gerçek dünya akıntısına göre yumuşak dönen ok ve m/s hızı; üst ortada gerçek hedef ve geçişleri.
3. Yalnız aktif ekipmanın gerçek hız/itki/yön/fren ve mevcut tuş bilgilerini göster; bırakınca yumuşak gizle. Kayıp modül komutlarını gösterme.
4. Her kalıcı modül kaybında uygun ikon ve açıklamalı, yaklaşık üç saniyelik, aynı kayıpta tekrarlanmayan alt orta bildirimi göster. Geçici sökme/taşımayı sarı, kalıcı kaybı soluk kırmızı çarpıyla ayırt et.
5. UI olaylarına dayan; yalnız gerekli sürekli animasyon/interpolasyonu güncelle. UMG ölçekleme, köşe/merkez anchor ve güvenli alanları düzenle. Mevcut debug çizimlerinin çakışmasını önle.
6. PIE'de mevcut ve eksik/taşınan/kaybedilen modülleri, akıntı yön ve hızını, tüm ekipmanları, hedef ve checkpoint geçişlerini doğrula. 1920×1080, 2560×1440 ve 1280×720 ekran görüntülerini inceleyip kayma/kesilmeleri düzelt.
7. Değişiklikleri, gerçek test sonuçlarını ve test edilemeyenleri belgele. Kullanıcının referans görseli bu konuşmanın ilk mesajında.

## Uygulama durumu (26 Aralık 2026, dal `feature/umg-hud`)

### Yapıldı (kod yazıldı, oyun hedefi derlendi, PIE'de HENÜZ test edilmedi)
- Canvas HUD kaldırıldı. `ARaftHUD` tek sahip: BeginPlay'de `URaftHudRoot` oluşturur, EndPlay'de kaldırır (PawnClientRestart'ta çoğalmaz).
- Bileşenler `RaftHudWidgets.h/.cpp` içinde, C++ ile kurulan `UUserWidget`lar: HudRoot, ModuleStatus (+ModuleCard), CurrentIndicator, EquipmentPanel, InteractionPrompt, Objective, NotificationQueue, GuideMarkers. Widget Blueprint DEĞİL (sapma; kod ile kurmak derleme dışı editör işi gerektirmiyor).
- Dünya içi rehber: `RaftGuide.h/.cpp` + `Content/CtrlDrift/Art/Materials/M_GuideGlow` (yarı saydam, derinlik testli: duvar arkasından görünmez).
- Küçük kaynak eklemeleri (kural değişmedi): `ARaftSocket::GetAcceptedModule`, `ERaftGatePhase`/`GetPhase`/`GetSocket`, `URaftCheckpoint::GetCaptureCount/GetRestoreCount`, `ARaftCharacter::GetPromptInfo` ve getter'lar, `NoticeSerial`.
- Texture'lar (Pusula, Ok, Fren, Engine, Dümen, Charge) LODGroup World → UI, NeverStream yapıldı.
- `NAVRASJAM.Build.cs`: `UMG` eklendi.

### Gerçek veri bağlantıları
- Modül konumu: `Raft->GetModules()`, `IsGiven()`, `GetCarriedModule()`; yoksa "Yerde". Kaynakta kalıcı kayıp yolu YOK; kırmızı çarpı yalnız modül hiç yoksa ("Yok").
- Akıntı: `Raft->GetDriftVelocity()` (cm/s → m/s), kuzey = dünya +X, ok kamera yaw'ından bağımsız; "Sakin" histerezisi 0.04/0.08 m/s; yalnız Batarya takılıyken gösterilir.
- Ekipman: Motor `GetThrottle`, Dümen `GetSteerAngle/MaxSteerAngle`, Fren `GetBrake`; "Sal hızı" = `GetVelocity().Size2D()/100`. Tuş adları `ARaftCharacter::Get*Key()` ile input'tan okunur (W/S, A/D yalnız IMC_Default doğrulamasıyla sabit yazıldı).
- Hedef: `RaftGate::GetObjective`; Give fazında modül adı + "al/sök → işaretli yuvaya taşı → yerleştir/onayla" + gerçek sonuç satırı (`GetAbilityName`).
- Bildirimler: modül konum geçişleri, `GetNoticeSerial`, checkpoint Capture/Restore sayaçları (Restore kuyruğu temizler).

### Gösterilmeyenler (veri yok)
- Batarya yüzdesi: `Charge` sabit 0.75, `SetCharge` çağıran yok → gösterilmiyor.
- `CanAddTile/CanRemoveTile`: C++ salda yok (eski BP_Raft'a ait); önizleme `Accepts/GetModule/LocksModule` ile.
- Pusula texture'ındaki doğu harfi "B" gibi görünüyor, varlık kusuru olabilir.

### Kontrast (yalnız tarayıcısız hesap)
Panel #14252C α0.88 üzerinde ana yazı ≥9.0, ikincil ≥6.5, aktif ≥4.7, uyarı ≥5.7, rehber ≥7.6. #D77973 en kötü zeminde 3.56 çıktı; yazıda #EA9A94 (≥4.95) kullanılıyor, #D77973 yalnız çizgi/çarpıda. Render kapıları (axe, taşma, duyarlı) çalıştırılamadı: ÖLÇÜLMEDİ.

### Henüz yapılmadı / doğrulanmadı
- Editor hedefi derlenmedi (editör açık; kapatılması gerekiyor). PIE testleri, çözünürlük ekran görüntüleri (1920×1080, 2560×1440, 1280×720), pause/ayar menüsü incelemesi yapılmadı.
- Açık harita `L_Niyazi` (gate yok): 12. madde (bırakma rehberi) orada test edilemez; `L_Sercu` gerekir.
- Hiçbir şey commit edilmedi. `Content/Sfx/SW_Dumen.uasset` ve `Config/DefaultEngine.ini` kullanıcıya ait, dokunulmadı.
