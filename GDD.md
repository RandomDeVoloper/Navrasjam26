# CTRL/DRIFT — Game Design Document

> **İlerlemek için kontrolü bırakmalısın.**  
> *To move forward, you must let go.*

| Belge bilgisi | Değer |
|---|---|
| Versiyon | 0.1 — Tasarım taslağı |
| Tarih | 26 Aralık 2026 |
| Proje | CTRL/DRIFT |
| Tema | Lost Control / Kontrol Kaybı |
| Ekip | Ayşe (Developer), Sercan (Game Artist) |
| Motor | Unreal Engine 5.8 (proje belgelerine göre) |
| Tür | Çevresel bulmaca, fizik tabanlı macera (öneri) |
| Platform / oyuncu | PC / tek oyunculu (öneri) |
| Hedef yapı | Birbirini izleyen kısa seviyeler (öneri) |
| Teknik başlangıç noktası | S02 tamamlandı; S03 proje durum belgesinde başlanmadı |

## 1. Belgenin kapsamı ve karar statüleri

Bu GDD, ekibin oyun vizyonunu, oyuncu deneyimini, mekaniklerini, seviye kurgusunu ve üretim hedeflerini tanımlar. Teknik kaynakların yerine geçmez; onlarla birlikte kullanılır.

- **[VİZYON]** Proje sahibinin konuşmada belirttiği ana oyun fikri.
- **[MEVCUT]** Yüklenen kaynak dosyalarda uygulanmış veya ölçülmüş olarak bildirilen durum. Bu belge hazırlanırken Unreal projesi bizzat çalıştırılmamıştır.
- **[ÖNERİ]** Taslak GDD'de geliştirilen ve ekip onayı bekleyen tasarım.
- **[AÇIK]** Karara bağlanması veya prototiple doğrulanması gereken konu.

Aksi belirtilmedikçe 3–12. bölümlerdeki ayrıntılı kurallar, seviyeler, değerler ve uygulama fikirleri **öneridir**, tamamlanmış özellik değildir. GDD'nin onaylanması mevcut teknik belgeleri kendiliğinden değiştirmez.

## 2. Oyun vizyonu

### 2.1. Kısa tanım [VİZYON]

Oyuncu okyanusta sürüklenen bir sal üzerindedir. Başlangıçta salın yönünü, hızlanmasını, yavaşlamasını ve diğer sistemlerini modüller aracılığıyla yönetebilir. Yolunu kesen çevresel bulmacaları çözmek için bu modülleri söküp başka mekanizmalarda kullanmak zorundadır.

Dümenini verdiğinde salı yönlendiremez; motorunu verdiğinde aktif olarak hızlanamaz; frenini verdiğinde aktif olarak yavaşlayamaz. Batarya da ayrı bir kontrol işlevinin kaybına neden olur. Seviyeler ilerledikçe oyuncu, sahip olduğu kontrol miktarı azalan bir sal ile okyanusun akıntılarına uyum sağlar.

### 2.2. Ayırt edici fikir

Geleneksel ilerleme yapısında oyuncu yeni güçler kazanır. CTRL/DRIFT'te ise ilerlemenin anahtarı sahip olduğu güçleri bırakmaktır. Her modülün iki değeri vardır:

1. **Sal üzerindeki değeri:** Oyuncuya belirli bir kontrol yeteneği sağlar.
2. **Çevredeki değeri:** Bir engeli ortadan kaldırmak veya yeni bir rotayı açmak için kullanılabilir.

Bir parçanın çevreye verilmesi hem başarı hem kayıp yaratır. Bu ikilik, oyunun temasını oyuncuya doğrudan deneyimletir.

### 2.3. Oyuncu deneyimi

Başlangıçta güven ve hâkimiyet; ilk fedakârlıkta tereddüt; sonraki bölümlerde kırılganlık, gerilim ve uyum; finalde kabullenme ve rahatlama. Anlatımın ağırlığı diyaloglara değil, değişen mekaniklere ve çevresel sunuma verilir.

### 2.4. Tasarım sütunları

| Sütun | Tasarım ilkesi | Başarı göstergesi |
|---|---|---|
| Kontrol kaybı | Her ana fedakârlığın oynanışta algılanabilir bir sonucu olmalı. | Oyuncu kaybettiği özelliği yardım metni olmadan fark eder. |
| İşlevsel fedakârlık | Parçalar yalnızca anahtar veya dekor değil, sal üzerinde gerçekten kullanılan sistemlerdir. | Oyuncu aynı modülü hem hareket sırasında hem bulmacada kullanır. |
| Doğayla uyum | Akıntılar okunabilir ve öğrenilebilir; rastgele ceza vermez. | Oyuncu rota ve zamanlama üzerinde tahmin yürütebilir. |
| Anlamlı etkileşim | Sal kontrolü azalırken karakter kontrolü ve çözüm üretme imkânı kalır. | Son bölüm bile tamamen pasif bir bekleme sekansı değildir. |
| Adil bulmaca | Oyuncu kaybın nedenini, çözümün sonucunu ve geri dönüş koşulunu anlayabilir. | Deneme-yanılma cezaları kısa, yumuşak ve geri alınabilir. |

### 2.5. Kapsam

**MVP:** Tam işlevli modüler sal, okunabilir akıntı, gerçek kayıp mekanikleri, modül taşıma ve yuvaları, dört fedakârlığın birbirini takip ettiği kısa seviye dizisi, checkpoint, temel HUD ve anlaşılır final.

**MVP dışı:** Açık dünya, çok oyunculu mod, kapsamlı hayatta kalma (açlık/susuzluk), üretim ağacı, dövüş, prosedürel okyanus, karmaşık gerçekçi dalga simülasyonu ve geniş envanter. S02'deki platform ekleme/sökme sistemi korunur; her seviyede zorunlu bir bulmaca olarak kullanılması gerekmez.

Hedef deneyim: ilk testte yaklaşık 15–25 dakikalık bir oyun. Bu süre tasarım hedefidir, ölçülmüş veri değildir.

## 3. Core gameplay loop

