#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "sysmod_ioctl.h"

int main(int argc, char *argv[])
{
    int fd = open("/dev/sysmod", O_RDWR);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }

    struct sysmod_msg msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.text, "Merhaba kernel!", sizeof(msg.text) - 1);
    if (ioctl(fd, SYSMOD_LOG, &msg) < 0)
        perror("SYSMOD_LOG");
    else
        printf("Mesaj kernel loguna yazildi.\n");

    struct sysmod_file_info info;
    memset(&info, 0, sizeof(info));
    strncpy(info.path, argc > 1 ? argv[1] : "/etc/hostname", sizeof(info.path) - 1);
    if (ioctl(fd, SYSMOD_FILEINFO, &info) < 0)
        perror("SYSMOD_FILEINFO");
    else
        printf("Dosya: %s\nBoyut: %llu byte\nIzinler: %o\n",
               info.path, info.size, info.mode);

    struct sysmod_math m = { .a = 12, .b = 30, .op = '+' };
    if (ioctl(fd, SYSMOD_MATH, &m) < 0)
        perror("SYSMOD_MATH");
    else
        printf("%ld %c %ld = %ld\n", m.a, m.op, m.b, m.result);

    close(fd);
    return EXIT_SUCCESS;
}
