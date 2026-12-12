// SPDX-License-Identifier: GPL-2.0
/*
 * syscallmod icin kullanici alani programi.
 * Parametresiz calistirilinca tum testleri yapar.
 */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "sysmod_syscall.h"

static long sys_log(const char *msg)
{
	return syscall(SYSMOD_NR_LOG, msg);
}

static long sys_fileinfo(const char *path, struct sysmod_file_info *info)
{
	return syscall(SYSMOD_NR_FILEINFO, path, info);
}

static long sys_math(long long a, char op, long long b, long long *result)
{
	struct sysmod_math m = { .a = a, .b = b, .op = (unsigned char)op };
	long ret = syscall(SYSMOD_NR_MATH, &m);

	if (ret == 0)
		*result = m.result;
	return ret;
}

/* Modul yuklu degilse kernel ENOSYS, yukluyse NULL isaretci icin EFAULT verir */
static int module_loaded(void)
{
	return !(sys_log(NULL) == -1 && errno == ENOSYS);
}

/* ---------------- testler ---------------- */

static int failed;

static void check(const char *name, int ok)
{
	printf("[%s] %s\n", ok ? " OK " : "HATA", name);
	if (!ok)
		failed++;
}

/* Cagri basarisiz olmali ve errno beklenen deger olmali */
#define CHECK_ERR(name, call, err) \
	do { \
		errno = 0; \
		long r_ = (call); \
		check(name, r_ == -1 && errno == (err)); \
	} while (0)

static int run_tests(void)
{
	/* Kernel adres alanindan bir adres: erisim reddedilmeli */
	void *kernel_addr = (void *)0xffffffff81000000UL;
	char long_msg[SYSMOD_MSG_MAX + 1];
	struct sysmod_file_info info;
	struct stat st;
	long long r = 0;

	memset(long_msg, 'x', sizeof(long_msg) - 1);
	long_msg[sizeof(long_msg) - 1] = '\0';

	puts("-- log");
	check("mesaj yazilir", sys_log("Merhaba kernel!") == 0);
	CHECK_ERR("NULL isaretci reddedilir", sys_log(NULL), EFAULT);
	CHECK_ERR("kernel adresi reddedilir", sys_log(kernel_addr), EFAULT);
	CHECK_ERR("cok uzun mesaj reddedilir", sys_log(long_msg), EINVAL);

	puts("-- fileinfo");
	memset(&info, 0, sizeof(info));
	check("bilgiler stat() ile ayni",
	      stat("/etc/passwd", &st) == 0 &&
	      sys_fileinfo("/etc/passwd", &info) == 0 &&
	      info.size == (unsigned long long)st.st_size &&
	      info.mode == st.st_mode &&
	      info.uid == st.st_uid && info.gid == st.st_gid);
	CHECK_ERR("olmayan dosya",
		  sys_fileinfo("/boyle/bir/dosya/yok", &info), ENOENT);
	CHECK_ERR("kernel adresine yazilamaz",
		  sys_fileinfo("/etc/passwd", kernel_addr), EFAULT);
	if (geteuid() != 0)
		CHECK_ERR("yetkisiz dizine erisilemez",
			  sys_fileinfo("/root/x", &info), EACCES);

	puts("-- math");
	check("12 + 30 = 42", sys_math(12, '+', 30, &r) == 0 && r == 42);
	check("12 - 30 = -18", sys_math(12, '-', 30, &r) == 0 && r == -18);
	check("12 * 30 = 360", sys_math(12, '*', 30, &r) == 0 && r == 360);
	check("-7 / 2 = -3", sys_math(-7, '/', 2, &r) == 0 && r == -3);
	check("17 % 5 = 2", sys_math(17, '%', 5, &r) == 0 && r == 2);
	CHECK_ERR("sifira bolme", sys_math(1, '/', 0, &r), EDOM);
	CHECK_ERR("tasma", sys_math(LLONG_MAX, '+', 1, &r), EOVERFLOW);
	CHECK_ERR("LLONG_MIN / -1", sys_math(LLONG_MIN, '/', -1, &r), EOVERFLOW);
	CHECK_ERR("gecersiz islem", sys_math(1, '?', 1, &r), EINVAL);

	if (failed)
		printf("\n%d test basarisiz.\n", failed);
	else
		puts("\nTum testler basarili.");
	return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

/* ---------------- komut satiri ---------------- */

static int usage(const char *prog)
{
	fprintf(stderr,
		"Kullanim:\n"
		"  %s                      tum testleri calistir\n"
		"  %s durum                modul yuklu mu?\n"
		"  %s log \"mesaj\"          kernel gunlugune yaz\n"
		"  %s info <dosya>         dosya bilgisi\n"
		"  %s math <a> <islem> <b> islem: + - '*' / %%\n",
		prog, prog, prog, prog, prog);
	return EXIT_FAILURE;
}

static int parse_number(const char *s, long long *out)
{
	char *end;

	errno = 0;
	*out = strtoll(s, &end, 10);
	return errno == 0 && end != s && *end == '\0';
}

int main(int argc, char *argv[])
{
	const char *cmd = argc > 1 ? argv[1] : NULL;

	if (cmd && strcmp(cmd, "durum") == 0) {
		puts(module_loaded() ? "Sistem cagrilari kullanilabilir."
				     : "Sistem cagrilari yok (modul yuklu degil).");
		return EXIT_SUCCESS;
	}

	if (!module_loaded()) {
		fprintf(stderr, "Modul yuklu degil. Once: sudo insmod syscallmod.ko\n");
		return EXIT_FAILURE;
	}

	if (!cmd)
		return run_tests();

	if (strcmp(cmd, "log") == 0 && argc == 3) {
		if (sys_log(argv[2]) < 0) {
			perror("log");
			return EXIT_FAILURE;
		}
		puts("Mesaj yazildi. Gormek icin: sudo dmesg | tail");
		return EXIT_SUCCESS;
	}

	if (strcmp(cmd, "info") == 0 && argc == 3) {
		struct sysmod_file_info info;

		if (sys_fileinfo(argv[2], &info) < 0) {
			perror("info");
			return EXIT_FAILURE;
		}
		printf("Dosya  : %s\n"
		       "Boyut  : %llu bayt\n"
		       "Izinler: %04o\n"
		       "Sahip  : uid=%u gid=%u\n",
		       argv[2], (unsigned long long)info.size,
		       info.mode & 07777, info.uid, info.gid);
		return EXIT_SUCCESS;
	}

	if (strcmp(cmd, "math") == 0 && argc == 5 && strlen(argv[3]) == 1) {
		long long a, b, r;

		if (!parse_number(argv[2], &a) || !parse_number(argv[4], &b))
			return usage(argv[0]);
		if (sys_math(a, argv[3][0], b, &r) < 0) {
			perror("math");
			return EXIT_FAILURE;
		}
		printf("%lld %c %lld = %lld\n", a, argv[3][0], b, r);
		return EXIT_SUCCESS;
	}

	return usage(argv[0]);
}