```mermaid
flowchart TD
    A[Okyanusta sürüklen ve çevreyi oku] --> B[Engeli ve gerekli modülü keşfet]
    B --> C[Salı uygun etkileşim konumuna getir]
    C --> D[Modülü sök ve taşı]
    D --> E[Modülü çevresel mekanizmaya yerleştir]
    E --> F[Geçidi aç ve kaybı deneyimle]
    F --> G[Kalan kontrollerle ve akıntıyla yeni rotayı çöz]
    G --> H{Seviye tamamlandı mı?}
    H -->|Hayır| C
    H -->|Evet| I[Checkpoint / sonraki seviye]
    I --> A
```

- **Anlık döngü:** Gözlem → hareket → konumlandırma → etkileşim → geri bildirim.
- **Seviye döngüsü:** Mevcut kabiliyetle giriş → engelin keşfi → fedakârlık → kaybı öğreten güvenli alan → kaybı zorlayan rota → çıkış.
- **Oyun döngüsü:** Tam kontrol → birikimli kayıp → çevresel ustalık → final.

Önemli: Fedakârlık bir menü seçimi veya kampanya sonunda otomatik kaldırılan yetenek değildir. Oyuncu modülle fiziksel etkileşim kurar ve yeni durumla aynı seviyede oynamaya devam eder.

## 4. Oyuncu, sal ve kontrol sistemleri

### 4.1. İki bağımsız kontrol katmanı

- **Karakter:** Yürüme, zıplama, taşıma, etkileşim. Ana modüllerin hiçbiri bu temel komutları kapatmaz.
- **Sal:** Aktif yönlendirme, itki, fren ve elektrikli rota desteği. Yalnızca ilgili modül takılı ve çalışır durumdaysa kullanılabilir.

Karakterin güvertede hareket etmesi, tek başına salın her yönde kontrol edilmesini sağlamamalı; aksi hâlde dümen kaybı anlamsızlaşır.

### 4.2. Başlangıç salı [MEVCUT]

S02 salı 3×3 (9 platform) olarak başlar. Her platform 200×200×25 cm, toplam sal güvertesi yaklaşık 6×6 metre. Üst sınır 25 platformdur. Ortogonal bağlantı zorunludur; merkezi Core (0,0) sökülemez. Başlangıçtaki gerçek modül koordinatları:

| Modül | Koordinat (X,Y) |
|---|---|
| Motor | (-1,0) |
| Dümen | (-1,1) |
| Fren | (-1,-1) |
| Batarya | (0,-1) |
| Yapısal merkez (Core) | (0,0) |

```text
                 Y = +1          Y = 0          Y = -1
X = -1           Dümen           Motor          Fren
X =  0           Platform        CORE           Batarya
X = +1           Platform        Platform       Platform
```

Bu şema koordinatları gösterir, ekran yönünü göstermez. Modüller şu anda görsel işaretçilerdir; aşağıdaki davranışlar yapılacak mekaniklerdir.

### 4.3. Modül kaybı matrisi [ÖNERİ]

| Modül | Takılıyken | Sökülünce | Çevresel kullanım örneği | Hâlâ mümkün olan |
|---|---|---|---|---|
| Dümen (Rudder) | Aktif yaw / rota yönlendirme | Oyuncu kaynaklı yönlendirme kapanır. | Su geçidini açan mekanik kol | Akıntıyla sürüklenme, motor, fren |
| Motor (Motor) | İleri yönde aktif itki | Aktif hızlanma kapanır; hız aniden sıfırlanmaz. | Su çarkını veya pompayı çalıştırma | Akıntı, pasif sürüklenme, varsa fren |
| Fren (Brake) | Hareketi aktif azaltma, geçici konumlama | Elle yavaşlatma kapanır; pasif su direnci sürer. | Hareketli kapağı tutan kilit | Akıntı, doğal direnç, çevresel mekanizmalar |
| Batarya (Battery) | Önerilen elektrikli rota/akıntı göstergesi ve güverte ışığı | Bu elektrikli yardımcılar kapanır. | Enerjisiz geçit terminalini besleme | Fiziksel çevre işaretlerini okuyabilme |
| Core | Salın yapısal bağlantı merkezi | Sökülemez. | Yok | Temel güverte ve karakter etkileşimi |

**Batarya bağımlılığı [AÇIK]:** Motorun enerji kaynağı belgelerde tanımlanmamıştır. Bu GDD, motorun kendi yakıt/enerji kaynağı olduğu ve bataryanın bağımsız olarak rota göstergesi (akıntıyı önceden gösteren kısa menzilli elektronik destek) ile aydınlatmayı beslediği modeli önerir. Böylece motor daha önce kaybedilmiş olsa bile batarya kaybı anlamlıdır. Elektrikli motor seçilecekse batarya erken söküldüğünde motor da kapanmalıdır; seviye sıralaması ve bağımlılık testleri bu karara göre güncellenir. İki model aynı anda uygulanmamalıdır.

Rota göstergesi bir rota çizip otomatik pilot gibi kontrol sağlamaz. Batarya yokken de fiziksel su izleri, şamandıralar ve akıntı hareketleri okunabilir kalmalıdır. Erişilebilirlik için zorunlu HUD, kontrol bildirimleri ve checkpoint sistemi bataryaya bağlı değildir.

### 4.4. Yetenek matrisi — önerilen kampanya

| Seviye bitişi | Dümen | Motor | Fren | Batarya | Sonuç |
|---|---|---|---|---|---|
| L00 | Var | Var | Var | Var | Tam kontrol |
| L01 | Yok | Var | Var | Var | Yön akıntıya/çevresel kuvvete bağlı |
| L02 | Yok | Yok | Var | Var | İtki kaybı |
| L03 | Yok | Yok | Yok | Var | Aktif hız yönetimi yok |
| L04 | Yok | Yok | Yok | Yok | Aktif sal kontrolü yok |
| L05 | Yok | Yok | Yok | Yok | Çevre ile tamamlanış |

Kontrol kaybı sayısı, doğrudan eşit zorluğa veya fiziksel olarak ölçülmüş kontrol yüzdesine karşılık gelmez.

### 4.5. Modül yaşam döngüsü ve kuralları

| Durum | Sal kabiliyeti | Geçiş |
|---|---|---|
| Takılı / Installed | Aktif (bağımlılık şartlarına göre) | Uygun etkileşimle sökülür. |
| Taşınıyor / Carried | Kapalı | Uyumlu çevre yuvasına veya eski sal yuvasına yerleştirilebilir. |
| Geçici bırakılmış / Dropped | Kapalı | Yalnızca kurtarılabilir güvenli konumda bırakılabilir; tekrar alınabilir. |
| Çevreye verilmiş / Committed | Kalıcı kapalı | Bulmaca tamamlanır, geri alma yalnızca checkpoint sıfırlamasıyla. |

