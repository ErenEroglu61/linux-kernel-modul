# sysmod: Ioctl tabanli Linux kernel modulu

## Derleme
    make
    gcc -Wall -o test test.c

## Calistirma
    sudo insmod sysmod.ko
    ./test
    ./test /home/kullanici/.bashrc
    sudo dmesg | tail -10
    sudo rmmod sysmod

## Dosyalar
- sysmod_ioctl.h: Kernel ve kullanici alani ortak basligi
- sysmod.c: Kernel modulu (/dev/sysmod aygiti, LOG / FILEINFO / MATH ioctl komutlari)
- test.c: Kullanici alani test programi
- Makefile: Modul derleme dosyasi
