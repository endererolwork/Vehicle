# Vehicle Simulator

Unreal Engine 5.3.2 ile C++ yazılmış zırhlı araç demosu. Araçta fizik tabanlı sürüş, kule ve namlu kontrolü, top atışı, sürücü ve nişancı rolleri ve listen server multiplayer var. Blueprint sadece mesh, input asset'leri ve görsel efekt bağlamak için kullanılıyor, oyun mantığının hepsi C++ tarafında.

## Screenshots

Görüntüler ProvingGround haritasında oyun çalıştırılarak alındı.

### Multiplayer çatışma

| | |
|---|---|
| ![Nişancı nişangahından düşman tanka isabet](Docs/media/combat_hit_gunner_sight.jpg) | ![Düşman tankın atışı, sürücü kamerası](Docs/media/combat_enemy_fire.jpg) |
| Client nişancı nişangahı, merminin düşman tanka isabeti | Listen server sürücü kamerası, düşman tank ateş ediyor |
| ![Yanan enkaz](Docs/media/combat_burning_wreck.jpg) | ![Client tarafında namlu ateşi](Docs/media/combat_client_muzzle.jpg) |
| Vurulan aracın yanan enkazı | Client tarafından görülen namlu ateşi |

### Tank mekanikleri

| | |
|---|---|
| ![Rampaya çıkış](Docs/media/mech_ramp.jpg) | ![Hendek geçişi](Docs/media/mech_ditch.jpg) |
| Rampaya çıkarken öne kalkan gövde ve palet tozu | Hendeği çapraz geçerken yana yatan gövde |
| ![Sürücü kamerası](Docs/media/mech_driver_dust.jpg) | ![Nişancı nişangahı](Docs/media/mech_gunner_sight.jpg) |
| Sürücü üçüncü şahıs kamerası, palet tozu | Nişancı koltuğu, nişangah ve artı işareti |

## Kurulum

1. Projeyi UE 5.3.2 ile açın, editör modülü derlemek isterse onaylayın (ya da `Vehicle_Simulator.sln` üzerinden Development Editor olarak derleyin).
2. Editör `Content/Maps/ProvingGround` haritasıyla açılır. `BP_GameMode` zaten `ArmoredGameMode`'dan türüyor ve harita bu GameMode'u kullanıyor, ek bir ayar gerekmiyor.

Kullanılan pluginlerin hepsi Epic'in kendi pluginleri: ProceduralMeshComponent (arazi), GameplayCameras (atış sarsıntısı), PythonScriptPlugin ve EditorScriptingUtilities (sadece editörde, haritayı kuran script için).

## Çalıştırma

Editörde Play menüsünden Net Mode'u `Play As Listen Server`, oyuncu sayısını 2 yapın. Biri host, biri client olarak açılır.

Herkes oyuna izleyici olarak girer. Tab'a basınca boş olan ilk koltuğa oturursunuz (önce sürücü, sonra nişancı). Koltuktayken Tab'a basmak diğer koltuğa geçirir. Koltuk doluysa ekranda uyarı çıkar. Aynı tankı iki oyuncu birlikte kullanabilir: biri sürer, diğeri ateş eder.

## Kontroller

| Rol | Klavye / fare | Gamepad | İşlev |
| --- | --- | --- | --- |
| Sürücü | W / S | Sağ tetik / sol tetik | Gaz ve geri vites |
| Sürücü | A / D | Sol stick | Dönüş |
| Sürücü | Space | A | Fren |
| Nişancı | Fare | Sağ stick | Kule ve namlu |
| Nişancı | Sol tık | Sağ tetik | Ateş |
| Ortak | Tab | Y | Koltuk değiştir |
| Ortak | C | Sağ stick'e basma | 3rd person ve nişangâh arasında geçiş |

Tuşlar `Content/Input` altındaki `IMC_Driver`, `IMC_Gunner` ve `IMC_Common` içinde. Kod tarafı sadece input action'ları dinliyor, yeni tuş eklemek için C++'a dokunmak gerekmiyor.

## Kod yapısı