- Aynı anda bir modül taşınması önerilir; sınırsız envanter yoktur.
- Modül söküldüğü **anda** kabiliyet kapanır. Yeniden takma yalnızca henüz kalıcı olarak verilmemiş modüllerde geçerlidir.
- Modül tipi ve uygun yuva açık görsel işaretle gösterilir. Yanlış tip reddedilir; modül tüketilmez.
- Kalıcı verme işleminin öncesinde sonuç gösterilir: ör. “Dümen verilecek — yön kontrolü kaybolacak.”
- Çevresel terminal, gerekli modülün varlığı ve önceki bulmaca koşulları doğrulanmadan kilitlenmemelidir.
- Doğru yerleştirmede modül sahipliği ve kabiliyet değişimi ile kapının açılması tek mantıksal işlem olarak yürütülür; kısmi başarısızlıkta geri alınır.
- Modül taşıyan platform, S02 kuralına uygun olarak sökülemez. Modül sökülürse platformun modül işgali kaydı senkronlanır; platformun diğer bütünlük kuralları aynen kalır.
- Fedakârlık sonrasında bulunması gereken çıkış rotası, kaybedilen modülü tekrar gerektirmemelidir.

## 5. Okyanus hareketi ve fizik

### 5.1. Tasarım modeli

Okyanus salı sürekli hareket ettiren temel etkendir. MVP'de tam hidrodinamik simülasyon yerine ayarlanabilir akıntı alanları, salın yatay hızı, yaw ve su direnciyle çalışan kontrollü model yeterlidir.

Akıntı bir kuvvet/akış hedefi olarak tanımlanır; salın konumu tek kaynak üzerinden güncellenir. Hareket zaman adımına göre hesaplanır. Aşağıdaki denklemler uygulama kodu değil, davranış sözleşmesidir:

- Hız değişimi = akıntının etkisi + motor itkisi + frenin karşı etkisi + su direnci.
- Yaw değişimi = çevresel dönme etkisi + mevcutsa oyuncu yönlendirmesi.
- Aktif fren hızı sıfıra çekebilir ancak akıntının kendisini silmez; söküldüğünde aktif karşı kuvvet uygulanmaz.
- Motor yokken akıntı salı yine hızlandırabilir; kaybolan şey oyuncunun **aktif** hızlandırmasıdır.
- Dümen yokken akıntı, girdap veya çarpışma salı döndürebilir; kaybolan şey oyuncunun **aktif** yön komutudur.
- Modül kaybında hız veya yön vektörü aniden resetlenmez. Yalnızca ilgili kontrol katkısı kaldırılır.

### 5.2. Çevresel öğeler

| Öğe | İşlev | Öğretim / okunabilirlik |
|---|---|---|
| Akıntı hacmi/alanı | Salı belirli yön ve şiddette taşır. | Köpük, su izi, hareketli yüzen nesneler |
| Yavaş akıntı cebi | Etkileşim ve düşünme için güvenli bölge. | Durgun su ve ritmik işaretler |
| Girdap | Yanal kuvvet ve çevresel yaw uygular. | Dairesel köpük, renk ve ses |
| Kaya, enkaz | Rotayı sınırlar, çarpışma tehlikesi. | Kontrastlı siluet ve yaklaşma sesi |
| Geçit / su kapısı | Modül bulmacasının açtığı rota. | Kilit, uygun yuva, mekanik hareket |
| Çevresel sabitleme noktası | Salı işlem sırasında güvenli tutar. | Belirgin rıhtım veya otomatik tutucu |

Rıhtım tutucusu, salın fren modülü yerine kullanılabilen taşınabilir yeni bir kontrol değildir; yalnızca tasarlanmış etkileşim bölgesinde çalışır ve güç kaybını genel oynanışta hükümsüz kılmaz.

### 5.3. Çarpışma, hasar ve kilitlenme

Önerilen ilk sürümde kayalar rotayı engeller, darbeler görsel/işitsel tepki verir; geri dönülemez durumlarda checkpoint yeniden yüklenir. S02'deki `Health` ve `MaxHealth` henüz aktif hasar sistemi değildir. Geniş fiziksel parçalanma veya hasarla modül kaybı MVP için şart değildir; zorunlu kayıplar oyuncunun bilinçli eylemiyle gerçekleşmelidir.

## 6. Seviye tasarımı

**[ÖNERİ]** Altı seviyeli doğrusal kampanya; L00 eğitim, L01–L04 birer fedakârlık ve L05 final. Seviyeler ayrı haritalar veya tek haritanın checkpoint'li bölümleri olabilir. Harita geçişi yöntemi açıktır. Aşağıdaki bölüm isimleri, mekanizmalar ve süreler taslak değerlerdir.

### L00 — Full Control / Tam Kontrol (2–3 dk)

- **Giriş:** Dört modül mevcut, sakin akıntı.
- **Hedef:** Salın kontrolünü öğrenip liman ağzına ulaşmak.
- **Akış:** İleri itkiyle akıntıya karşı kısa mesafe → dümenle şamandıradan dönme → frenle güvenli cepte durma → bataryanın rota desteğini fark etme.
- **Geri bildirim:** Her modülün sal üzerindeki görsel durumu ve kontrol bağlamı okunur.
- **Çıkış:** Fedakârlık yok; dört modülle L01'e geçilir.

### L01 — Let Go / Yönünü Bırak (3–4 dk)

- **Giriş:** Dört modül.
- **Engel:** Mekanik su kapısının kolu eksik.
- **Fedakârlık:** Oyuncu salı rıhtım cebine getirir, dümeni sökerek kapıdaki uyumlu kola yerleştirir. Kapı açılır, dümen geri alınamaz.
- **Kayıp sonrası oynanış:** Yön komutu etkisizdir. Motor ve frenle zamanlamayı ayarlayarak iki farklı akıntının yönlendirdiği geniş S rotasından geçilir. Akıntının istenen rota için yeterli olduğu fiziksel olarak gösterilir.
- **Risk ve telafi:** İlk akıntı kolu güvenli; yanlış zamanlamada çarpışma yerine geri döndüren cep veya checkpoint.
- **Çıkış:** Dümen yok, diğer üç modül mevcut.

