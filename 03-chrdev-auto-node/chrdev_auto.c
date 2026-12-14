// 自动创建设备的驱动
#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Auto create device node char driver");

#define BUF_SIZE 1024
#define DEV_NAME "chrdev_auto" // 设备名，自动生成/dev/chrdev_auto

static char kernel_buf[BUF_SIZE];
static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class; // 设备类，用于自动创建设备节点

// 读函数
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos)
{
	int ret;
	if(*ppos >= BUF_SIZE)
		return 0;
	if(count > BUF_SIZE - *ppos) 
		count = BUF_SIZE - *ppos;

	ret=copy_to_user(buf,kernel_buf + *ppos,count);
	if(ret) 
		return -EFAULT;

	*ppos = *ppos + count;
	printk(KERN_INFO "chrdev_auto: read %zu bytes\n",count);
	return count;
}

// 写函数
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos)
{
	int ret;
	if(*ppos >= BUF_SIZE) 
		return -ENOSPC;
	if(count > BUF_SIZE - *ppos) 
		count = BUF_SIZE - *ppos;

	ret = copy_from_user(kernel_buf + *ppos,buf,count);
	if(ret) 
		return -EFAULT;

	*ppos = *ppos + count;
	printk(KERN_INFO "chrdev_auto: write %zu bytes\n",count);
	return count;
}

// 设备操作函数集
static struct file_operations chrdev_fops = {
	.owner = THIS_MODULE,
	.read = chrdev_read,
	.write = chrdev_write,
};

// 模块初始化
static int __init chrdev_init(void){
	// 申请设备号
	alloc_chrdev_region(&dev_num,0,1,DEV_NAME);

	// 初始化并注册字符设备
	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;
	cdev_add(&chrdev_cdev,dev_num,1);

	// 创建设备类，让udev自动创建设备节点
	dev_class = class_create(DEV_NAME);
	if(IS_ERR(dev_class)){
		cdev_del(&chrdev_cdev);
		unregister_chrdev_region(dev_num,1);
		return PTR_ERR(dev_class);
	}

	// 创建设备节点，自动在/dev下生成设备文件
	device_create(dev_class,NULL,dev_num,NULL,DEV_NAME);

	// 初始化缓冲区
	strcpy(kernel_buf,"Hello from auto-create device!\n");

	printk(KERN_INFO "chrdev_auto: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

// 模块卸载
static void __exit chrdev_exit(void){
	// 逆序销毁：设备、设备类、字符设备、设备号
	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);

	printk(KERN_INFO "chrdev_auto: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);
