#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Simple character device driver");

#define BUF_SIZE 1024
static char kernel_buf[BUF_SIZE];

static dev_t dev_num;
static struct cdev chrdev_cdev;

// 读函数：用户态read()触发
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos)
{
	int ret;
	if(*ppos >= BUF_SIZE)
		return 0;
	if(count > BUF_SIZE - *ppos)
		count = BUF_SIZE - * ppos;
	ret = copy_to_user(buf,kernel_buf,count);

	if(ret){
		printk(KERN_ERR "copy_to_user failed\n");
		return -EFAULT;
	}
	*ppos += count;
	printk(KERN_INFO "chrdev:read %zu bytes\n",count);
	return count;
}

// 写函数：用户态write()触发
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos)
{
	int ret;
	if(*ppos >= BUF_SIZE)
		return -ENOSPC;
	if(*ppos >= BUF_SIZE - *ppos)
		count = BUF_SIZE - *ppos;
	ret = copy_from_user(kernel_buf,buf,count);
	if(ret){
		printk(KERN_ERR "copy_from_user failed\n");
		return -EFAULT;
	}
	*ppos += count;
	printk(KERN_INFO "chrdev: write %zu bytes\n",count);
	return count;
}

// 设备操作函数集
static struct file_operations chrdev_fops = {
	.owner = THIS_MODULE,
	.read = chrdev_read,
	.write = chrdev_write,
};

// 模块初始化
static int __init chrdev_init(void)
{
	// 申请设备号
	alloc_chrdev_region(&dev_num,0,1,"chrdev_test");
	
	// 初始化字符设备结构体，绑定操作函数集
	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;

	// 注册字符设备到内核
	cdev_add(&chrdev_cdev, dev_num,1);

	// 初始化缓冲区默认内容
	strcpy(kernel_buf,"Hello from kernel space!\n");
	printk(KERN_INFO "chrdev: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

// 模块卸载
static void __exit chrdev_exit(void)
{
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);
	printk(KERN_INFO "chrdev: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);