### L02 — Powerless / İtki Kaybı (3–4 dk)

- **Giriş:** Dümen yok.
- **Engel:** Atıl su pompası/çark, akıntının güvenli geçide ulaşmasını engelliyor.
- **Fedakârlık:** Motor uyumlu mekanik yuvaya takılır; akıntının güvenli kolu açılır.
- **Kayıp sonrası oynanış:** Oyuncu gaz veremez; mevcut hız doğal kuvvetlerle değişir. Freni doğru noktada kullanıp bırakmak suretiyle salın iki akıntı arasında geçişi zamanlanır. Yön komutuna ihtiyaç yoktur.
- **Risk ve telafi:** Rota hızı, motor olmadan yeterli yol almaya olanak verir; girilmesi imkânsız ters akıntı bulunmaz.
- **Çıkış:** Dümen ve motor yok; fren ve batarya mevcut.

### L03 — No Return / Geri Dönüş Yok (3–4 dk)

- **Giriş:** Yön ve itki kayıp.
- **Engel:** Hareketli geçit sabitlenemiyor.
- **Fedakârlık:** Sal doğal akıntıyla sabitleme cebine girer. Fren modülü, geçidin mekanik kilidine yerleştirilir.
- **Kayıp sonrası oynanış:** Sal artık aktif duramaz. Oyuncu rıhtım kolunu doğru yaklaşma anında çalıştırır; kapı ve su akışı salı bir sonraki koridora taşır. Elektronik rota göstergesi yaklaşma tahminini destekler.
- **Risk ve telafi:** Geçit etkileşim penceresi okunabilir ve kaçırıldığında yeniden deneme mümkündür; yol boyunca durmayı zorunlu kılan bir koşul bulunmaz.
- **Çıkış:** Yalnızca batarya mevcut.

### L04 — Last Spark / Son Kıvılcım (3–4 dk)

- **Giriş:** Yalnızca elektrikli rota desteği/aydınlatma mevcut.
- **Engel:** Son güvenli akıntıyı açacak terminal enerjisiz.
- **Fedakârlık:** Doğal olarak yavaşlayan bir cebin içindeki sabit terminale batarya yerleştirilir; son su kapısı açılır.
- **Kayıp sonrası oynanış:** Elektronik rota göstergesi ve sal ışığı kapanır. Oyuncu akıntı köpüğü ve çevresel ışık/şamandıra desenine göre bir fiziksel akış kolunu seçip etkileşimle yönlendirir. Karakter kontrolü korunur; tüm gemi komutları devre dışıdır.
- **Risk ve telafi:** Düşük ışıkta kritik ipuçları kaybolmaz; alternatif görsel işaretler ve erişilebilir HUD kalır.
- **Çıkış:** Dört modülün hepsi çevreye verilmiştir.

### L05 — Drift / Teslimiyet (1–3 dk)

- **Giriş:** Aktif sal yeteneklerinin hiçbiri yoktur.
- **Hedef:** Son çıkışa, yalnızca doğal akıntı ve karakter etkileşimleriyle ulaşmak.
- **Bulmaca:** Oyuncu akıntının hareketini gözlemleyip uygun anda saldan erişilen çevresel kolu çalıştırır. Kol, önceden görülen iki akış kolundan güvenli olanını açar; bu işlem salın kendisine dümen/itki/fren kazandırmaz.
- **Final:** Sal sakin suya sürüklenir; mekanik sesler yerini doğal seslere bırakır. Oyuncu başarıyı kendi son eyleminin sonucu olarak görür.
- **Başarı koşulu:** Son mekanizma doğru durumdayken sal çıkış alanına ulaşır. Önceki modüllerden herhangi birinin tekrar takılması gerekmez.

### 6.1. Seviye üretim kontrol listesi

Her bölüm için level designer şu öğeleri tanımlar:

- Başlangıç modül seti ve sal konumu/yönü/hızı.
- Akıntı rotası, güvenli cep, engel ve çıkış.
- Gerekli modül, etkileşim yuvası ve terminal geri bildirimi.
- Fedakârlık öncesi ve sonrası ayrı oynanabilir alan.
- İzin verilen kontrol setiyle tamamlanabilir çözüm.
- Yanlış modül, yanlış zamanlama, düşme ve ulaşılamayan rota durumlarının telafisi.
- Checkpoint tutarlılığı ve kayıtlı modül durumu.

## 7. Giriş ve kamera

### 7.1. Kaynaklarda kayıtlı kontroller [MEVCUT]

| Giriş | İzometrik BP_ThirdPersonCharacter | L_Sercu / ARaftCharacter |
|---|---|---|
| WASD | Kameranın dünya yaw'ına göre yürüyüş (IA_Move) | Kameranın baktığı yöne göre yürüyüş |
| Space | Zıplama (IA_Jump) | Zıplama |
| Fare | Sabit kamera nedeniyle görünür etkisi yok | Kamera döndürme |
| C | Kaynakta belirtilmiyor | Birinci / üçüncü şahıs geçişi |
| Zoom | Yok | Kaynakta doğrulanmamış |

Enhanced Input varlıkları Content/Input/ altında ve S01/S02'de korunmuş.

### 7.2. Yeni kontroller [ÖNERİ]

| Giriş | İşlev |
|---|---|
| WASD | Karakter hareketi |
| Space | Zıplama |
| E | Bağlamsal etkileşim / modül alma / terminal kullanma |
| F | Uygun modülü sökme veya bırakma |
| R | Taşınan modülü uyumlu yuvaya takma |
| Ok tuşları (yer tutucu) | Sal yönlendirme ve ileri itki |
| Sol Shift (yer tutucu) | Sal freni |
| Esc | Duraklatma, checkpoint'i yeniden başlatma |

Tuşlar kesin değildir; karakter ve salın aynı anda kontrol edilmesi veya modül başında ayrı kontrol bağlamı kullanılması prototipte denenmelidir. Kayıp modülün girdisini kullanmak başka modülün hareketini tetiklemez ve kısa, tekrarsız geri bildirim verir. Enhanced Input akışları korunur.

### 7.3. Kamera kararı [AÇIK]

