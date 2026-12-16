#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>

int main(void)
{
    int fd, i, ret;
    ssize_t n;
    char buf[512];
    struct pollfd pfd;

    fd = open("/dev/chrdev_hrtimer", O_RDONLY);
    if (fd < 0) {
        perror("open failed");
        return 1;
    }

    pfd.fd = fd;
    pfd.events = POLLIN;

    for (i = 0; i < 5; i++) {
        pfd.revents = 0;
        ret = poll(&pfd, 1, 2000);
        if (ret <= 0) {
            printf("第%d次 poll 超时，ret=%d\n", i + 1, ret);
            break;
        }
        memset(buf, 0, sizeof(buf));
        n = read(fd, buf, sizeof(buf) - 1);
        if (n > 0)
            printf("%s", buf);
    }

    close(fd);
    printf("hrtimer + tasklet + workqueue 测试完成\n");
    return 0;
}
