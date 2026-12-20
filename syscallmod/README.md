# syscallmod: Dinamik sistem çağrısı modülü

Çalışan Linux kernel'ına `insmod` ile üç yeni sistem çağrısı ekler, `rmmod` ile kaldırır.

| No | Çağrı | İş |
|---|---|---|
| 390 | `log(mesaj)` | Mesajı kernel günlüğüne yazar |
| 391 | `fileinfo(yol, &bilgi)` | Dosyanın boyutunu, izinlerini ve sahibini döndürür |
| 392 | `math(&islem)` | `+ - * / %` işlemlerini yapar |

Çağrılar başarıda 0 döndürür. Hatada `syscall()` -1 döndürür ve `errno` ayarlanır.

## Gereksinimler

- 64 bit Intel/AMD (x86-64) işlemci. ARM'da derlenmez.
- Ubuntu 24.04 ile test edildi: `7.0.0-44-generic` kernel, gcc 13.3.0. Başka kernel sürümlerinde test edilmedi.
- Kernel başlıkları kurulu olmalı (`linux-headers-$(uname -r)`).
- Secure Boot kapalı olmalı, yoksa imzasız modül yüklenmez.
- Denemeleri sanal makinede yapın: kernel modülündeki bir hata sistemi çökertebilir.
- Proje yolunda boşluk olmamalı.

## Kurulum

```bash
sudo apt update
sudo apt install -y build-essential linux-headers-$(uname -r) python3
```

## Hızlı başlangıç

Proje ana klasöründe (`linux-kernel-modul/`) şu komutları sırayla çalıştırın:

```bash
cd syscallmod
make clean
make
make check
cd ..
python3 test/test_syscallmod.py
```

`make check` modülü derler, yükler, C test programını çalıştırır ve modülü kaldırır.
Beklenen son satırlar:

```
Tum testler basarili.
Sistem cagrilari yok (modul yuklu degil).
```

`python3 test/test_syscallmod.py` modülü kendisi yükler ve kaldırır. Sudo şifresi isteyebilir. Komutu `sudo python3` ile çalıştırmayın, testler normal kullanıcı olarak yapılmalıdır. Beklenen son satır:

```
Tum testler basarili (27 kontrol).
```

## Testler

İki test katmanı vardır:

- **`make check`** (`syscallmod/sysmod_test.c`): C test programını çalıştırır. Mesaj, dosya bilgisi ve matematik işlemlerini ve hata durumlarını sınar.
- **`test/test_syscallmod.py`**: Modülü yükler, kaldırır ve yeniden yükler. Çağrıları `ctypes` ile doğrudan çağırır. 27 kontrol içerir:
  - Yüklemeden önce ENOSYS, yüklendikten sonra çalışma, kaldırıldıktan sonra tekrar ENOSYS
  - Mesajın `dmesg` çıktısında görünmesi
  - `/etc/passwd` bilgisinin `os.stat` ile aynı olması, geçici dosyanın boyut ve izinlerinin doğru okunması
  - Dört işlem ve `%` sonuçları, sıfıra bölme, taşma ve geçersiz girdi hataları
  - NULL ve kernel adresi girdilerinin EFAULT ile reddedilmesi

## Elle kullanım

```bash
cd syscallmod
./sysmod_test durum              # modül yüklü değil
sudo insmod syscallmod.ko
./sysmod_test durum              # çağrılar kullanılabilir

./sysmod_test log "Merhaba"
./sysmod_test info /etc/passwd
./sysmod_test math 12 '*' 30     # * tırnak içinde yazılmalı

sudo dmesg | grep syscallmod
sudo rmmod syscallmod
```

## Derleme uyarıları

`make` sırasında şu uyarılar görülebilir:

```
warning: the compiler differs from the one used to build the kernel
warning: pahole version differs from the one used to build the kernel
```

Bunlar derlemeyi engellemez ve modülün çalışmasını etkilemez. Birincisi, kernel'ı derleyen gcc sürümü ile sizin gcc sürümünüz arasındaki küçük farktır. İkincisi, `pahole` (dwarves paketi) kurulu değilse çıkar; BTF bilgisi üretilmez, ama modül yine çalışır.

## Sorun giderme

- **`make: *** /lib/modules/.../build: No such file or directory`**: Kernel başlıkları kurulu değil. `sudo apt install linux-headers-$(uname -r)` komutunu çalıştırın.
- **`insmod: ERROR: ... Invalid module format` veya vermagic hatası**: Eski bir derleme çıktısı kullanılıyor. `make clean` ve sonra `make` çalıştırın.
- **`make` "No targets" hatası veriyor**: Komutu proje ana klasöründe değil, `syscallmod/` içinde çalıştırın.
- **Python testi "syscallmod.ko yok" diyor**: Önce `syscallmod/` içinde `make` çalıştırın.
- **Python testi "Modul zaten yuklu" diyor**: `sudo rmmod syscallmod` ile önceki yüklemeyi kaldırın.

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

Klasik yöntem `sys_call_table` tablosunu değiştirmektir. Yaklaşık 6.9 ve sonrası kernel'lar çağrıları artık bu tablodan değil `x64_sys_call()` içindeki `switch` ile dağıttığı için tablo değiştirme yöntemi bu kernel'larda işe yaramaz. Bu modül tabloya ve bellek yazma korumasına dokunmaz, mevcut hiçbir sistem çağrısını da değiştirmez. Yalnızca tanımsız numaraları yakalar.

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
- Çağrı sürerken modül kaldırılamaz (`try_module_get` / `module_put`). Ancak kaynak kodda belirtildiği gibi, çok kısa bir yarış penceresi kalabilir.

## Sınırlamalar

- Modül kernel ağacının dışında derlenir ve imzasızdır. Kernel "tainted" olarak işaretlenir.
- Kprobe, `__x64_sys_ni_syscall` adlı bir kernel iç fonksiyonuna bağlıdır. Kernel sürümü değişirse çalışmayabilir.
- Log mesajı en fazla 255 karakterdir. Matematik yalnızca 64 bit işaretli tamsayılarla çalışır.
- 32 bit uyumluluk (compat) çağrıları işlenmez.

## Dosyalar

- `syscallmod.c`: kernel modülü
- `sysmod_syscall.h`: çağrı numaraları ve ortak veri yapıları
- `sysmod_test.c`: C test ve komut satırı programı
- `Makefile`: derleme, test (`make check`) ve temizleme (`make clean`)
- `../test/test_syscallmod.py`: uçtan uca Python testi
- `../sysmod/`: aynı işlemleri `ioctl` ile yapan karşılaştırma modülü (bu projenin ana konusu değildir)
