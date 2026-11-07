# mangoX — Faz 0–2 Rehberi

Bu belge, şu ana kadar ne inşa ettiğimizi anlatır: hangi modüller var, ne işe yarıyorlar,
eski koddan neyi neden attık ve kararların arkasındaki gerekçeler. Okuma süresi ~15 dk.
Ayrıntılı plan için `docs/design.md`, kurallar için `CLAUDE.md`.

---

## 1. Kısaca neredeyiz

| Faz | Sonuç |
|-----|-------|
| 0 — Denetim & plan | Eski kod denetlendi, yeniden yazım planı onaylandı (`docs/design.md`). |
| 1 — Temel | CMake derlemesi, `core` (assert, log, epsilon), `math` (Vec2, Rot2, Transform2) + testler. |
| 2 — Cisimler & adım | `World`, statik/dinamik cisimler, kuvvetler, sabit zaman adımı, determinizm ve "adımda sıfır bellek ayırma" testleri. |

Henüz **çarpışma yok**: cisimler yerçekimi ve kuvvetlerle hareket eder ama birbirinin
içinden geçer. Çarpışma Faz 3'te, çözücü (solver) Faz 4'te, pencere/çizim Faz 5'te gelir.

Bağımlılık yönü (her katman yalnızca solundakileri kullanabilir):

```
core → math → collision (Faz 3) → physics → platform → render → app
```

Her katman ayrı bir CMake hedefidir. Simülasyon katmanları GLFW/GL başlık yollarını hiç
görmez; yani fizik koduna yanlışlıkla `#include <GLFW/glfw3.h>` yazılırsa derleme hata
verir. Testler (`mangox_tests`) yalnızca simülasyon kütüphanelerine bağlanır — bu da
çekirdeğin "headless" (grafiksiz) çalıştığının kanıtıdır.

---

## 2. Eski koddan ne silindi, neden

Eski kod `pre-rewrite` etiketinde duruyor; referans olarak oradan bakılabilir.

