# Vehicle Simulator

Unreal Engine 5.3.2 ile C++ yazılmış zırhlı araç demosu. Araçta fizik tabanlı sürüş, kule ve namlu kontrolü, top atışı, sürücü ve nişancı rolleri ve listen server multiplayer var. Blueprint sadece mesh, input asset'leri ve görsel efekt bağlamak için kullanılıyor, oyun mantığının hepsi C++ tarafında.

## Kurulum

1. Projeyi UE 5.3.2 ile açın, editör modülü derlemek isterse onaylayın (ya da `Vehicle_Simulator.sln` üzerinden Development Editor olarak derleyin).
2. Editör `Content/Maps/ProvingGround` haritasıyla açılır. `BP_GameMode` zaten `ArmoredGameMode`'dan türüyor ve harita bu GameMode'u kullanıyor, ek bir ayar gerekmiyor.

Kullanılan pluginlerin hepsi Epic'in kendi pluginleri: ProceduralMeshComponent (arazi), GameplayCameras (atış sarsıntısı), PythonScriptPlugin ve EditorScriptingUtilities (sadece editörde, haritayı kuran script için).

## Çalıştırma

Editörde Play menüsünden Net Mode'u `Play As Listen Server`, oyuncu sayısını 2 yapın. Biri host, biri client olarak açılır.

Herkes oyuna izleyici olarak girer. Tab'a basınca boş olan ilk koltuğa oturursunuz (önce sürücü, sonra nişancı). Koltuktayken Tab'a basmak diğer koltuğa geçirir. Koltuk doluysa ekranda uyarı çıkar. Aynı tankı iki oyuncu birlikte kullanabilir: biri sürer, diğeri ateş eder.

## Kontroller

| Rol | Tuş | İşlev |
| --- | --- | --- |
| Sürücü | W / S | Gaz ve geri vites |
| Sürücü | A / D | Dönüş |
| Sürücü | Space | Fren |
| Nişancı | Fare | Kule ve namlu |
| Nişancı | Sol tık | Ateş |
| Ortak | Tab | Koltuk değiştir |
| Ortak | C | 3rd person ve nişangâh arasında geçiş |

Gamepad için `IMC_Driver` ve `IMC_Gunner` içine sol stick (sürüş), sağ stick (`IA_RotateTurret`) ve sağ tetik (`IA_Fire`) eklemek yeterli, kod tarafında ek bir şey gerekmiyor.

## Kod yapısı

```
Source/Vehicle_Simulator
  Vehicle/   ArmoredVehicle, VehiclePhysicsComponent, TurretComponent, GunnerPawn
  Weapon/    WeaponComponent, VehicleWeapon, ProjectileWeapon, Cannon, Projectile, CannonShell, ExplosiveShell
  Player/    ArmoredPlayerController
  Game/      ArmoredGameMode
  AI/        EnemyVehicleAIController
  UI/        ArmoredHUD
  World/     ProvingGroundTerrain
  Tests/     Otomasyon testleri
```

`AArmoredVehicle` sürücü koltuğu olan pawn. Kendi başına iş yapmıyor, işi bileşenlere dağıtıyor: `UVehiclePhysicsComponent` sürüşü, `UTurretComponent` kuleyi, `UWeaponComponent` atışı yönetiyor.

Nişancı koltuğu ayrı bir pawn (`AGunnerPawn`). Bunun sebebi Unreal'da bir oyuncunun sadece possess ettiği pawn üzerinden server RPC çağırabilmesi. Araç bu pawn'ı server'da kendisi spawn ediyor. Nişancının kendi kamerası yok, aracın kameralarından bakıyor.

Rol ayrıca bir değişkende tutulmuyor, possess edilen pawn'dan okunuyor. Araçsa sürücü, `AGunnerPawn` ise nişancı, ikisi de değilse izleyici.

