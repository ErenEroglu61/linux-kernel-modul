obj-m += syscallmod.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all: modul sysmod_test

modul:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

sysmod_test: sysmod_test.c sysmod_syscall.h
	gcc -Wall -Wextra -O2 -o $@ sysmod_test.c

# Modulu yukler, testleri calistirir ve modulu kaldirir
check: all
	sudo insmod syscallmod.ko
	./sysmod_test; sonuc=$$?; sudo rmmod syscallmod; ./sysmod_test durum; exit $$sonuc

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f sysmod_test

.PHONY: all modul check clean
