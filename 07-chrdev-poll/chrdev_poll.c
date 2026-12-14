#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/wait.h>
#include <linux/mutex.h>
#include <linux/poll.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("Char device with poll support");

#define BUF_SIZE 1024
#define DEV_NAME "chrdev_poll"

static char kernel_buf[BUF_SIZE];
static int data_len = 0; // 当前缓冲区有效数据长度

static DEFINE_MUTEX(buf_mutex);
static DECLARE_WAIT_QUEUE_HEAD(buf_waitq);

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

// 读函数
static ssize_t chrdev_read(struct file *file,char __user *buf,size_t count,loff_t *ppos){
	if(wait_event_interruptible(buf_waitq,READ_ONCE(data_len) > 0))
			return -ERESTARTSYS;

	mutex_lock(&buf_mutex);

	if(count > data_len)
		count = data_len;

	if(copy_to_user(buf,kernel_buf,count)){
		mutex_unlock(&buf_mutex);
		return -EFAULT;
	}

	// 消费已读数据，剩余数据前移
	memmove(kernel_buf,kernel_buf + count,data_len - count);
	data_len = data_len - count;

	mutex_unlock(&buf_mutex);

	// 如果还有剩余数据，则进行唤醒其他等待进程
	if(data_len > 0)
		wake_up_interruptible(&buf_waitq);

	return count;
}

// 写函数
static ssize_t chrdev_write(struct file *file,const char __user *buf,size_t count,loff_t *ppos){
	mutex_lock(&buf_mutex);

	if(count > BUF_SIZE - data_len)
		count = BUF_SIZE - data_len;

	if(count == 0){
		mutex_unlock(&buf_mutex);
		return -ENOSPC;
	}

	if(copy_from_user(kernel_buf + data_len,buf,count)){
		mutex_unlock(&buf_mutex);
		return -EFAULT;
	}

	data_len = data_len + count;
	mutex_unlock(&buf_mutex);

	wake_up_interruptible(&buf_waitq);
	return count;
}

// poll：只注册等待队列并上报状态，不能在此处睡眠
static __poll_t chrdev_poll(struct file *file,poll_table *wait){
	__poll_t mask = 0;

	// 先把等待队列挂到内核的poll_table上
	poll_wait(file,&buf_waitq,wait);

	// 再检查当前状态，决定可读、可写
	mutex_lock(&buf_mutex);
	if(data_len > 0)
		mask |= EPOLLIN | EPOLLRDNORM; // 有数据，进行读取
	if(data_len < BUF_SIZE)
		mask |= EPOLLOUT | EPOLLWRNORM; // 缓冲没有满，课进行写入
	mutex_unlock(&buf_mutex);

	return mask;
}

static struct file_operations chrdev_fops = {
	.owner = THIS_MODULE,
	.read = chrdev_read,
	.write = chrdev_write,
	.poll = chrdev_poll, // 绑定poll回调
};

static int __init chrdev_init(void){
	alloc_chrdev_region(&dev_num,0,1,DEV_NAME);

	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;
	cdev_add(&chrdev_cdev,dev_num,1);

	dev_class = class_create(DEV_NAME);
	device_create(dev_class,NULL,dev_num,NULL,DEV_NAME);

	printk(KERN_INFO "chrdev_poll: init success,major=%d\n",MAJOR(dev_num));
	return 0;
}

static void __exit chrdev_exit(void){
	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);
	printk(KERN_INFO "chrdev_poll: exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);



