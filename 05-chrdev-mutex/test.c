#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>

int main()
{
    int fd;
    pid_t pid;
    char buf[256];

    fd = open("/dev/chrdev_mutex", O_RDWR);
    if (fd < 0) {
        perror("open failed");
        return 1;
    }

    // 指针移到开头
    lseek(fd, 0, SEEK_SET);

    // 创建子进程，父子进程同时写设备
    pid = fork();
    if (pid == 0) {
        const char *str = "AAAAA\n";
        for (int i = 0; i < 10; i++) {
            write(fd, str, strlen(str));
        }
        printf("子进程写入完成\n");
        _exit(0);
    } else {
        const char *str = "BBBBB\n";
        for (int i = 0; i < 10; i++) {
            write(fd, str, strlen(str));
        }
        printf("父进程写入完成\n");
        wait(NULL);
    }

    // 读取最终结果
    printf("\n=== 最终缓冲区内容 ===\n");
    lseek(fd, 0, SEEK_SET);
    memset(buf, 0, sizeof(buf));
    while (read(fd, buf, sizeof(buf)-1) > 0) {
        printf("%s", buf);
    }

    close(fd);
    printf("\n并发读写测试完成\n");
    return 0;
}
