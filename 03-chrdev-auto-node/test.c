#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

int main(){
	int fd;
	char buf[1024];

	fd = open("/dev/chrdev_auto",O_RDWR);
	if(fd < 0){
		perror("open failed");
		return 1;
	}

	// 读取默认数据
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("读取内核数据：%s",buf);

	// 写入新数据
	const char *msg = "User space test data\n";
	write(fd,msg,strlen(msg));
	printf("写入数据：%s",msg);

	// 重读验证
	lseek(fd,0,SEEK_SET);
	memset(buf,0,sizeof(buf));
	read(fd,buf,sizeof(buf)-1);
	printf("重新读取内核数据：%s",buf);

	close(fd);
	return 0;
}
