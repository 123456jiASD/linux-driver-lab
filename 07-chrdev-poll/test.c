#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <sys/wait.h>
#include <sys/time.h>

static long elapsed_ms(struct timeval *a,struct timeval *b){
	return (b -> tv_sec - a -> tv_sec)*1000L + (b -> tv_usec - a -> tv_usec)/1000L;
}

int main(void){
	char buf[256];
	struct pollfd pfd;
	struct timeval t1,t2;
	int fd,ret;
	ssize_t n;

	fd = open("/dev/chrdev_poll",O_RDWR);
	if(fd < 0){
		perror("open failed");
		return 1;
	}

	// test1，缓冲区为空，poll应超时返回0
	pfd.fd = fd;
	pfd.events = POLLIN;
	pfd.revents = 0;
	gettimeofday(&t1,NULL);
	ret = poll(&pfd,1,1000);
	gettimeofday(&t2,NULL);
	printf("test1无数据时，poll(1000ms)->返回%d，耗时%ldms\n",ret,elapsed_ms(&t1,&t2));

	// test2：子进程2秒后写入，poll需要立即被唤醒
	if(fork() == 0){
		sleep(2);
		int wfd = open("/dev/chrdev_poll",O_WRONLY);
		if (wfd >= 0){
			n = write(wfd,"wake up from child process\n",27);
			if(n < 0)
				perror("child write");
			close(wfd);
		}
		_exit(0);
	}

	pfd.events = POLLIN;
	pfd.revents = 0;
	gettimeofday(&t1,NULL);
	ret = poll(&pfd,1,5000);
	gettimeofday(&t2,NULL);
	printf("test2子进程写入后，poll(5000ms)->返回%d，耗时%ldms,revents=0x%x\n",ret,elapsed_ms(&t1,&t2),pfd.revents);

	if(ret > 0 && (pfd.revents & POLLIN)){
		memset(buf,0,sizeof(buf));
		n = read(fd,buf,sizeof(buf) - 1);
		if(n > 0)
			printf("test3读取到%zd字节：%s",n,buf);
	}

	wait(NULL);
	close(fd);
	printf("poll测试完成\n");
	return 0;
}