ARCHITECTURE(1).md, S02'de Blueprint-only izometrik yapıyı ve Source klasörünün bulunmadığını belirtir; CONTROLS(1).md ise L_Sercu haritasında C++ ARaftCharacter sınıfını kaydeder. Belgeler farklı geliştirme kollarını veya anlık durumları anlatıyor olabilir. Kesin proje mimarisi ve ana oyun haritası Unreal'da doğrulanmalıdır. MVP için öneri, akıntıları ve güverteyi aynı anda okuyabilmek amacıyla mevcut izometrik BP_ThirdPersonCharacter + Lvl_ThirdPerson hattını kullanmaktır; L_Sercu sistemi bu kararla otomatik olarak silinmez.

## 8. UI/UX ve geri bildirim

- **HUD:** Küçük hedef metni, dümen/motor/fren/batarya durumları ve bağlamsal etkileşim.
- **Modül durumları:** Takılı, taşınıyor, kalıcı kayıp. Yazı/ikon ve biçim değişimiyle anlaşılır; sadece renge dayanmaz.
- **Etkileşim:** Doğru yuva yakınken giriş ipucu, yanlış yuvada gerekçe, kalıcı fedakârlık öncesinde kayıp uyarısı.
- **Kaybın hissi:** Kısa ikon değişimi, modülün saldaki boş yuvası, sesin kesilmesi ve davranış değişimi birlikte kullanılır.
- **Erişilebilirlik:** Kamera hareketleri ve titreşim azaltılabilmeli; kritik akıntı yönleri renk dışında hareket/desenle de gösterilmeli; yazılar okunabilir olmalı. Rota desteği kaybolduğunda temel HUD kaybolmamalı.
- **Duraklatma:** Devam et, checkpoint'e dön, ayarlar ve çıkış (öneri).

## 9. Görsel ve işitsel yön

### 9.1. Görsel tasarım [ÖNERİ]

Stilize, okunabilir ve düşük detaylı deniz ortamı. Okyanus büyük ve baskın, sal küçük ve kişisel hissedilir. Başlangıçta sal ekipmanları düzenli ve canlı renklerle ayırt edilir. Kayıp ilerledikçe boş soketler, azalan ışıklar ve doğal ortam baskın hâle gelir.

| Varlık grubu | Sercan için teslim hedefi |
|---|---|
| Sal platformu | 200×200×25 cm'lik grid ile uyumlu modüler model |
| Motor/dümen/fren/batarya | Silueti ayırt edilebilen dört model, soketle uyumlu pivot |
| Terminal | Dört modül tipiyle okunabilir görsel eşleşme, kilitli/açık durum |
| Okyanus | Akıntı yönü, yavaş cep ve girdap için VFX/materyal |
| Engeller | Kaya, enkaz, şamandıra ve geçitler |
| Karakter, UI | Taşıma pozu/animasyonları, etkileşim ve kayıp ikonları |

Mevcut mimaride TileMesh ve ModuleMesh değiştirilirken çarpışma sistemi ayrı tutulur. Gerçek modellerin ölçeği ve pivotu uygulamada doğrulanmalıdır.

### 9.2. Ses

Aktif motor sesi, mekanik dümen ve fren sesleri, elektrik uğultusu, modül kilidi, kapı açılması, dalga ve ahşap gıcırtıları. Sökülen modülün sesi sonlanır. Müzik ve ortam tasarımı finalde sadeleşir; tamamen sessizleştirme zorunlu değildir. Kritik işaretler ses olmadan da anlaşılabilir olmalıdır.

## 10. Başarısızlık ve checkpoint

- Seviye başında checkpoint; uzun bölümlerde fedakârlık sonrası güvenli ara checkpoint opsiyoneldir.
- Kayıt içeriği: seviye ID, checkpoint ID, salın transform ve gerekli hız durumu, modül sahipliği/durumları, terminal ve kapı durumları, platform yerleşimi, karakterin güvenli spawn noktası; hasar etkinleşirse ilgili değerler.
- Yükleme birbirini tutan dünya durumunu oluşturur: verilmiş modül hem salda hem terminalde aynı anda bulunmaz.
- Modül taşıma sırasında düşme ya da kaybolma oyuncuyu kalıcı olarak kilitlemez; güvenli iade veya checkpoint.
- Denize düşen karakterin sala geri konması L_Sercu için belgelenmiştir; izometrik hatta aynı davranış doğrulanmamıştır. MVP için güvenli güverte noktasına geri dönme önerilir. Salın kendisi kurtarılamıyorsa checkpoint.
- Checkpoint yeniden başlatma, oyuncu tarafından her zaman erişilebilir olmalıdır.
- L01–L05 arasında ilerleyen kayıt, kaybedilmiş modülleri yeniden üretmez. Yeni oyun ise dört modülle başlar.

## 11. Sistem tasarımı ve teknik sözleşmeler

Yeni varlık ve fonksiyon adları öneridir; mevcut Blueprint'leri yeniden yaratmak veya isimlerini değiştirmek zorunlu değildir.

### 11.1. Mevcut altyapının kullanımı

| Sorumluluk | Mevcut sınıf/veri | Yeni hedef |
|---|---|---|
| Sal sahipliği ve grid | BP_Raft, Tiles dizisi, TileReserve | Modül sahipliği ve hareket kabiliyetlerinin tek kayıt kaynağı |
| Platform | BP_RaftTile, ModuleSocket, bHasModule | Modül sökme/takma ile bHasModule tutarlılığı |
| Modül | BP_RaftModule, ModuleName (görsel) | Tip, durum, taşıyıcı/yuva referansı ve yetenek |
| Karakter | BP_ThirdPersonCharacter veya doğrulanacak ARaftCharacter | Mevcut moving-base davranışını koruyan etkileşim/taşıma |
| Okyanus | Gerçek sistem S03'te bekliyor | Akıntı hacimleri ve tek hareket çözümleyicisi |
| Çevresel etkileşim | Interactions klasörü boş (S02) | Tip kontrollü yuvalar / terminal, geçit olayları |
| UI | S02 belgesinde klasör boş | Modül ve hedef durumunu gösteren HUD |
| Checkpoint | Belgede doğrulanmış sistem yok | Seviyeler arası durum ve güvenli reset |

### 11.2. Önerilen mantıksal arayüz

