#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
MODULE_LICENSE("GPL");
MODULE_AUTHOR("YHHQ");
MODULE_DESCRIPTION("My first kernel module");
static int __init hello_init(void)
{
printk(KERN_INFO "===Hello,Linux Kernel 7.3.8! ===\n");
return 0;
}
static void __exit hello_exit(void)
{
printk(KERN_INFO "===Goodbye,kernel module! ===\n");
}
module_init(hello_init);
module_exit(hello_exit);
