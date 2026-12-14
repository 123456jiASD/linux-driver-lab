# 02 基础字符设备
实现 1KB 内核缓冲区的字符设备，用户态通过 read/write 与内核交换数据，
设备节点需手动 mknod 创建。
## 关键 API
| API | 作用 |
|---|---|
| alloc_chrdev_region | 动态申请设备号 |
| cdev_init / cdev_add | 绑定操作函数集并注册 |
| copy_to_user / copy_from_user | 跨地址空间安全拷贝 |



## 编译与验证
    
make
    
insmod chrdev.ko
    
dmesg | tail
    
mknod /dev/chrdev_test c <major> 0
    
gcc test.c -o test && ./test
## 易错点
- cdev_init 只接受 (cdev, fops) 两个参数。
- 错误码是 -EFAULT，不是 -FEAULT。
- 卸载后旧节点失效，重载后主设备号可能变化。