Tank mesh'leri +Y yönüne bakacak şekilde modellenmiş. Bu yüzden kule ve namlu doğrudan mesh'ler değil, +X'e bakan iki pivot (`TurretPivot`, `BarrelPivot`) üzerinden dönüyor. Mesh'ler bu pivotların altında -90 derece yaw ile duruyor. Namlu yönü ve namlu ucu da pivottan okunuyor, böylece mermi her zaman namlunun baktığı yerden çıkıyor.

### Fizik

Kök bileşen fizik simüle eden bir box. Altındaki 8 noktadan (her paletin altında 4) aşağı ray atılıyor ve her temas noktasına yay ve sönümleyici kuvveti uygulanıyor. Paletler ileri kuvveti hıza göre azalan bir tork eğrisiyle veriyor. Fren ve motor freni aracı durduracak kadar kuvvet uyguluyor, geri kaydırmıyor. Yana kayma, zeminin physical material sürtünmesine göre sönümleniyor, bu yüzden kaygan zeminde tank daha çok kayıyor. Dönüş, yaw hızını hedefe doğru çekerek yapılıyor. Pitch ve roll fizikte kalıyor, yani tank yokuşta ve engebede doğal şekilde eğiliyor.

Tüm değerler `FVehiclePhysicsConfig` içinde ve blueprint'ten ayarlanabiliyor. `bDrawDebug` açılınca süspansiyon ray'leri çiziliyor.

Collision box gövdenin alt kısmını kaplıyor. Tank dururken yaylar yaklaşık 20 cm sıkışık ve gövde yerden yaklaşık 25 cm yukarıda kalıyor, böylece küçük tümsekleri gövde değil süspansiyon karşılıyor.

### Multiplayer

- Sürücü input'u her frame unreliable RPC ile server'a gidiyor. Server bu input'u diğer client'lara replike ediyor, böylece her makine aynı kuvvetleri uyguluyor. Server'ın sonucu replicated movement ile düzeltme olarak geliyor.
- Kuleyi server döndürüyor. Hedef açıyı nişancı gönderiyor, kulenin bir dönüş hız limiti var. Client'lar replike edilen açıyı yumuşatarak gösteriyor.
- Atış tamamen server'da: reload kontrolü, mermi spawn'ı ve hasar. Namlu konumu ve yönü server'da hesaplanıyor, client'tan alınmıyor.
- Mermi replike ediliyor, ama uçuşu her client kendi tarafında aynı başlangıç hızıyla simüle ediyor. Pozisyon paketi gönderilmiyor.

### Silah ve balistik

Mermiler saniyede 220 metreyle ve tam yerçekimiyle uçuyor ve burunları hız yönüne bakıyor, uzak hedefe namluyu kaldırmak gerekiyor. `ACannonShell` çarpma açısına göre hasar veriyor: dik isabet tam hasar, 70 dereceden yatık isabet sekiyor ve hasar vermiyor. `AExplosiveShell` alan hasarı veriyor. Yeni silah eklemek için `UVehicleWeapon`'dan türetip `Fire` fonksiyonunu yazmak yeterli.

Atış anında namlu ucunda kısa bir ışık parlıyor ve yakındaki oyuncuların kamerası sarsılıyor (`UFireCameraShake`). Mürettebat tam sarsıntıyı alıyor, uzaklaştıkça azalıyor.

Can sıfırlanınca araç kullanılamaz hale geliyor ve 8 saniye sonra doğduğu yerde tamir edilmiş olarak geri geliyor. Blueprint'teki `OnWrecked` event'ine duman ve ateş efekti bağlanabilir.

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

- Input asset'leri (IA ve IMC) editörde oluşturulduğu için gamepad tuşları henüz eklenmedi, yukarıdaki adımla eklenebilir.
- AI navmesh kullanmıyor, engellerin etrafından dolaşamıyor.
- Client tarafında atış ve kule için prediction yok, yüksek ping'de gecikme hissedilir.
- Projede hazır Niagara efekti olmadığı için namlu ateşi bir ışık parlaması, mermi isabetinde de görsel efekt yok. `OnWeaponFired` ve `OnWrecked` event'lerine blueprint'ten efekt bağlanabilir.
