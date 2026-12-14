#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/wait.h> // 等待队列头文件
#include <linux/mutex.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Blocking char device with wait queue");

#define BUF_SIZE 1024
#define DEV_NAME "chrdev_wait"

static char kernel_buf[BUF_SIZE];
static int data_len = 0;

// 定义互斥锁保护缓冲区
static DEFINE_MUTEX(buf_mutex);

// 定义等待队列头：用于管理休眠的进程
static DECLARE_WAIT_QUEUE_HEAD(buf_waitq);

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

// 读函数
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos){
	int ret;

	// 等待条件：缓冲区有数据或者收到信号
	ret = wait_event_interruptible(buf_waitq,data_len > 0);
	if(ret) // 被信号唤醒
		return -ERESTARTSYS;

	// 拿到锁，读取数据
	mutex_lock(&buf_mutex);
	if(*ppos >= data_len){
		mutex_unlock(&buf_mutex);
		return 0;
	}
	if(count > data_len - *ppos)
		count = data_len - *ppos;

	ret = copy_to_user(buf,kernel_buf + *ppos,count);
	if(ret){
		mutex_unlock(&buf_mutex);
		return -EFAULT;
	}
	*ppos = *ppos + count;

	// 清空缓冲区，下一次读取继续阻塞等待新数据
	data_len = 0;
	memset(kernel_buf,0,BUF_SIZE);

	mutex_unlock(&buf_mutex);
	return count;
}

// 写函数
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos){
	int ret;
	mutex_lock(&buf_mutex);

	if(count > BUF_SIZE)
		count = BUF_SIZE;
	ret = copy_from_user(kernel_buf,buf,count);
	if(ret){
		mutex_unlock(&buf_mutex);
		return -EFAULT;
	}
	data_len = count;

	mutex_unlock(&buf_mutex);

	// 写入完成后，唤醒所有在等待队列上休眠的进程
	wake_up_interruptible(&buf_waitq);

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

	printk(KERN_INFO "chrdev_wait: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

// 模块卸载
static void __exit chrdev_exit(void){
	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);

	printk(KERN_INFO "chrdev_wait: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);