```
Source/Vehicle_Simulator
  Vehicle/   ArmoredVehicle, VehiclePhysicsComponent, TurretComponent, VehicleCosmeticsComponent, GunnerPawn
  Weapon/    WeaponComponent, VehicleWeapon, ProjectileWeapon, Cannon, Projectile, CannonShell, ExplosiveShell
  Player/    ArmoredPlayerController
  Game/      ArmoredGameMode
  AI/        EnemyVehicleAIController
  UI/        ArmoredHUD
  World/     ProvingGroundTerrain
  Tests/     Otomasyon testleri
```

`AArmoredVehicle` sürücü koltuğu olan pawn. Kendi başına iş yapmıyor, işi bileşenlere dağıtıyor: `UVehiclePhysicsComponent` sürüşü, `UTurretComponent` kuleyi, `UWeaponComponent` atışı, `UVehicleCosmeticsComponent` de oyuna etkisi olmayan her şeyi (efektler, sesler, kamera sarsıntısı) yönetiyor.

Nişancı koltuğu ayrı bir pawn (`AGunnerPawn`). Bunun sebebi Unreal'da bir oyuncunun sadece possess ettiği pawn üzerinden server RPC çağırabilmesi. Araç bu pawn'ı server'da kendisi spawn ediyor. Nişancının kendi kamerası yok, aracın kameralarından bakıyor.

Rol ayrıca bir değişkende tutulmuyor, possess edilen pawn'dan okunuyor. Araçsa sürücü, `AGunnerPawn` ise nişancı, ikisi de değilse izleyici.

Tank mesh'leri +Y yönüne bakacak şekilde modellenmiş. Kule ve namlu bu yüzden +X'e bakan iki pivotla (`TurretPivot`, `BarrelPivot`) dönüyor, mesh'ler de bu pivotların altında -90 derece yaw ile duruyor. Namlu yönü ve namlu ucu pivottan okunduğu için mermi namlunun baktığı yerden çıkıyor.

### Fizik

Kök bileşen fizik simüle eden bir box. Altındaki 8 noktadan (her paletin altında 4) aşağı ray atılıyor ve her temas noktasına yay ve sönümleyici kuvveti uygulanıyor. Paletler ileri kuvveti hıza göre azalan bir tork eğrisiyle veriyor. Fren ve motor freni aracı durduracak kadar kuvvet uyguluyor, geri kaydırmıyor. Yana kayma, zeminin physical material sürtünmesine göre sönümleniyor, bu yüzden kaygan zeminde tank daha çok kayıyor. Dönüş, yaw hızını hedefe doğru çekerek yapılıyor. Pitch ve roll fizikte kalıyor, yani tank yokuşta ve engebede doğal şekilde eğiliyor.

Tüm değerler `FVehiclePhysicsConfig` içinde ve blueprint'ten ayarlanabiliyor. `bDrawDebug` açılınca süspansiyon ray'leri çiziliyor.

Collision box gövdenin alt kısmını kaplıyor. Tank dururken yaylar yaklaşık 20 cm sıkışık ve gövde yerden yaklaşık 25 cm yukarıda kalıyor, küçük tümsekleri süspansiyon karşılıyor.

### Multiplayer

- Sürücü input'u her frame unreliable RPC ile server'a gidiyor. Server bu input'u diğer client'lara replike ediyor, böylece her makine aynı kuvvetleri uyguluyor. Server'ın sonucu replicated movement ile düzeltme olarak geliyor.
- Kuleyi server döndürüyor. Hedef açıyı nişancı gönderiyor, kulenin bir dönüş hız limiti var. Client'lar replike edilen açıyı yumuşatarak gösteriyor.
- Atış tamamen server'da: reload kontrolü, mermi spawn'ı ve hasar. Namlu konumu ve yönü server'da hesaplanıyor, client'tan alınmıyor.
- Mermi replike ediliyor, ama uçuşu her client kendi tarafında aynı başlangıç hızıyla simüle ediyor. Pozisyon paketi gönderilmiyor.

### Silah ve balistik

