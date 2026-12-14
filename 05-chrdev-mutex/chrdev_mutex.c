#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/mutex.h> // 互斥锁头文件

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Thread-safe char device with mutex");

#define BUF_SIZE 1024
#define DEV_NAME "chrdev_mutex"

// 临界资源
static char kernel_buf[BUF_SIZE];
static int data_len = 0;

// 定义互斥锁：保护kernel_buf和data_len
static DEFINE_MUTEX(buf_mutex);

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

// 读函数：进入临界区前加锁
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos){
	int ret;

	// 加锁：获取互斥锁，如果获取不到就睡眠等待
	mutex_lock(&buf_mutex);

	// 临界区开始：只有一个进程进入
	if(*ppos >= data_len){
		mutex_unlock(&buf_mutex); // 如果提前退出也要解锁
		return 0;
	}

	if(count > data_len - *ppos){
		count = data_len - *ppos;

	}

	ret = copy_to_user(buf,kernel_buf + *ppos,count);
	if(ret){
		mutex_unlock(&buf_mutex); // 出错也需要解锁
		return -EFAULT;
	}
	*ppos = *ppos + count;

	//临界区结束，解锁
	mutex_unlock(&buf_mutex);
	return count;
}

// 写函数：进入临界区前加锁
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos){
	int ret;
	mutex_lock(&buf_mutex);

	if(*ppos >= BUF_SIZE){
		mutex_unlock(&buf_mutex);
		return -ENOSPC;
	}

	if(count > BUF_SIZE - *ppos) 
		count = BUF_SIZE - *ppos;

	ret = copy_from_user(kernel_buf + *ppos,buf,count);
	if(ret){
		mutex_unlock(&buf_mutex);
		return -EFAULT;
	}
	*ppos = *ppos + count;
	data_len = *ppos;

	mutex_unlock(&buf_mutex);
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
	alloc_chrdev_region(&dev_num,0,1,DEV_NAME);

	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;
	cdev_add(&chrdev_cdev,dev_num,1);

	dev_class = class_create(DEV_NAME);
	device_create(dev_class,NULL,dev_num,NULL,DEV_NAME);

	// 初始化默认数据
	strcpy(kernel_buf,"Thread-safe kernel buffer\n");
	data_len = strlen(kernel_buf);

	printk(KERN_INFO "chrdev_mutex: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

// 模块卸载
static void __exit chrdev_exit(void){
	// 卸载前，要确保没有进程持有锁，正常退出时，锁一定是空闲的
	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);

	printk(KERN_INFO "chrdev_mutex: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);
