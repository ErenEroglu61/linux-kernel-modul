#ifndef SYSMOD_IOCTL_H
#define SYSMOD_IOCTL_H

#include <linux/ioctl.h>

#define SYSMOD_MAGIC 'S'

struct sysmod_msg {
    char text[256];
};

struct sysmod_file_info {
    char path[256];
    unsigned long long size;
    unsigned int mode;
};

struct sysmod_math {
    long a;
    long b;
    char op;
    long result;
};

#define SYSMOD_LOG      _IOW(SYSMOD_MAGIC, 1, struct sysmod_msg)
#define SYSMOD_FILEINFO _IOWR(SYSMOD_MAGIC, 2, struct sysmod_file_info)
#define SYSMOD_MATH     _IOWR(SYSMOD_MAGIC, 3, struct sysmod_math)

#endif
