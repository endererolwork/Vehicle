# Vehicle Simulator

Unreal Engine 5.3.2 ile C++ yazılmış zırhlı araç demosu. Araçta fizik tabanlı sürüş, kule ve namlu kontrolü, top atışı, sürücü ve nişancı rolleri ve listen server multiplayer var. Blueprint sadece mesh, input asset'leri ve görsel efekt bağlamak için kullanılıyor, oyun mantığının hepsi C++ tarafında.

## Kurulum

1. Projeyi UE 5.3.2 ile açın, editör modülü derlemek isterse onaylayın (ya da `Vehicle_Simulator.sln` üzerinden Development Editor olarak derleyin).
2. `Content/BP_GameMode` blueprint'ini açın, Class Settings içinden parent class'ı `ArmoredGameMode` yapın ve kaydedin. MainMap bu GameMode'u kullanıyor.
3. İsteğe bağlı: MainMap'e bir `PlayerStart` koyun. Oyuncu tankı onun olduğu yerde, düşman tank da 50 m önünde doğar. PlayerStart yoksa tank dünya merkezinde, zemine indirilerek doğar.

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
| Ortak | Kamera tuşu (IMC_Common) | 3rd person ve nişangâh arasında geçiş |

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
```

`AArmoredVehicle` sürücü koltuğu olan pawn. Kendi başına iş yapmıyor, işi bileşenlere dağıtıyor: `UVehiclePhysicsComponent` sürüşü, `UTurretComponent` kuleyi, `UWeaponComponent` atışı yönetiyor.

Nişancı koltuğu ayrı bir pawn (`AGunnerPawn`). Bunun sebebi Unreal'da bir oyuncunun sadece possess ettiği pawn üzerinden server RPC çağırabilmesi. Araç bu pawn'ı server'da kendisi spawn ediyor. Nişancının kendi kamerası yok, aracın kameralarından bakıyor.

Rol ayrıca bir değişkende tutulmuyor, possess edilen pawn'dan okunuyor. Araçsa sürücü, `AGunnerPawn` ise nişancı, ikisi de değilse izleyici.

### Fizik

Kök bileşen fizik simüle eden bir box. Altındaki 6 noktadan aşağı ray atılıyor ve her temas noktasına yay ve sönümleyici kuvveti uygulanıyor. Paletler ileri kuvveti hıza göre azalan bir tork eğrisiyle veriyor. Fren ve motor freni aracı durduracak kadar kuvvet uyguluyor, geri kaydırmıyor. Yana kayma, zeminin physical material sürtünmesine göre sönümleniyor, bu yüzden kaygan zeminde tank daha çok kayıyor. Dönüş, yaw hızını hedefe doğru çekerek yapılıyor. Pitch ve roll fizikte kalıyor, yani tank yokuşta ve engebede doğal şekilde eğiliyor.

Tüm değerler `FVehiclePhysicsConfig` içinde ve blueprint'ten ayarlanabiliyor. `bDrawDebug` açılınca süspansiyon ray'leri çiziliyor.

### Multiplayer

- Sürücü input'u her frame unreliable RPC ile server'a gidiyor. Server bu input'u diğer client'lara replike ediyor, böylece her makine aynı kuvvetleri uyguluyor. Server'ın sonucu replicated movement ile düzeltme olarak geliyor.
- Kuleyi server döndürüyor. Hedef açıyı nişancı gönderiyor, kulenin bir dönüş hız limiti var. Client'lar replike edilen açıyı yumuşatarak gösteriyor.
- Atış tamamen server'da: reload kontrolü, mermi spawn'ı ve hasar. Namlu konumu ve yönü server'da hesaplanıyor, client'tan alınmıyor.
- Mermi replike ediliyor, ama uçuşu her client kendi tarafında aynı başlangıç hızıyla simüle ediyor. Pozisyon paketi gönderilmiyor.

### Silah ve balistik

Mermiler tam yerçekimiyle uçuyor ve burunları hız yönüne bakıyor, uzak hedefe namluyu kaldırmak gerekiyor. `ACannonShell` çarpma açısına göre hasar veriyor: dik isabet tam hasar, 70 dereceden yatık isabet sekiyor ve hasar vermiyor. `AExplosiveShell` alan hasarı veriyor. Yeni silah eklemek için `UVehicleWeapon`'dan türetip `Fire` fonksiyonunu yazmak yeterli.

Can sıfırlanınca araç kullanılamaz hale geliyor ve 8 saniye sonra doğduğu yerde tamir edilmiş olarak geri geliyor. Blueprint'teki `OnWrecked` event'ine duman ve ateş efekti bağlanabilir.

### Düşman AI

Server'da çalışan basit bir controller. Doğduğu yerin etrafındaki noktalar arasında devriye geziyor. Görüş mesafesinde ve görüş hattında bir oyuncu tankı görürse yaklaşıyor, menzile girince duruyor, mermi düşüşünü hesaba katarak nişan alıyor ve namlu hedefe döndüğünde ateş ediyor.

## Bilinen eksikler

- Input asset'leri (IA ve IMC) editörde oluşturulduğu için gamepad tuşları henüz eklenmedi, yukarıdaki adımla eklenebilir.
- AI navmesh kullanmıyor, engellerin etrafından dolaşamıyor.
- Client tarafında atış ve kule için prediction yok, yüksek ping'de gecikme hissedilir.
