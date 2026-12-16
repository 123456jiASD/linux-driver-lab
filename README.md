# Linux 字符设备驱动实验
在自行编译的 Linux 内核上从零实现的一组 out-of-tree 字符设备驱动，
按能力递进覆盖模块加载、设备注册、控制命令、并发保护、阻塞 IO 与多路复用。
## 环境
- 内核：自行编译的 Linux 7.3.8（x86_64）
- 编译方式：out-of-tree 模块（kbuild）
- 测试：root 权限，用户态程序 gcc 编译
## 模块一览
| 目录 | 功能 | 核心技术 |
|---|---|---|
| 01-hello-module | 内核模块骨架 | module_init / printk |
| 02-chrdev-basic | 基础字符设备，手动 mknod | cdev / file_operations |
| 03-chrdev-auto-node | 加载即自动生成 /dev 节点 | class_create / device_create |
| 04-chrdev-ioctl | 用户态控制内核参数 | unlocked_ioctl / _IO 命令码 |
| 05-chrdev-mutex | 多进程并发安全 | mutex 临界区保护 |
| 06-chrdev-waitqueue | 读阻塞、写唤醒 | wait_event_interruptible |
| 07-chrdev-poll | 支持 select/poll/epoll | poll_wait / EPOLLIN |
| 08-kthread-workqueue | 内核线程定时产生数据 | kthread / workqueue / module_param |
| 09-hrtimer-tasklet | hrtimer 触发 + tasklet/workqueue 下半部 | hrtimer / tasklet / in_interrupt |



## 快速开始
    
cd 07-chrdev-poll
    
make && insmod chrdev_poll.ko
    
gcc -Wall test.c -o test && ./test
## 说明
- Makefile 中的 KERNELDIR 需改成你本机的内核源码树路径。
- 加载时的 signature missing 警告属正常现象，未签名模块不影响功能。
## License
GPL-2.0，见 LICENSE。