| Silinen | Neden |
|---------|-------|
| `Makefile` | Yalnızca Linux'ta çalışıyordu (`-lX11`, `find`, `gcc`). Windows'ta derlenemiyordu. Yerine CMake geldi. |
| `collision/` (circle, aabb, sat) | Tespit ve tepki iç içeydi (çarpışma kodu `Body`'yi değiştiriyordu). Daire çarpışmasında **işaret hatası** vardı (B cismi yanlış yöne itiliyordu, momentum korunmuyordu). SAT dönmeyi hiç hesaba katmıyordu. Temas noktası yoktu → tork, sürtünme, istifleme imkânsızdı. |
| `physics/body.hpp` | Ters kütle yoktu, her yerde `/ mass` vardı → kütle 0 ise Inf/NaN. Statik cisim ifade edilemiyordu. `update()` `Body`'yi kopya olarak döndürüyordu. |
| `renderer/` | `Shader` kopyalanabiliyordu → aynı GL programı iki kez siliniyordu. `Window` yarım kurulmuş halde kalabiliyordu. Platform ve çizim karışıktı. |
| `main.cpp` | İçinde simülasyon yoktu; doğrudan GL çağrıları yapıyordu. |
| `vec3/vec4/mat4/quat` | Kaliteleri fena değildi ama 2D motorda kullanılmıyorlar ve kenar durumları test edilmemişti. Kuralları (sütun-major, w-sonda) CLAUDE.md'ye yazıldı; 3D fazında testleriyle geri gelecekler. |
| `examples/polygon_demo.c` | C dilinde, raylib'e bağlı ve artık var olmayan başlıkları içeriyordu — derlenmiyordu. |
| `PLAN.md` | Durum bilgisi tek yerde olsun diye CLAUDE.md'ye taşındı. |

Korunan tek şey `.clang-format` ve eski matris/kuaterniyon **kuralları**.

---

## 3. Modüller ve public API

Tüm kod `mx` namespace'inde. Include yolları `src/`'ye göre: `#include "math/vec2.hpp"`.

### 3.1 `core/` — altyapı

**`assert.hpp` — `MX_ASSERT(koşul, "mesaj")`**
Debug'da açık, Release'de kapalı. Kapalıyken koşul **hiç çalıştırılmaz** (yan etkisi
olan ifade yazmayın).

```cpp
MX_ASSERT(mass > 0.0f, "dinamik cismin kütlesi pozitif olmalı");
```

**`setAssertHandler(handler)`** — assert başarısız olunca ne olacağını değiştirir.
Varsayılan: log + `std::abort()`. Testler, istisna fırlatan bir handler takar:

```cpp
test::ScopedAssertCatcher catcher;   // tests/test_helpers.hpp
CHECK_THROWS_AS(world.step(0.0f), test::AssertFired);
```

**`log.hpp` — `logInfo / logWarning / logError`** — printf biçimli. Yalnızca sayı ve
işaretçi kabul eder; `std::string` geçmek derleme hatasıdır (printf ile tanımsız davranış
olurdu).

```cpp
logInfo("cisim sayısı=%d dt=%.4f", world.bodyCount(), dt);
```

**`numeric.hpp`** — sayısal toleranslar:

```cpp
kEpsilon            // 1e-6f: bundan kısa uzunluk "sıfır" sayılır
kRelativeTolerance  // 1e-5f: approxEqual'ın varsayılan bağıl toleransı
kUnitTolerance      // 1e-4f: |v|² ile 1 arasındaki izin verilen fark
isFinite(x);                     // NaN/Inf değilse true
approxEqual(a, b);               // mutlak VEYA bağıl tolerans içinde mi; NaN/Inf → false
```

**`fixed_timestep.hpp` — `FixedTimestep`** — ana döngünün saati:

```cpp
FixedTimestep clock(1.0f / 60.0f);          // en fazla 4 adım/kare (varsayılan)
const int steps = clock.advance(frameSeconds);
for (int i = 0; i < steps; ++i) world.step(clock.stepSeconds());
const float a = clock.alpha();              // [0, 1): çizimde ara değer için
clock.droppedSeconds();                     // yetişemeyip atılan toplam süre
```

### 3.2 `math/` — yalnızca başlık dosyaları

**`scalar.hpp`** — `kPi`, `lerp(a, b, t)` (uç noktalarda tam: `lerp(a,b,1) == b`).

**`vec2.hpp` — `Vec2 {x, y}`** — düz struct, varsayılan değeri sıfır, değerle geçilir.
Operatörler `+ - *` (skalerle), `+= -= *=`; fonksiyonlar serbest:

```cpp
Vec2 a{1.0f, 2.0f}, b{3.0f, 4.0f};
dot(a, b);              // 11
cross(a, b);            // skaler: 3D çapraz çarpımın z bileşeni
cross(omega, r);        // ω × r: dönen cismin r noktasının hızı
perp(a);                // +90° (saat yönü tersi) döndürülmüş
length(a); lengthSquared(a); distance(a, b);
normalize(a);           // |a| < kEpsilon ise sıfır vektör döner (NaN değil)
auto [dir, len] = directionAndLength(a);   // tek sqrt ile ikisi birden
lerp(a, b, t); min(a, b); max(a, b);
isValid(a); isNormalized(a); approxEqual(a, b);
```

**`rot2.hpp` — `Rot2 {c, s}`** — dönme = (cos θ, sin θ):

```cpp
Rot2 q = makeRot(0.5f * kPi);   // 90°
rotate(q, v);  invRotate(q, v); // yerel → dünya, dünya → yerel
mul(q, r);                      // önce r, sonra q (açılar toplanır)
invMul(q, r);                   // r'nin q'ya göre farkı
angle(q);                       // [-π, π]
q = integrate(q, omega * dt);   // birinci derece + yeniden normalize
nlerp(q1, q2, t);               // çizim için ara değer
```

**`transform2.hpp` — `Transform2 {p, q}`** — dünya = q·yerel + p:

```cpp
Transform2 xf{Vec2{1, 2}, makeRot(0.3f)};
transformPoint(xf, local);      // yerel nokta → dünya
invTransformPoint(xf, world);   // dünya → yerel
mul(A, B);                      // önce B, sonra A
invMul(A, B);                   // B'yi A'nın çerçevesinde ifade et (narrowphase bunu kullanacak)
interpolate(prev, cur, alpha);  // çizimde iki adım arası
```

### 3.3 `physics/` — cisimler ve dünya

**`settings.hpp`** — `kMaxRotationPerStep` (π/4 rad/adım), `kDefaultMaxLinearSpeed`
(400 m/s).

**`body.hpp`** — public tipler:

```cpp
BodyId id;                 // {index, generation}; varsayılanı asla geçerli değil
BodyType::Static / BodyType::Dynamic
MassData{mass, center, rotationalInertia};   // eylemsizlik kütle merkezine göre
BodyDef def;               // type (varsayılan Static!), position, rotation,
                           // linearVelocity, angularVelocity, damping'ler, gravityScale
```

Aynı dosyada iç depolama yapıları da var (`BodyState`, `BodySim`, `BodyMeta`) — Faz 4
çözücüsü dizilere erişebilsin diye public; oyun kodu bunlara dokunmaz.

**`world.hpp` — `World`**:

```cpp
WorldDef wd;  wd.gravity = {0, -9.81f};  wd.bodyCapacity = 256;
World world(wd);                      // kopyalanamaz, taşınabilir

BodyDef def;  def.type = BodyType::Dynamic;  def.position = {0, 10};
BodyId box = world.createBody(def);
world.setMassData(box, MassData{2.0f, Vec2{}, 0.5f});

world.applyForce(box, Vec2{0, 50}, worldPoint);  // + tork üretir
world.applyForceToCenter(box, f);  world.applyTorque(box, t);
world.applyLinearImpulse(box, J, p); world.applyAngularImpulse(box, j);  // anında etki

world.step(1.0f / 60.0f);            // asla bellek ayırmaz

world.getTransform(box);  world.getPreviousTransform(box);
world.getLinearVelocity(box);  world.getWorldCenter(box);  world.getMassData(box);
world.setTransform(box, pos, rot);   // ışınlama; önceki dönüşümü de sıfırlar
world.destroyBody(box);  world.isValid(box);   // → false
```

`step()` sırası: önceki dönüşümleri kaydet → hızları entegre et (yerçekimi, kuvvet,
sönümleme) → *(Faz 4: çözücü buraya)* → hız sınırları + konumları entegre et → kuvvetleri
sıfırla.

---

## 4. Temel tasarım kararları ve çözdükleri sorunlar

**Rot2 (açı yerine cos/sin çifti).** Açıyı durum olarak saklasaydık her cisim için her
adımda `sin`/`cos` hesaplamamız ve açıyı ±π'de sarmamız gerekirdi. `Rot2` doğrudan dönme
matrisinin iki sayısıdır; birleştirme çarpmadır, sarma yoktur. 3D'deki birim
kuaterniyonun tam karşılığıdır: entegrasyon birinci derece + yeniden normalize. Bedeli:
`integrate` Δ yerine atan(Δ) kadar döndürür — normal hızlarda hata ihmal edilebilir
(0.01 rad/adımda %0.003), açısal hız sınırı da hatayı sınırlar.

**`Vec2 / float` operatörü yok.** CLAUDE.md "her bölmeyi sıfıra yakın paydaya karşı
koru" diyor. `v / s` operatörü bu korumayı gizlerdi. Bunun yerine çağıran taraf tersini
açıkça hesaplar ve kontrolünü orada yapar: `v * (1.0f / len)` ancak `len >= kEpsilon`
olduktan sonra. `normalize` sıfır vektörde NaN değil sıfır döndürür.

**Değiştirilebilir assert handler.** Varsayılan davranış "yüksek sesle başarısız ol"dur
(log + abort). Ama "geçersiz `BodyId` kullanınca assert ateşleniyor mu?" gibi şeyleri
test etmek de istiyoruz; abort test programını öldürürdü. Testler istisna fırlatan
handler takar. Handler normal dönerse yine abort edilir — bozuk invariant'la devam
edilmez.

**Epsilon'lar tek yerde ve anlamlarıyla.** Rastgele `1e-5` sabitleri yerine her
toleransın bir adı ve gerekçesi var (`kEpsilon` = 1 µm, fiziksel toleransların çok altında,
float gürültüsünün üstünde). Sayısal olanlar `core/numeric.hpp`'de, fiziksel ayarlar
`physics/settings.hpp`'de. `approxEqual` NaN/Inf için her zaman false — bu bir testin
yakaladığı gerçek bir hataydı (sonsuz için bağıl sınır da sonsuz olup her şeyi kabul
ediyordu).

**Sabit zaman adımı + adım sınırı.** Simülasyon her zaman aynı `dt` ile ilerler → kare
hızından bağımsız ve deterministik. Yavaş bir kare (örn. breakpoint) sonraki karede çok
sayıda adıma yol açar, o kare daha da yavaşlar → "ölüm sarmalı". `maxStepsPerFrame` bunu
keser: fazla süre atılır (oyun bir an yavaşlar), `droppedSeconds()` ile görülebilir.
`alpha()` çizimin son iki durum arasında yumuşak geçiş yapmasını sağlar.

**`BodyId` nesilleri (generation).** Çıplak indeks kullansaydık, silinen bir cismin
yuvası yeni bir cisme verildiğinde eski tutamaç sessizce **başka bir cismi** gösterirdi.
Her silmede yuvanın nesil sayacı artar; eski tutamaç `isValid` ile reddedilir ve Debug'da
assert ateşlenir. Boş yuvalar LIFO sırayla yeniden kullanılır → aynı çağrı dizisi her
zaman aynı indeksleri verir (determinizm).

**Cisim veri düzeni (erişim kalıbına göre gruplama).** Veriler tek bir büyük `Body`
struct'ı yerine üç dizide:
- `BodyState` (hız, açısal hız) — çözücü bunu her iterasyonda okur/yazar; küçük ve bitişik.
- `BodySim` (dönüşüm, kütle merkezi, ters kütle/eylemsizlik, kuvvetler) — entegrasyonda.
- `BodyMeta` (tür, nesil) — soğuk veri.

Her float için ayrı dizi (tam SoA) seçmedik: çözücü cisimlere temas çiftleri üzerinden
rastgele indeksle ulaşır; `v.x`, `v.y`, `ω` ayrı dizilerde olsaydı bir önbellek satırı
yerine üç satır okunurdu. Ayrıca **kütle merkezi** entegre edilir, köken ondan türetilir —
merkezi kayık cisimler doğru döner.

**Sönümleme `v / (1 + c·dt)`.** Basit `v · (1 − c·dt)` formülü `c·dt > 1` olunca hızın
işaretini çevirir (cisim ters yöne fırlar). Bölme formu exp(−c·dt)'nin Padé yaklaşımıdır;
her `c·dt ≥ 0` için kararlıdır, payda ≥ 1 olduğundan bölme güvenlidir.

**Statik cisimler.** Ters kütle ve ters eylemsizlik 0 — hiçbir yerde kütleye bölme yok.
Statik cisme kuvvet/hız/kütle uygulamak sessizce yok sayılır (oyun kodu cisim kümelerine
filtrelemeden etki uygulayabilsin diye); `setTransform` ise her cisimde çalışır.

**Hız sınırları.** 400 m/s ve π/4 rad/adım. Normal oyunda asla devreye girmezler; amaçları
patlayan bir simülasyonun Inf/NaN'a gitmesini engellemek (Box2D'nin yaptığı gibi).

