#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/namei.h>
#include <linux/stat.h>
#include <linux/path.h>
#include <linux/errno.h>
#include "sysmod_ioctl.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Eren Eroglu");
MODULE_DESCRIPTION("Ioctl tabanli ornek kernel modulu");

static long sysmod_log(unsigned long arg)
{
    struct sysmod_msg msg;

    if (copy_from_user(&msg, (void __user *)arg, sizeof(msg)))
        return -EFAULT;

    msg.text[sizeof(msg.text) - 1] = '\0';
    pr_info("sysmod: kullanici mesaji: %s\n", msg.text);
    return 0;
}

static long sysmod_fileinfo(unsigned long arg)
{
    struct sysmod_file_info info;
    struct path p;
    struct kstat st;
    int ret;

    if (copy_from_user(&info, (void __user *)arg, sizeof(info)))
        return -EFAULT;

    info.path[sizeof(info.path) - 1] = '\0';

    ret = kern_path(info.path, LOOKUP_FOLLOW, &p);
    if (ret)
        return ret;

    ret = vfs_getattr(&p, &st, STATX_BASIC_STATS, AT_STATX_SYNC_AS_STAT);
    path_put(&p);
    if (ret)
        return ret;

    info.size = st.size;
    info.mode = st.mode & 0777;

    if (copy_to_user((void __user *)arg, &info, sizeof(info)))
        return -EFAULT;

    return 0;
}

static long sysmod_math(unsigned long arg)
{
    struct sysmod_math m;

    if (copy_from_user(&m, (void __user *)arg, sizeof(m)))
        return -EFAULT;

    switch (m.op) {
    case '+':
        m.result = m.a + m.b;
        break;
    case '-':
        m.result = m.a - m.b;
        break;
    case '*':
        m.result = m.a * m.b;
        break;
    case '/':
        if (m.b == 0)
            return -EINVAL;
        m.result = m.a / m.b;
        break;
    default:
        return -EINVAL;
    }

    if (copy_to_user((void __user *)arg, &m, sizeof(m)))
        return -EFAULT;

    return 0;
}

static long sysmod_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    switch (cmd) {
    case SYSMOD_LOG:
        return sysmod_log(arg);
    case SYSMOD_FILEINFO:
        return sysmod_fileinfo(arg);
    case SYSMOD_MATH:
        return sysmod_math(arg);
    default:
        return -ENOTTY;
    }
}

static const struct file_operations sysmod_fops = {
    .owner          = THIS_MODULE,
    .unlocked_ioctl = sysmod_ioctl,
};

static struct miscdevice sysmod_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name  = "sysmod",
    .fops  = &sysmod_fops,
    .mode  = 0666,
};

static int __init sysmod_init(void)
{
    int ret = misc_register(&sysmod_dev);

    if (ret) {
        pr_err("sysmod: aygit kaydedilemedi (%d)\n", ret);
        return ret;
    }

    pr_info("sysmod: yuklendi, /dev/sysmod olusturuldu\n");
    return 0;
}

static void __exit sysmod_exit(void)
{
    misc_deregister(&sysmod_dev);
    pr_info("sysmod: kaldirildi\n");
}

module_init(sysmod_init);
module_exit(sysmod_exit);
