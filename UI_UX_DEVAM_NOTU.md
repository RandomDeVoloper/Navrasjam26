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
