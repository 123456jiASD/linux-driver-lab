#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>

#define IOCTL_MAGIC 'k'
#define IOCTL_CLEAR_BUF  _IO(IOCTL_MAGIC,1)
#define IOCTL_GET_LEN  _IOR(IOCTL_MAGIC,2,int)
#define IOCTL_RESET_BUF  _IO(IOCTL_MAGIC,3)

int main(){
	int fd,len;
	char buf[256];
	fd = open("/dev/chrdev_ioctl",O_RDWR);
	if(fd < 0){
		perror("open failed");
		return 1;
	}

	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("初始化读取%s",buf);

	ioctl(fd,IOCTL_GET_LEN,&len);
	printf("ioctl获取长度%d字节\n",len);

	ioctl(fd,IOCTL_CLEAR_BUF);
	printf("ioctl清空缓冲区success!\n");

	lseek(fd,0,SEEK_SET);
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("清空后读取，内容为空：%s\n",buf[0] == 0 ? "是" : "否");

	ioctl(fd,IOCTL_RESET_BUF);
	printf("ioctl重置缓冲区执行完成\n");

	lseek(fd,0,SEEK_SET);
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("重置后读取%s",buf);

	close(fd);
	printf("\nioctl control test is success!\n");
	return 0;
}
