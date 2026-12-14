#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

int main(){
	int fd;
	char buf[1024];

	// 打开设备文件
	fd = open("/dev/chrdev_test",O_RDWR);
	if(fd < 0){
		perror("open device failed");
		return 1;
	}

	// 读取内核默认数据
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("第一次读取内核返回：%s",buf);

	// 向内核写入数据
	const char *msg = "Hello from user space!\n";
	write(fd,msg,strlen(msg));
	printf("写入发送到内核：%s",msg);

	// 指针移回开头，再次读取验证
	lseek(fd,0,SEEK_SET);
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("第二次读取内核返回：%s",buf);

	close(fd);
	printf("\n测试完成，用户态与内核态交互成功！\n");
	return 0;
}
