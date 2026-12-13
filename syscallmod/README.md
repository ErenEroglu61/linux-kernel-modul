# syscallmod: Dinamik sistem çağrısı modülü

Çalışan Linux kernel'ına `insmod` ile üç yeni sistem çağrısı ekler, `rmmod` ile kaldırır.

| No | Çağrı | İş |
|---|---|---|
| 390 | `log(mesaj)` | Mesajı kernel günlüğüne yazar |
| 391 | `fileinfo(yol, &bilgi)` | Dosyanın boyutunu, izinlerini ve sahibini döndürür |
| 392 | `math(&islem)` | `+ - * / %` işlemlerini yapar |

Çağrılar başarıda 0 döndürür. Hatada `syscall()` -1 döndürür ve `errno` ayarlanır.

## Gereksinimler

- 64 bit Intel/AMD (x86-64) üzerinde Ubuntu 22.04 veya 24.04. ARM'da derlenmez.
- Secure Boot kapalı olmalı, yoksa imzasız modül yüklenmez.
- Denemeleri sanal makinede yapın: kernel modülündeki bir hata sistemi çökertebilir.
- Proje yolunda boşluk olmamalı (`os proje` gibi). Klasörü örneğin `~/syscallmod` olarak kopyalayın.

## Hızlı başlangıç

`syscallmod` klasörünü Ubuntu'da ev dizinine kopyalayın, sonra:

```bash
sudo apt update
sudo apt install -y build-essential linux-headers-$(uname -r)
cd ~/syscallmod
make check
```

`make check` modülü derler, yükler, testleri çalıştırır ve modülü kaldırır.
Sonunda `Tum testler basarili.` ve ardından `Sistem cagrilari yok (modul yuklu degil).` yazmalıdır.

Yalnızca derlemek için `make`, derleme çıktılarını silmek için `make clean` kullanın.

## Elle kullanım

```bash
./sysmod_test durum              # modül yüklü değil
sudo insmod syscallmod.ko
./sysmod_test durum              # çağrılar kullanılabilir

./sysmod_test log "Merhaba"
./sysmod_test info /etc/passwd
./sysmod_test math 12 '*' 30     # * tırnak içinde yazılmalı

sudo dmesg | tail
sudo rmmod syscallmod
```

## Nasıl çalışır?

```
program: syscall(390, "Merhaba")
   |
   v
kernel: 390 numaralı çağrı tanımlı değil -> __x64_sys_ni_syscall()
   |
   v
kprobe (sysmod_pre_handler): numara 390, 391 veya 392 mi?
   |                    |
   | evet               | hayır
   v                    v
sysmod_dispatch()     -ENOSYS (normal davranış)
   |
   v
sysmod_log() / sysmod_fileinfo() / sysmod_math()
```

Klasik yöntem `sys_call_table` tablosunu değiştirmektir. Yaklaşık 6.9 ve sonrası
kernel'lar çağrıları artık bu tablodan değil `x64_sys_call()` içindeki `switch` ile
dağıttığı için tablo değiştirme yöntemi bu kernel'larda işe yaramaz. Ubuntu 24.04'ün
6.8 çekirdeğinde tablo hâlâ kullanılır; bu modül her iki durumda da çalışır. Bu modül tabloya ve bellek yazma korumasına dokunmaz, mevcut hiçbir
sistem çağrısını da değiştirmez.

## Kısıtların karşılanması

| Kısıt | Karşılığı |
|---|---|
| Linux üzerinde uygulanmalı | Ubuntu için yazılmış kernel modülü |
| Yalnızca kernel seviyesinde çalışmalı | İşlemler modülün içinde, kernel modunda yapılır |
| Kullanıcının kernel'a erişimi sınırlandırılmalı | Aşağıdaki önlemler |
| `insmod` / `rmmod` ile yüklenip kaldırılmalı | `module_init` / `module_exit` |

Güvenlik önlemleri:

- Kullanıcı belleğine yalnızca `copy_from_user`, `copy_to_user` ve `strndup_user` ile erişilir. Kernel adresi verilirse çağrı `EFAULT` döndürür.
- Dosya yolu, çağıran kullanıcının yetkileriyle çözülür.
- Mesaj uzunluğu ve hızı sınırlıdır, kontrol karakterleri temizlenir.
- Taşma, sıfıra bölme ve `S64_MIN / -1` durumları hata döndürür.
- Bir çağrı sürerken modül kaldırılamaz.

## Dosyalar

- `syscallmod.c`: kernel modülü
- `sysmod_syscall.h`: çağrı numaraları ve ortak veri yapıları
- `sysmod_test.c`: test ve komut satırı programı
- `Makefile`: derleme ve test
