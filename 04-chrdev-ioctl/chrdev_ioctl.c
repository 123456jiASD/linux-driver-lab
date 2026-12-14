#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/ioctl.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Char device with ioctl control");

#define BUF_SIZE 1024
#define DEV_NAME "chrdev_ioctl"

// 定义ioctl命令码，利用幻数，区分不同驱动命令，防止冲突
#define IOCTL_MAGIC 'k'
#define IOCTL_CLEAR_BUF  _IO(IOCTL_MAGIC,1) // 清空缓冲区
#define IOCTL_GET_LEN  _IOR(IOCTL_MAGIC,2,int) // 获取缓冲区长度
#define IOCTL_RESET_BUF  _IO(IOCTL_MAGIC,3) // 重置BUF，设置为默认值（无参）

static char kernel_buf[BUF_SIZE];
static int data_len = 0; // 缓冲区有效长度

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

// 读函数
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos){
	int ret;
	if(*ppos >= data_len) return 0;
	if(count > data_len - *ppos) 
		count = data_len - *ppos;

	ret = copy_to_user(buf,kernel_buf + *ppos,count);
	if(ret) return -EFAULT;

	*ppos = *ppos + count;
	return count;
}

// 写函数
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos){
	int ret;
	if(*ppos >= BUF_SIZE) return -ENOSPC;
	if(count > BUF_SIZE - *ppos) 
		count = BUF_SIZE - *ppos;

	ret = copy_from_user(kernel_buf + *ppos,buf,count);
	if(ret) return -EFAULT;

	*ppos = *ppos + count;
	data_len = *ppos;
	return count;
}

// ioctl处理函数
static long chrdev_ioctl(struct file *file,unsigned int cmd,unsigned long arg){
	int len;

	// 校验命令幻数，避免非法命令
	if(_IOC_TYPE(cmd) != IOCTL_MAGIC) return -ENOTTY;

	switch(cmd){
		case IOCTL_CLEAR_BUF:
			memset(kernel_buf,0,BUF_SIZE); // 清空缓冲区
			data_len = 0;
			printk(KERN_INFO "ioctl: buffer cleared\n");
			break;

		case IOCTL_GET_LEN:
			len = data_len; // 返回数据长度给用户态
			if(copy_to_user((int __user *)arg,&len,sizeof(int))) return -EFAULT;
			printk(KERN_INFO "ioctl: get length = %d\n",len);
			break;

		case IOCTL_RESET_BUF:
			strcpy(kernel_buf,"Default kernel string\n"); // 重置默认字符串
			data_len = strlen(kernel_buf);
			printk(KERN_INFO "ioctl: buffer reset\n");
			break;

		default:
			return -ENOTTY; // 不支持的命令
	}
	return 0;
}

// 设备操作函数集
static struct file_operations chrdev_fops = {
	.owner = THIS_MODULE,
	.read = chrdev_read,
	.write = chrdev_write,
	.unlocked_ioctl = chrdev_ioctl,
};

// 模块初始化
static int __init chrdev_init(void){
	alloc_chrdev_region(&dev_num,0,1,DEV_NAME);

	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;
	cdev_add(&chrdev_cdev,dev_num,1);

	dev_class = class_create(DEV_NAME);
	device_create(dev_class,NULL,dev_num,NULL,DEV_NAME);

	// 初始化默认数据
	strcpy(kernel_buf,"Hello from ioctl driver\n");
	data_len = strlen(kernel_buf);

	printk(KERN_INFO "chrdev_ioctl: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

// 模块卸载
static void __exit chrdev_exit(void){
	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);
	printk(KERN_INFO "chrdev_ioctl: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);
