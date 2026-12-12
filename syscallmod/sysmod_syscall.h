/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Kernel modulu ile kullanici programinin ortak basligi:
 * sistem cagrisi numaralari ve veri yapilari.
 */
#ifndef SYSMOD_SYSCALL_H
#define SYSMOD_SYSCALL_H

#include <linux/types.h>

/*
 * x86-64'te 387-423 arasi numaralar bos birakilmistir; bu yuzden mevcut
 * hicbir sistem cagrisinin yerine gecmiyoruz.
 */
#define SYSMOD_NR_LOG       390 /* long log(const char *mesaj) */
#define SYSMOD_NR_FILEINFO  391 /* long fileinfo(const char *yol, struct sysmod_file_info *) */
#define SYSMOD_NR_MATH      392 /* long math(struct sysmod_math *) */

/* Log mesajinin en buyuk uzunlugu (sondaki '\0' dahil) */
#define SYSMOD_MSG_MAX      256

struct sysmod_file_info {
	__u64 size;     /* bayt */
	__u32 mode;     /* dosya turu + izinler (st_mode) */
	__u32 uid;
	__u32 gid;
	__u32 nlink;
};

struct sysmod_math {
	__s64 a;
	__s64 b;
	__s64 result;   /* kernel doldurur */
	__u32 op;       /* '+', '-', '*', '/', '%' */
	__u32 reserved; /* hizalama icin, 0 olmali */
};

#endif