Mermiler saniyede 220 metreyle ve tam yerçekimiyle uçuyor ve burunları hız yönüne bakıyor, uzak hedefe namluyu kaldırmak gerekiyor. `ACannonShell` çarpma açısına göre hasar veriyor: dik isabet tam hasar, 70 dereceden yatık isabet sekiyor ve hasar vermiyor. `AExplosiveShell` alan hasarı veriyor. Yeni silah eklemek için `UVehicleWeapon`'dan türetip `Fire` fonksiyonunu yazmak yeterli.

Atış anında namlu ucunda kısa bir ışık parlıyor ve yakındaki oyuncuların kamerası sarsılıyor (`UFireCameraShake`). Mürettebat tam sarsıntıyı alıyor, uzaklaştıkça azalıyor. Tank isabet alınca da mürettebatın kamerası kısa bir süre sarsılıyor.

Can sıfırlanınca araç kullanılamaz hale geliyor ve 8 saniye sonra doğduğu yerde tamir edilmiş olarak geri geliyor.

### Efektler

`Content/FX` altında Niagara efektleri var:

- `NS_MuzzleBlast`: atışta namlu ucunda ateş ve duman.
- `NS_ShellImpact`: merminin yere çarptığı yerde toz patlaması.
- `NS_TankHit`: tanka isabet ve tank yanınca çıkan patlama.
- `NS_Ricochet`: mermi tanktan sekince birkaç kıvılcım.
- `NS_TrackDust`: tank 150 cm/s üstünde giderken paletlerin arkasından toz.
- `NS_WreckFire` ve `NS_WreckSmoke`: yanan tankın üstünde ateş ve duman, tamir edilince kapanıyor.

Efektleri C++ oynatıyor. Tank efektleri `BP_ArmoredVehicle` içindeki CosmeticsComponent üzerinde, mermi efektleri `ACannonShell` blueprint'inde `GroundImpact`, `VehicleImpact` ve `Ricochet` alanlarında seçiliyor. Her alanda bir efekt ve bir ses var. Efektler sadece görsel, dedicated server'da oynatılmıyor. İsabet efektini her makine kendi mermisinin çarpmasıyla oynatıyor. Server mermiyi hemen silmiyor, gizleyip bir saniye sonra siliyor, böylece client'lar da kendi isabetlerini görüyor.

Efektler motorla gelen Starter Content'teki Cascade efektlerinden (P_Explosion, P_Fire, P_Smoke, P_Sparks) Epic'in Cascade to Niagara Converter plugin'i ile çevrildi. Çevirirken boyutları tanka göre büyütüldü ve renkleri biraz toprak tonuna çekildi. Plugin sadece çeviri için açıldı, projede açık değil. Kullandıkları materyal ve texture'lar `Content/FX/Materials` ve `Content/FX/Textures` altında.

### Sesler

`Content/Audio` altında tank sesleri var:

- `S_EngineLoop`: motor sesi. Tank dururken rölantide kısık, hızlandıkça sesi ve pitch'i artıyor. Gaza basınca tank hareket etmeden de biraz yükseliyor.
- `S_TrackLoop`: palet şakırtısı. Tank dururken ve havadayken duyulmuyor, hızla birlikte açılıyor ve şakırtı hızlanıyor.
- `S_CannonFire`: atış sesi, tank yanınca çıkan patlamada da kullanılıyor.
- `S_ShellImpact`: mermi isabeti.
- `S_Ricochet`: mermi tanktan sekince.
- `S_WreckFire`: yanan tankın üstünde dönen ateş sesi, tamir edilince duruyor.

Motor, palet ve sekme sesleri hazır bir dosyadan değil, editörün Python'uyla üretildi: motor 30 Hz'lik ateşleme darbeleri ve harmonikleri ile alçak frekanslı bir gürültüden, palet sesi saniyede 10 metalik tıkırtıdan oluşuyor. Atış, isabet ve ateş sesleri motorla gelen Starter Content'ten (Explosion01, Explosion02, Fire01).

Ses seviyesini ayarlamak için:

- Hepsini birden: `SC_TankSFX` sound class'ının Volume değeri (şu an 0.8).
- Tek bir sesi: ses dosyasının kendi Volume değeri.
- Motor ve palet: `BP_ArmoredVehicle` içinde CosmeticsComponent, Cosmetics|Sound kategorisi. Rölanti ve tam hızdaki ses ve pitch değerleri ile sesin en yükseğe çıktığı hız (`SoundFullSpeed`) buradan değişiyor.

