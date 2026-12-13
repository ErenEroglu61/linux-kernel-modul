# Linux kernel modulleri

Bu depoda iki proje var:

- **`syscallmod/`** (ana proje): Calisan kernel'a `insmod` ile yeni sistem cagrilari
  ekler, `rmmod` ile kaldirir. Mesaj loglama, dosya bilgisi ve matematik islemleri
  icerir. Ayrintilar icin `syscallmod/README.md` dosyasina bakin.
- **`sysmod/`** (karsilastirma icin): Ayni tur islemleri sistem cagrisi yerine
  `/dev/sysmod` aygiti ve `ioctl` ile yapan daha eski bir surum.

## syscallmod hizli baslangic

    cd syscallmod
    make check

## sysmod: Ioctl tabanli Linux kernel modulu

### Derleme
    make
    gcc -Wall -o test test.c

### Calistirma
    sudo insmod sysmod.ko
    ./test
    ./test /home/kullanici/.bashrc
    sudo dmesg | tail -10
    sudo rmmod sysmod

### Dosyalar
- sysmod_ioctl.h: Kernel ve kullanici alani ortak basligi
- sysmod.c: Kernel modulu (/dev/sysmod aygiti, LOG / FILEINFO / MATH ioctl komutlari)
- test.c: Kullanici alani test programi
- Makefile: Modul derleme dosyasi