- `GetControlCapabilities()`: takılı, çalışır ve bağımlılıkları sağlanan modüllerden Steering/Thrust/Brake/ElectricAssist yeteneklerini türetir.
- `CanDetachModule(Module)` / `DetachModule(Module)`: varlık, sahiplik, erişim ve taşıma koşullarını doğrular; başarılıysa ilgili kabiliyet hemen kapanır.
- `CanInstallModule(Module, Socket)` / `InstallModule(...)`: tip ve yuva durumunu doğrular; yalnızca geçici sökülen modüller sala tekrar takılabilir.
- `CommitModuleToTerminal(Module, Terminal)`: uyum ve sahipliği doğrular, kayıp durumunu ve bulmaca sonucunu birlikte uygular.
- `ResolveRaftMovement(DeltaTime)`: yeteneklerden bağımsız akıntıyı ve yeteneğe bağlı aktif katkıları birleştirir.
- `CaptureCheckpoint()` / `RestoreCheckpoint()`: tutarlı sal, modül, terminal ve karakter durumunu saklar/yükler.

MCP araç kısıtlarına göre enum/struct yerine editor üzerinden düzenleme veya sade int/name ve diziler kullanılabilir; veri semantiği sabit kalmalıdır. Modül yetenekleri birden çok yerde bağımsız bool'lar hâlinde kopyalanıp çelişmemelidir; UI için türetilmiş anlık durum kullanılmalıdır.

### 11.3. Hareket entegrasyonu

S02 test hareketi varsayılan kapalıdır; gerçek akıntı sistemi ile aynı anda çalışmamalıdır. S03, zamanlayıcı veya kontrollü güncelleme tercihini profilleme ve mevcut Event Tick kaldırma kararıyla uyumlu şekilde belirlemeli; frame-rate'ten bağımsız hareketi ve karakter taşımasını yeniden test etmelidir. Karakter sal aktörüne attach edilmiyor; UE moving-base korunmalıdır. PlayerStart güverteye uygun yerleştirilmeli ve sal hareketi karakterin güvenli doğumu ile uyumlu başlatılmalıdır.

## 12. Kabul testleri

Bu bölüm yeni özellikler için **önerilen** test planıdır; sonuçlar henüz ölçülmemiştir. Her testte başlangıç durumu, girdiler, gözlenen sonuç, PASS/FAIL ve video/log kaydedilir. S02'deki geçmiş PASS sonuçları Bölüm 13'tedir.

| ID | Kabul testi | Başarı koşulu |
|---|---|---|
| CT-01 | Tam modüllü salı akıntısız testte yönlendir, hızlandır, frenle. | Üç hareket kabiliyeti ayrı ayrı fark edilebilir, elektrikli destek çalışır. |
| CT-02 | Akıntı alanında girdi vermeden ilerle. | Akıntı yönünde pasif hareket gerçekleşir; sal durduk yere aktif itki uygulamaz. |
| CT-03 | Dümeni sök ve yön komutu ver. | Oyuncu kaynaklı yaw katkısı sıfır; çevresel yaw mümkün; diğer yetenekler etkilenmez. |
| CT-04 | Motoru sök ve itki komutu ver. | Aktif itki sıfır; mevcut momentum ve akıntı davranışı devam eder. |
| CT-05 | Freni sök, fren komutu ver. | Aktif fren kuvveti sıfır; pasif direnç korunur. |
| CT-06 | Motor zaten yokken bataryayı sök. | Onaylanan batarya işlevi (öneride rota desteği/ışık) kapanır ve ayrı bir kayıp hissedilir. |
| CT-07 | Modülü sök ve terminale vermeden sala geri tak. | Takılıyken yetenek geri gelir; bir modülden iki kopya oluşmaz. |
| CT-08 | Yanlış tipte modülü terminale yerleştirmeyi dene. | Terminal açılmaz, modül tüketilmez; açık ret bildirimi. |
| CT-09 | Doğru modülü terminale ver. | Terminal bir kez açılır, ilgili kabiliyet kapalı ve modül geri alınamaz; tekrar etkileşim çoğaltmaz. |
| CT-10 | Dört kayıp sonrasında WASD, zıplama ve çevre terminali. | Karakter etkileşimi çalışır; sal girdileri aktif hareket katkısı üretmez. |
| CT-11 | S02 platform kurallarını modül alındıktan ve takıldıktan sonra dene. | Core, modüllü ve oyunculu platform, kopma, komşuluk, çakışma kuralları bozulmaz. |
| CT-12 | Hareketli sal üzerinde dur, yürü, zıpla; düz ve dönüşlü akıntı. | Girdisiz ayakta dururken moving-base kayma/fall regresyonu yok; örnekler eşzamanlı veya tutarlılık filtresiyle alınır. |
| CT-13 | Checkpoint: modül takılı, verilmiş ve (destekleniyorsa) taşınır durumdan reset. | Modül sahipliği, kapı, sal ve karakter tutarlı; açık yetenek doğru. |
| CT-14 | Denize düş, modülü yanlış yerde bırak, geçit zamanını kaçır. | Güvenli geri dönüş/reset sağlanır; kalıcı softlock yok. |
| CT-15 | L00–L05'i tek koşuda tamamla. | Her seviyenin çıkışına sadece izin verilen kabiliyetlerle ulaşılır. L05 oyuncu eylemi gerektirir. |
| CT-16 | Ön planda 30 ve 60 FPS hedef koşullarında aynı hareket senaryosu. | Önerilen tolerans: eşit oyun süresinde kat edilen yol farkı ≤ %5; taşıma bozulmaz. |
| CT-17 | Kamera ve HUD'ı köşelerde, hareket sırasında, her kayıp durumunda incele. | Karakter ve kritik hedef görünür; modül kaybı yalnızca renkle ifade edilmez. |
| CT-18 | Paketli sürümde açılış → oynanış → reset → final. | İlerlemeyi engelleyen hata yok; geçici test hareketi/debug varsayılan kapalı. |

**Önerilen kullanıcı testi:** Oyunu daha önce görmemiş 5 oyuncuyla kısa test. En az 4 oyuncu yardım almadan ilk fedakârlığı çözebilmeli ve kaybettiği kabiliyeti doğru tarif edebilmelidir. Her bölümde kayıp öncesi/sonrası kontrol algısı, neden-sebep anlaşılması, başarısızlık noktaları ve süre not alınır. Bu eşik bir prototip ölçütüdür, istatistiksel bir başarı garantisi değildir.

**Softlock kontrolü:** Her zorunlu fedakârlıktan sonra kalan yetenekler tablosu üzerinden çıkış rotası doğrulanır; etkileşim sırasında akıntı yüzünden erişilemeyen modül veya zorunlu duruş şartı oluşmamalıdır.

