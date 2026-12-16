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
#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/interrupt.h>
#include <linux/workqueue.h>
#include <linux/jiffies.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("hrtimer tick, tasklet and workqueue bottom half");

#define BUF_SIZE 4096
#define DEV_NAME "chrdev_hrtimer"

static char kernel_buf[BUF_SIZE];
static int  data_len;

static DEFINE_MUTEX(buf_mutex);
static DECLARE_WAIT_QUEUE_HEAD(buf_waitq);

static dev_t dev_num;
static struct cdev chrdev_cdev;
static struct class *dev_class;

/* 三个执行体 */
static struct hrtimer tick_timer;        /* 模拟中断源 */
static struct tasklet_struct tick_tasklet; /* 软中断下半部 */
static struct work_struct tick_work;     /* 进程上下文下半部 */

static atomic64_t hrtimer_cnt;
static atomic64_t tasklet_cnt;
static u64 work_cnt;

static unsigned int interval_ms = 200;
module_param(interval_ms, uint, 0644);
MODULE_PARM_DESC(interval_ms, "hrtimer interval in ms");

static bool logged_hrtimer, logged_tasklet, logged_work;

// 用户态读取
static ssize_t chrdev_read(struct file *file, char __user *buf,
                           size_t count, loff_t *ppos)
{
    if (wait_event_interruptible(buf_waitq, READ_ONCE(data_len) > 0))
        return -ERESTARTSYS;

    mutex_lock(&buf_mutex);

    if (count > data_len)
        count = data_len;

    if (copy_to_user(buf, kernel_buf, count)) {
        mutex_unlock(&buf_mutex);
        return -EFAULT;
    }

    memmove(kernel_buf, kernel_buf + count, data_len - count);
    data_len -= count;

    mutex_unlock(&buf_mutex);

    if (data_len > 0)
        wake_up_interruptible(&buf_waitq);

    return count;
}

// poll
static __poll_t chrdev_poll(struct file *file, poll_table *wait)
{
    __poll_t mask = 0;

    poll_wait(file, &buf_waitq, wait);

    mutex_lock(&buf_mutex);
    if (data_len > 0)
        mask |= EPOLLIN | EPOLLRDNORM;
    mutex_unlock(&buf_mutex);

    return mask;
}

static struct file_operations chrdev_fops = {
    .owner = THIS_MODULE,
    .read  = chrdev_read,
    .poll  = chrdev_poll,
};

// 定时器回调：中断上下文
static enum hrtimer_restart tick_hrtimer_fn(struct hrtimer *t)
{
    if (!logged_hrtimer) {
        logged_hrtimer = true;
        printk(KERN_INFO "%s: hrtimer  ctx: in_interrupt=%d in_hardirq=%d in_softirq=%d\n",
               DEV_NAME, in_interrupt() ? 1 : 0,
               in_hardirq() ? 1 : 0, in_softirq() ? 1 : 0);
    }

    atomic64_inc(&hrtimer_cnt);

    /* 推给软中断 */
    tasklet_schedule(&tick_tasklet);

    /* 推给进程上下文 */
    if (!work_pending(&tick_work))
        schedule_work(&tick_work);

    hrtimer_forward_now(t, ms_to_ktime(interval_ms));
    return HRTIMER_RESTART;
}

// tasklet 回调：软中断上下文
static void tick_tasklet_fn(unsigned long data)
{
    if (!logged_tasklet) {
        logged_tasklet = true;
        printk(KERN_INFO "%s: tasklet ctx: in_interrupt=%d in_hardirq=%d in_softirq=%d\n",
               DEV_NAME, in_interrupt() ? 1 : 0,
               in_hardirq() ? 1 : 0, in_softirq() ? 1 : 0);
    }

    atomic64_inc(&tasklet_cnt);
    /* 这里仍然不能睡眠、不能拿 mutex，只能做极短的操作 */
}

// 工作队列回调：进程上下文
static void tick_work_fn(struct work_struct *w)
{
    char line[96];
    int n;

    if (!logged_work) {
        logged_work = true;
        printk(KERN_INFO "%s: work    ctx: in_interrupt=%d in_hardirq=%d in_softirq=%d\n",
               DEV_NAME, in_interrupt() ? 1 : 0,
               in_hardirq() ? 1 : 0, in_softirq() ? 1 : 0);
    }

    mutex_lock(&buf_mutex);

    work_cnt++;
    n = snprintf(line, sizeof(line),
                 "[jiffies=%lu] hrtimer=%lld tasklet=%lld work=%llu\n",
                 jiffies,
                 (long long)atomic64_read(&hrtimer_cnt),
                 (long long)atomic64_read(&tasklet_cnt),
                 work_cnt);

    if (data_len + n > BUF_SIZE) {
        int drop = data_len + n - BUF_SIZE;
        memmove(kernel_buf, kernel_buf + drop, data_len - drop);
        data_len -= drop;
    }

    memcpy(kernel_buf + data_len, line, n);
    data_len += n;

    mutex_unlock(&buf_mutex);

    wake_up_interruptible(&buf_waitq);
}

// 初始化
static int __init chrdev_init(void)
{
    int ret;

    ret = alloc_chrdev_region(&dev_num, 0, 1, DEV_NAME);
    if (ret)
        return ret;

    cdev_init(&chrdev_cdev, &chrdev_fops);
    chrdev_cdev.owner = THIS_MODULE;
    ret = cdev_add(&chrdev_cdev, dev_num, 1);
    if (ret) {
        unregister_chrdev_region(dev_num, 1);
        return ret;
    }

    dev_class = class_create(DEV_NAME);
    if (IS_ERR(dev_class)) {
        cdev_del(&chrdev_cdev);
        unregister_chrdev_region(dev_num, 1);
        return PTR_ERR(dev_class);
    }

    if (IS_ERR(device_create(dev_class, NULL, dev_num, NULL, DEV_NAME))) {
        printk(KERN_ERR "%s: device_create failed\n", DEV_NAME);
        class_destroy(dev_class);
        cdev_del(&chrdev_cdev);
        unregister_chrdev_region(dev_num, 1);
        return -ENODEV;
    }

    /* 计数器清零 */
    atomic64_set(&hrtimer_cnt, 0);
    atomic64_set(&tasklet_cnt, 0);
    work_cnt = 0;

    /* 初始化三个执行体 */
    tasklet_init(&tick_tasklet, tick_tasklet_fn, 0);
    INIT_WORK(&tick_work, tick_work_fn);

    hrtimer_setup(&tick_timer, tick_hrtimer_fn, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
    hrtimer_start(&tick_timer, ms_to_ktime(interval_ms), HRTIMER_MODE_REL);

    printk(KERN_INFO "%s: init success, major=%d, interval=%ums\n",
           DEV_NAME, MAJOR(dev_num), interval_ms);
    return 0;
}

// 卸载：逆序停掉三个执行体
static void __exit chrdev_exit(void)
{
    hrtimer_cancel(&tick_timer);      /* 先停定时器，不再产生新触发 */
    tasklet_kill(&tick_tasklet);      /* 等软中断里的 tasklet 执行完 */
    cancel_work_sync(&tick_work);     /* 等工作队列里的任务收尾 */

    device_destroy(dev_class, dev_num);
    class_destroy(dev_class);
    cdev_del(&chrdev_cdev);
    unregister_chrdev_region(dev_num, 1);

    printk(KERN_INFO "%s: exit success\n", DEV_NAME);
}

module_init(chrdev_init);
module_exit(chrdev_exit);
