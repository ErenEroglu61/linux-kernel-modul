// SPDX-License-Identifier: GPL-2.0
/*
 * syscallmod - calisan kernel'a insmod ile yeni sistem cagrilari ekler,
 *              rmmod ile kaldirir.
 *
 * Nasil calisir?
 *   Kernel, tanimsiz bir sistem cagrisi numarasi geldiginde
 *   __x64_sys_ni_syscall() fonksiyonunu calistirir; o da -ENOSYS dondurur.
 *   Bu fonksiyonun basina bir kprobe koyuyoruz. Gelen numara bizimkilerden
 *   biriyse akisi sysmod_dispatch()'e yonlendiriyoruz, degilse kernel
 *   her zamanki gibi -ENOSYS dondurmeye devam ediyor.
 *
 * Neden sys_call_table degistirilmiyor?
 *   Yeni kernel'lar (yaklasik 6.9 ve sonrasi) cagrilari artik bu tablodan
 *   degil, x64_sys_call() icindeki switch ile dagitiyor. Tabloyu degistirmenin
 *   o kernel'larda etkisi yok. Eski kernel'larda tablo hala kullanilir; bu
 *   yontem ikisinde de calisir, cunku tanimsiz numaralar her durumda
 *   __x64_sys_ni_syscall()'a gider. Yontem tabloya ve yazma korumasina
 *   hic dokunmaz.
 */
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/compat.h>
#include <linux/cred.h>
#include <linux/err.h>
#include <linux/fcntl.h>
#include <linux/fs.h>
#include <linux/kprobes.h>
#include <linux/limits.h>
#include <linux/namei.h>
#include <linux/overflow.h>
#include <linux/path.h>
#include <linux/ptrace.h>
#include <linux/ratelimit.h>
#include <linux/rcupdate.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/stat.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/uidgid.h>

#include "sysmod_syscall.h"

#ifndef CONFIG_X86_64
#error "Bu modul yalnizca x86-64 (64 bit Intel/AMD) icin yazildi."
#endif

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Dinamik olarak yuklenebilen sistem cagrisi modulu");

/* Bir kullanici logu doldurmasin: 5 saniyede en fazla 20 mesaj */
static DEFINE_RATELIMIT_STATE(sysmod_log_limit, 5 * HZ, 20);

/* ------------------------------------------------------------------ */
/* Sistem cagrilari                                                   */
/* ------------------------------------------------------------------ */

/* 390: kullanicidan mesaj alip kernel gunlugune yazar */
static long sysmod_log(const char __user *umsg)
{
	char *msg, *c;

	/* Kullanici isaretcisi dogrudan okunmaz; guvenli sekilde kopyalanir */
	msg = strndup_user(umsg, SYSMOD_MSG_MAX);
	if (IS_ERR(msg))
		return PTR_ERR(msg);

	if (!__ratelimit(&sysmod_log_limit)) {
		kfree(msg);
		return -EAGAIN;
	}

	/* Satir sonu vb. ile sahte log satiri uretilmesini engelle */
	for (c = msg; *c; c++) {
		unsigned char ch = *c;

		if (ch < 0x20 || ch == 0x7f)
			*c = ' ';
	}

	pr_info("pid=%d uid=%u mesaj: %s\n", task_pid_nr(current),
		from_kuid(&init_user_ns, current_uid()), msg);
	kfree(msg);
	return 0;
}

/* 391: bir dosyanin boyutunu, izinlerini ve sahibini dondurur */
static long sysmod_fileinfo(const char __user *upath,
			    struct sysmod_file_info __user *uinfo)
{
	struct sysmod_file_info info = {};
	struct kstat st;
	struct path path;
	char *name;
	int ret;

	name = strndup_user(upath, PATH_MAX);
	if (IS_ERR(name))
		return PTR_ERR(name);

	/* Yol, cagiran kullanicinin yetkileriyle cozulur */
	ret = kern_path(name, LOOKUP_FOLLOW, &path);
	kfree(name);
	if (ret)
		return ret;

	ret = vfs_getattr(&path, &st, STATX_BASIC_STATS, AT_STATX_SYNC_AS_STAT);
	path_put(&path);
	if (ret)
		return ret;

	info.size = st.size;
	info.mode = st.mode;
	info.uid = from_kuid_munged(current_user_ns(), st.uid);
	info.gid = from_kgid_munged(current_user_ns(), st.gid);
	info.nlink = st.nlink;

	if (copy_to_user(uinfo, &info, sizeof(info)))
		return -EFAULT;
	return 0;
}