## 13. Mevcut teknik durum — kaynaklara dayalı

### 13.1. Sprintler [MEVCUT]

| Sprint | Durum | Kanıt / kapsam |
|---|---|---|
| S01 | Tamamlandı | İzometrik kamera ve kameraya göre WASD (PROJECT_STATUS(1).md) |
| S02 | Tamamlandı | Modüler sal, platform ekleme/sökme ve bütünlük; PIE test sonuçları kaydedilmiş |
| S03 | Başlanmadı (25 Aralık durum belgesi) | Gerçek akıntı, motor, dümen, fren, batarya, engeller ve modül etkileşimi |

S02 modülleri yalnızca görsel temsildir. Eski sabit +Y sürüklenmesi kaldırılmış; geçici test hareketi yerel +X yönünde, varsayılan 150 cm/s ve 15°/s dönüş; zamanlayıcı 0.016667 sn; ilk 2 sn gecikmeli; bEnableTestMovement varsayılan false. Bu geçici hareket gerçek akıntı değildir.

### 13.2. S02 doğrulanmış sonuçları (belgedeki kayıt)

| Test | Sonuç |
|---|---|
| B — Core sökülemez | PASS |
| H — Modüllü platform sökülemez | PASS |
| A — Serbest köşe sökülür | PASS |
| C-setup — (0,1) sökülür | PASS |
| C — Tek bağlantı köprüsü sökülemez | PASS |
| D — Geçerli komşuya ekleme | PASS |
| E — Dolu koordinat reddedilir | PASS |
| F — Komşusuz koordinat reddedilir | PASS |
| G — Sadece çapraz temas reddedilir | PASS |
| Z — Platform geri takılır, bütünlük korunur | PASS |
| P — Oyuncu üstündeki platform sökülemez | PASS |

Son durum: 9 platform, 9 platform aktörü, dört görsel modül, bütünlük 1.0. Sal döndürülmüş durumdayken de grid üretimi doğrulanmış. Düz hareket sırasında 958 cm yol üzerinde 26 örnek alınmış; dönme testinde yaklaşık 195° dönüş boyunca tutarlı örneklerde göreli ofset değişmemiş. Z ofseti 104.7 cm; düşme gözlenmemiş. Timer sonrası 3847 cm'lik taşıma testinde de düşme olmamış. Bunlar S02'nin geçici hareketiyle ölçülen sonuçlardır, S03 gerçek fiziğini doğrulamaz.

### 13.3. Mevcut mimari ve kısıtlar

- BP_Raft, BP_RaftTile, BP_RaftModule ve BP_ThirdPersonCharacter belgelerde hatasız derlenmiş.
- Izgara tek kayıt kaynağı Tiles dizisi; BFS ile Core bağlantısı kontrol edilir. Sökülen platformlar TileReserve kullanılarak havuzlanır.
- Çarpışma ayrı bileşende, görsel mesh collision kapalıdır; sanat üretimini kolaylaştırır.
- Dispatcher'lar parametresizdir; dinleyici sal verisini okur.
- MCP'nin MAP, struct/enum üyesi ekleme ve dispatcher parametreleri konusundaki belgelenmiş sınırları göz önünde bulundurulmalı.
- İzometrik kamera boom 2600, pitch -55°, yaw -45°, FOV 35, takip yarıçapı 450 cm; sal merkezini takip eder, sınır dışına çıkan karakteri aşan miktarda izler. 3×3 saldan büyük salda yarıçapın yeniden ayarlanması gerekir.
- Enhanced Input EventGraph DSL round-trip ile bozulabilir; cerrahi değişiklik kullanılmalı. PIE çalışırken Blueprint derlenmemeli.
- S02'de Event Tick kaldırılmış; bCanEverTick derleme sonrasında yeniden true olabilmekte. bStartWithTickEnabled false kalır. Tick önceliğinin moving-base katkısı izole edilmemiştir.

### 13.4. Doğrulanmamış ve açık teknik kalemler

- Çapraz yürüme hızı, 60 FPS/akıcılık ölçümü, kamera kadrajının görsel kontrolü, fiziksel kopan platform sürüklenmesi test edilmemiştir.
- PROJECT_STATUS belgesinin sonunda geçen 281.5 cm taşıma kayması notu, geçici hareket testlerinin PASS sonuçlarıyla beraber yeniden değerlendirilmelidir; S03 regresyon testi yapılmadan kapalı kabul edilmemeli.
- L_Sercu C++ ve izometrik Blueprint-only kaynak farklılığı doğrulanmalıdır.
- PlayerStart'ın güverte üstündeki 92 cm payı nedeniyle ilk hareket öncesinde yere basma sorunu belgelenmiştir. 2 sn gecikme geçici çözüm.
- Arka plan CPU kısıtlaması nedeniyle düşük FPS ve temporal smear gözlenmiştir; performans testi ön planda yapılmalıdır.
- World Partition external actor değişiklikleri için elle Save All, geçici BP_SpikeTest için Content Browser'dan silme kaynakta bekleyen işlemlerdir. Bu GDD ile gerçekleştirilmedi.
- Gerçek modül taşıma/sökme, terminal etkileşimleri, hasar, akıntı, level akışı, checkpoint ve HUD yapılacak iş olarak ele alınır.

### 13.5. MCP yapılandırması

Yüklenen .mcp(1).json, HTTP üzerinden yerel bir Unreal MCP sunucusuna bağlanmayı tanımlar. Bu bir oyun içi veri dosyası, seviye tanımı veya mekanik konfigürasyonu değildir. MCP'nin erişilebilir olduğu bu çalışma sırasında test edilmemiştir. Oyun tasarım kararları JSON'dan çıkarılmaz; geliştirme otomasyonu kaynak belgelerdeki sınırlar gözetilerek yürütülür.

## 14. Geliştirme yol haritası

S01/S02 tamamlanmış olarak kaynaklardan aktarılmıştır. S03 ve sonrasının kapsamı önerilen üretim planıdır. Aşağıdaki sprint bölümleri mevcut S03 kapsamındaki büyük işleri daha küçük teslimlere ayırır; kesin takvim veya ekip taahhüdü değildir.