**Ne doğruladık?** Serbest düşüş, yarı-örtük Euler'in kapalı formuyla eşleşiyor (açık
Euler farklı sonuç verirdi). 60 cisimli bir sahne iki kez çalıştırılınca **bit düzeyinde
aynı** sonuç veriyor. 200 cisimle 300 adımda **sıfır** heap ayırma. Testlerin gerçekten
hata yakaladığını görmek için kodu bilerek bozduk (adıma ayırma ekleme, açık Euler'e
geçme) — ilgili testler başarısız oldu.

---

## 5. Okuma sırası

Önce oku (sırayla, ~1 saat):

1. **`CLAUDE.md`** — kurallar ve kararların özeti. Özellikle *Math & Conventions*.
2. **`src/math/vec2.hpp`** → **`rot2.hpp`** → **`transform2.hpp`** — kısa, her şeyin temeli.
3. **`src/core/numeric.hpp`** ve **`assert.hpp`** — toleranslar ve assert kuralları.
4. **`src/physics/body.hpp`** → **`world.hpp`** → **`world.cpp`** — asıl simülasyon.
   `world.cpp` içinde önce `step`, `integrateVelocities`, `integratePositions`'a bakın.
5. **`src/core/fixed_timestep.hpp/.cpp`** — ana döngü nasıl sürülecek.
6. **`tests/physics/test_integration.cpp`** ve **`test_determinism.cpp`** — davranışın
   çalıştırılabilir tarifi.

Göz atmak yeterli:

- `src/core/log.*`, `src/core/assert.cpp` — mekanik.
- `tests/math/*`, `tests/core/*` — ilgili fonksiyonu merak ederseniz.
- `tests/alloc_counter.*`, `tests/test_helpers.hpp` — test altyapısı.
- `CMakeLists.txt`, `CMakePresets.json`, `cmake/CompilerWarnings.cmake` — derleme
  bayraklarının nedenleri dosya yorumlarında.
- `docs/design.md` — Faz 0 denetiminin tamamı ve sonraki fazların planı (referans).

Atlayabilirsin:

- `third_party/doctest/` — harici kütüphane.
