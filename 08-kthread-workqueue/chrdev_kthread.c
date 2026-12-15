#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/wait.h>
#include <linux/mutex.h>
#include <linux/poll.h>
#include <linux/kthread.h>
#include <linux/workqueue.h>
#include <linux/jiffies.h>
#include <linux/delay.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("Char device fed by kthread and workqueue");

#define BUF_SIZE 4096
#define DEV_NAME "chrdev_kthread"

static char kernel_buf[BUF_SIZE];
static int data_len;

static DEFINE_MUTEX(buf_mutex);
static DECLARE_WAIT_QUEUE_HEAD(buf_waitq);

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

// 内核线程与工作队列
static struct task_struct *gen_task;
static struct work_struct write_work;

// 模块参数：数据产生间隔，默认间隔为1000ms
static unsigned int interval_ms = 1000;
module_param(interval_ms,uint,0644);
MODULE_PARM_DESC(interval_ms,"data generation interval in ms");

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

	memmove(kernel_buf,kernel_buf + count,data_len - count);
	data_len = data_len - count;

	mutex_unlock(&buf_mutex);
	if(data_len > 0){
		wake_up_interruptible(&buf_waitq);
	}

	return count;
}

// poll：只上报可读
static __poll_t chrdev_poll(struct file *file,poll_table *wait){
	__poll_t mask = 0;
	poll_wait(file,&buf_waitq,wait);

	mutex_lock(&buf_mutex);
	if(data_len > 0)
		mask |= EPOLLIN | EPOLLRDNORM;
	mutex_unlock(&buf_mutex);

	return mask;
}

static struct file_operations chrdev_fops = {
	.owner = THIS_MODULE,
	.read = chrdev_read,
	.poll = chrdev_poll,
};

// 工作队列回调，写入缓冲区
static void write_work_fn(struct work_struct *work){
	char line[64];
	unsigned long ms = jiffies_to_msecs(jiffies);
	int n;

	n = snprintf(line,sizeof(line),"[%lu.%03lu] tick from kernel\n",ms / 1000,ms % 1000);
	mutex_lock(&buf_mutex);

	// 如果空闲空间不够，则丢去最老数据，保证新数据能进来
	if(data_len + n > BUF_SIZE){
		int drop = data_len + n - BUF_SIZE;
		memmove(kernel_buf,kernel_buf + drop,data_len - drop);
		data_len = data_len - drop;
	}

	memcpy(kernel_buf + data_len,line,n);
	data_len = data_len + n;
	mutex_unlock(&buf_mutex);

	wake_up_interruptible(&buf_waitq);
}

// 内核线程：定时把工作提交给工作队列
static int gen_thread_fn(void *data){
	while(!kthread_should_stop()){
		msleep_interruptible(interval_ms);
		if(kthread_should_stop())
			break;
		schedule_work(&write_work);
	}
	return 0;
}

// 模块初始化
static int __init chrdev_init(void){
	int ret;
	ret = alloc_chrdev_region(&dev_num,0,1,DEV_NAME);
	if(ret){
		printk(KERN_ERR "chrdev_kthread:alloc_chrdev_region failed\n");
		return ret;
	}

	cdev_init(&chrdev_cdev,&chrdev_fops);
	chrdev_cdev.owner = THIS_MODULE;
	ret = cdev_add(&chrdev_cdev,dev_num,1);
	if(ret){
		unregister_chrdev_region(dev_num,1);
		return ret;
	}

	dev_class = class_create(DEV_NAME);
	if(IS_ERR(dev_class)){
		cdev_del(&chrdev_cdev);
		unregister_chrdev_region(dev_num,1);
		return PTR_ERR(dev_class);
	}
    device_create(dev_class, NULL, dev_num, NULL, DEV_NAME);

	INIT_WORK(&write_work,write_work_fn);
	gen_task = kthread_run(gen_thread_fn,NULL,"chrdev_kthread_gen");

	if(IS_ERR(gen_task)){
		printk(KERN_ERR "chrdev_kthread:kthread_run failed\n");
		device_destroy(dev_class,dev_num);
		class_destroy(dev_class);
		cdev_del(&chrdev_cdev);
		unregister_chrdev_region(dev_num,1);
		return PTR_ERR(gen_task);
	}

	printk(KERN_INFO "chrdev_kthread:init success,major=%d,interval=%ums\n",MAJOR(dev_num),interval_ms);
	return 0;
}

// 模块卸载，停止线程
static void __exit chrdev_exit(void){
	if(gen_task)
		kthread_stop(gen_task);

	cancel_work_sync(&write_work);

	device_destroy(dev_class,dev_num);
	class_destroy(dev_class);
	cdev_del(&chrdev_cdev);
	unregister_chrdev_region(dev_num,1);

	printk(KERN_INFO "chrdev_kthread:exit success\n");
}

module_init(chrdev_init);
module_exit(chrdev_exit);