| Aşama | Teslim | Çıkış ölçütü |
|---|---|---|
| S03A — Teknik karar + hareket | Ana harita/karakter hattı, akıntı alanı, raft hareket çözümleyicisi, dümen/motor/fren | CT-01–05 ve CT-12; test hareketiyle gerçek hareket çakışmaz |
| S03B — Batarya + modül durumları | Batarya işlevi onayı, yetenek matrisi, modül işgal durumu, gerçek sökme/takma | CT-06, CT-07, CT-11 |
| S04 — Dikey kesit | Modül taşıma, uyumlu terminal, kapı, HUD, L00/L01 greybox | CT-08–10; dümen kullanımı → fedakârlık → dümen olmadan rota oynanabilir |
| S05 — Kampanya ve reset | L02–L05 greybox, checkpoint, düşme/reset, başlangıç ve çıkış koşulları | CT-13–15; tüm kayıplar arka arkaya tamamlanabilir |
| S06 — Görsel/işitsel üretim | Sal ve modül modelleri, çevre, akıntı işaretleri, UI, animasyon, ses | CT-17; görsel okunabilirlik ve her kaybın algılanması |
| S07 — Kalite ve teslim | Kullanıcı testi, softlock, performans, paketleme ve düzeltmeler | CT-16–18 ve tüm önceki testlerin regresyonu |

### 14.1. Ekip önerisi

- **Ayşe / Developer:** Hareket tabanı, kabiliyetler, modül ve terminal durumları, input, checkpoint, test ve paketleme.
- **Sercan / Game Artist:** Görsel dil, grid uyumlu varlıklar, modül/terminal görsel eşleşmesi, akıntı VFX, UI ve çevresel sunum.
- **Ortak:** Seviye greybox, bulmaca çözümü, oyun hissi, kullanıcı testi ve scope kararları.

Dikey kesit bitmeden dört seviyenin tüm görsel varlıklarını üretmek yerine, L01 üzerinden temel kayıp döngüsü doğrulanmalıdır.

### 14.2. Öncelik sırası

1. Ana kamera/harita ve batarya kararını netleştir.
2. Akıntı ile mevcut moving-base davranışını gerçek hareket altında doğrula.
3. Modül kaybı ve geri takmanın fiziksel etkisini test et.
4. L01'de dümenin kapıya dönüşümünü baştan sona oynanabilir yap.
5. Test sonucuna göre diğer kayıpları ve checkpoint'i ekle.
6. Sanat ve sesle okunabilirliği güçlendir; paketli sürümü test et.

## 15. Riskler ve tasarım kararları

| Risk | Azaltma |
|---|---|
| Modüller birbirinin işlevini anlamsızlaştırır | Bağımsız kabiliyet matrisi; özellikle batarya kaybını L04'te test et. |
| Kontrol kaybından sonra oyuncu pasif bekler | Her bölümde gözlem, fiziksel etkileşim ve zamanlama; finalde zorunlu oyuncu eylemi. |
| Akıntı kestirilemez, kayıp haksız hissedilir | Tutarlı alanlar, köpük/şamandıra ipuçları, güvenli cepler, kısa reset. |
| Yanlış modül verme veya taşıma sırasında kaybolma softlock yaratır | Tip kontrolü, onay, kurtarma ve checkpoint; tek sahiplik durumu. |
| Mevcut sal taşıması gerçek akıntıda bozulur | CT-12/16, doğru PlayerStart, tek hareket çözümleyicisi. |
| İki karakter sistemi arasında geliştirme bölünür | Ana hattı S03 başında seç; diğer hattı izinsiz silme. |
| Görsel üretim mekaniklerden önce büyür | İlk dikey kesit greybox; aynı modül ve terminal dilini yeniden kullan. |

## 16. Onay bekleyen kararlar

| Karar | Önerilen varsayılan | Durum |
|---|---|---|
| Ana kamera/harita | İzometrik BP_ThirdPersonCharacter / Lvl_ThirdPerson | Açık; L_Sercu doğrulanacak |
| Motor–batarya bağımlılığı | Bağımsız motor enerjisi, bataryanın rota desteği ve ışığı | Açık |
| Fedakârlık sırası | Dümen → Motor → Fren → Batarya | Açık; kullanıcı örnekleriyle uyumlu taslak |
| Kayıpların kalıcılığı | Terminale verilince kampanya boyunca kalıcı; checkpoint ile reset | Açık |
| Seviye sayısı | Eğitim + dört kayıp + final (6) | Açık |
| Kontrol bağlamı | Karakter ve sal girdileri bağımsız | Açık; tuş düzeni test edilecek |
| Hareket yaklaşımı | Okunabilir kontrollü fizik/akıntı modeli | Açık |
| Hasar | MVP'de kontrollü çarpışma ve reset; karmaşık parçalanma sonra | Açık |
| Görsel stil / hedef süre | Stilize, yaklaşık 15–25 dk | Açık |
| Seviye geçişi | Tutarlı checkpoint ve birikimli modül durumu | Açık; tek harita/ayrı harita seçilecek |

Tasarım onayında bu tablo ekipçe güncellenmeli. Henüz onaylanmamış ayrıntılar mevcut Unreal varlıklarını değiştirmek için tek başına yeterli talimat sayılmaz.

## 17. Kaynaklar ve belge yönetimi

- **PROJECT_STATUS(1).md** — 25 Aralık 2026, sprint durumları, geçmiş PIE sonuçları, ölçümler ve bilinen sınırlar.
- **ARCHITECTURE(1).md** — S02 Blueprint sınıfları, fonksiyonları, varlık düzeni, hareket ve kamera mimarisi.
- **CONTROLS(1).md** — Enhanced Input, izometrik karakter ve L_Sercu kontrolleri, geliştirici ayarları.
- **.mcp(1).json** — yerel Unreal MCP bağlantı tanımı.
- **Proje sahibi ile GDD konuşması** — Lost Control teması, okyanusta sürüklenme ve modül fedakârlıkları; önceki taslak seviye ve sistem fikirleri.

Orijinal dosyalar değiştirilmemiştir. Teknik ilerleme PROJECT_STATUS belgesinde, gerçek uygulama mimarisi ARCHITECTURE belgesinde, kesin kontroller CONTROLS belgesinde, tasarım kararları bu GDD'de takip edilmelidir.

---

**Son tasarım ilkesi:** Oyuncu okyanusu kontrol edemediğinde bile oyun üzerindeki iradesini kaybetmemelidir. Kontrol kaybı başarısızlık değil, ilerlemenin bedelidir.