/* 392: iki sayi uzerinde islem yapar; tasma ve sifira bolme hatadir */
static long sysmod_math(struct sysmod_math __user *umath)
{
	struct sysmod_math m;
	s64 result;

	if (copy_from_user(&m, umath, sizeof(m)))
		return -EFAULT;
	if (m.reserved)
		return -EINVAL;

	switch (m.op) {
	case '+':
		if (check_add_overflow(m.a, m.b, &result))
			return -EOVERFLOW;
		break;
	case '-':
		if (check_sub_overflow(m.a, m.b, &result))
			return -EOVERFLOW;
		break;
	case '*':
		if (check_mul_overflow(m.a, m.b, &result))
			return -EOVERFLOW;
		break;
	case '/':
	case '%':
		if (m.b == 0)
			return -EDOM;
		/* S64_MIN / -1 islemcide hata uretir ve kernel'i cokertebilir */
		if (m.a == S64_MIN && m.b == -1)
			return -EOVERFLOW;
		result = m.op == '/' ? m.a / m.b : m.a % m.b;
		break;
	default:
		return -EINVAL;
	}

	m.result = result;
	if (copy_to_user(umath, &m, sizeof(m)))
		return -EFAULT;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Cagrinin yakalanmasi ve yonlendirilmesi                            */
/* ------------------------------------------------------------------ */

/*
 * __x64_sys_ni_syscall()'un yerine calisir. Imzasi onunla ayni olmali.
 * Normal sistem cagrisi baglaminda calistigi icin uyuyabilir.
 *
 * x86-64 sistem cagrisi parametreleri: rdi, rsi, rdx, r10, r8, r9
 */
static long sysmod_dispatch(const struct pt_regs *regs)
{
	long ret;

	switch (regs->orig_ax) {
	case SYSMOD_NR_LOG:
		ret = sysmod_log((const char __user *)regs->di);
		break;
	case SYSMOD_NR_FILEINFO:
		ret = sysmod_fileinfo((const char __user *)regs->di,
				      (struct sysmod_file_info __user *)regs->si);
		break;
	case SYSMOD_NR_MATH:
		ret = sysmod_math((struct sysmod_math __user *)regs->di);
		break;
	default:
		ret = -ENOSYS;
		break;
	}

	/* sysmod_pre_handler() icinde alinan referansi birak */
	module_put(THIS_MODULE);
	return ret;
}

/*
 * Her tanimsiz sistem cagrisinda calisir. Burada uyunamaz; bu yuzden isi
 * yapmak yerine yalnizca akisi sysmod_dispatch()'e yonlendiririz.
 *
 * 0 dondurmek: "orijinal fonksiyon devam etsin"
 * 1 dondurmek: "regs->ip'yi degistirdim, oradan devam et"
 */
static int sysmod_pre_handler(struct kprobe *p, struct pt_regs *regs)
{
	/* Fonksiyonun ilk parametresi: kullanicinin kayitli register'lari */
	const struct pt_regs *uregs = (const struct pt_regs *)regs->di;

	/* 32 bit programlarda numaralar ve parametre duzeni farklidir */
	if (in_compat_syscall())
		return 0;

	switch (uregs->orig_ax) {
	case SYSMOD_NR_LOG:
	case SYSMOD_NR_FILEINFO:
	case SYSMOD_NR_MATH:
		break;
	default:
		return 0;
	}

	/* Cagri surerken modul rmmod ile bellekten silinmesin */
	if (!try_module_get(THIS_MODULE))
		return 0;

	regs->ip = (unsigned long)sysmod_dispatch;
	return 1;
}
NOKPROBE_SYMBOL(sysmod_pre_handler);

/*
 * Bos ama gerekli: post_handler tanimli oldugunda kernel bu kprobe'u
 * "jump optimization" ile degistirmez. Optimize edilseydi regs->ip
 * degisikligi yok sayilirdi (bkz. Documentation/trace/kprobes.rst).
 */
static void sysmod_post_handler(struct kprobe *p, struct pt_regs *regs,
				unsigned long flags)
{
}
NOKPROBE_SYMBOL(sysmod_post_handler);

static struct kprobe sysmod_kprobe = {
	.symbol_name  = "__x64_sys_ni_syscall",
	.pre_handler  = sysmod_pre_handler,
	.post_handler = sysmod_post_handler,
};

/* ------------------------------------------------------------------ */
/* insmod / rmmod                                                     */
/* ------------------------------------------------------------------ */

static int __init sysmod_init(void)
{
	int ret = register_kprobe(&sysmod_kprobe);

	if (ret) {
		pr_err("kprobe kaydedilemedi (%d)\n", ret);
		return ret;
	}

	pr_info("yuklendi, sistem cagrilari: log=%d fileinfo=%d math=%d\n",
		SYSMOD_NR_LOG, SYSMOD_NR_FILEINFO, SYSMOD_NR_MATH);
	return 0;
}

static void __exit sysmod_exit(void)
{
	/* Once yeni cagrilari durdur */
	unregister_kprobe(&sysmod_kprobe);
	/*
	 * Devam eden cagrilarin modul kodundan cikmasini bekle. Bu tam bir
	 * garanti degildir: module_put() ile fonksiyonun geri donmesi arasinda
	 * cok kisa bir pencere kalir. Ders projesi icin kabul edilebilir,
	 * ama bilincli bir sinirlamadir.
	 */
	synchronize_rcu_tasks();
	pr_info("kaldirildi\n");
}

module_init(sysmod_init);
module_exit(sysmod_exit);