Döngü seslerinin duyulma mesafesi `ATT_TankLoop` (yaklaşık 60 m), atış ve patlamalarınki `ATT_Blast` (yaklaşık 250 m) içinde. Aynı anda çalabilecek ses sayısı `SCon_TankLoops` (8) ve `SCon_TankShots` (6) ile sınırlı, fazlası olursa en kısık olan susuyor. Sesler de efektler gibi dedicated server'da çalmıyor.

### Düşman AI

Server'da çalışan basit bir controller. Doğduğu yerin etrafındaki noktalar arasında devriye geziyor. Görüş mesafesinde ve görüş hattında bir oyuncu tankı görürse yaklaşıyor, menzile girince duruyor, mermi düşüşünü hesaba katarak nişan alıyor ve namlu hedefe döndüğünde ateş ediyor. İki atış arasında 4 ile 7 saniye arası rastgele bekliyor, böylece oyuncunun saklanmaya vakti oluyor. Oyunda iki düşman tank var, oyuncunun 90 m önünde doğuyorlar.

## ProvingGround haritası

Yaklaşık 1,2 km genişliğinde, tankla sürmesi keyifli olsun diye engebeli yapılmış bir test sahası. Zemin `AProvingGroundTerrain` aktörü tarafından ProceduralMeshComponent ile üretiliyor:

- Perlin noise ile yuvarlak tepeler, orta boy tümsekler ve süspansiyonda hissedilen küçük pürüzler.
- Elle yerleştirilmiş birkaç rampa (sonunda ani düşüş var, hızlı girince tank havalanıyor), uzun hendekler ve tepecikler.
- Kenarlarda yükselen tepeler, haritadan dışarı çıkılamıyor.
- Siper olarak kullanılabilecek kayalar ve Military_Free paketinden konteyner, sandık, çadır, kule, tank enkazı gibi objeler. Bu mesh'lerin kendi simple collision'ı olmadığı için her birine sınırlarına göre bir box collider ekleniyor.
- Doğma noktasının çevresi daha düz, tank sakin bir yerde başlıyor.

Her şey sabit bir seed'den üretildiği için server ve client'lar aynı araziyi kendileri oluşturuyor, network üzerinden bir şey gönderilmiyor. Mesh haritaya kaydedilmiyor, oyun açılırken oluşuyor, bu yüzden harita dosyası küçük. Seed, boyut, tepe yüksekliği, rampa ve hendek listesi aktörün detay panelinden değiştirilebilir. Zemin rengi eğime ve yüksekliğe göre vertex color olarak hesaplanıyor (çimen, kuru çimen, toprak, kaya), `M_ProvingGround` materyali bunu iki katman noise ile çarpıyor.

Işık için Directional Light (atmosfer güneşi), Sky Atmosphere, gerçek zamanlı Sky Light, volumetric fog açık Exponential Height Fog, Volumetric Cloud ve sınırsız bir Post Process Volume var.

Eski `MainMap` hâlâ projede duruyor, World Settings'ten GameMode olarak `BP_GameMode` seçilirse orada da oynanabilir.

## Testler

`Source/Vehicle_Simulator/Tests` altında 6 otomasyon testi var: input sınırlama, namlu pitch sınırı, sekme açısı ve hasar çarpanı hesabı, pawn'dan rol çıkarma, arazinin deterministik olması ve kenarlarının yüksek olması, namlunun tankın önüne bakması. Editörde Session Frontend > Automation sekmesinden ya da komut satırından çalıştırılabilir:

```
UnrealEditor-Cmd.exe Vehicle_Simulator.uproject -ExecCmds="Automation RunTests Vehicle_Simulator; Quit" -unattended -nullrhi
```

## Bilinen eksikler

- AI navmesh kullanmıyor, engellerin etrafından dolaşamıyor.
- Client tarafında atış ve kule için prediction yok, yüksek ping'de gecikme hissedilir.
