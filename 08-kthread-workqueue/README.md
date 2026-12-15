# 08 内核线程 + 工作队列

内核线程按固定间隔把任务提交给工作队列，工作队列在进程上下文写入缓冲区并
唤醒等待队列，用户态用 poll + read 消费数据。

## 关键 API
| API | 作用 |
|---|---|
| kthread_run / kthread_stop | 创建与停止内核线程 |
| kthread_should_stop | 线程内检测退出请求 |
| schedule_work / cancel_work_sync | 提交工作、卸载时等待工作完成 |
| module_param | 暴露 interval_ms 供 insmod 时传参 |

## 编译与验证
    make
    insmod chrdev_kthread.ko interval_ms=200
    gcc -Wall test.c -o test && ./test
    rmmod chrdev_kthread

## 易错点
- 卸载顺序必须是 kthread_stop 在前、cancel_work_sync 在后，否则线程可能再提交一次工作。
- 中断上下文不能睡眠，所以写缓冲区的活必须交给工作队列。
- 时间戳用 jiffies 而不是实时时钟，避免依赖 time64_to_tm 等接口。
