# 09 中断上下半部：hrtimer + tasklet + 工作队列

用 hrtimer 回调模拟中断源，在回调里分别调度 tasklet（软中断）与 workqueue
（进程上下文），通过 in_interrupt 标志实测三者的执行上下文差异。

## 关键 API
| API | 作用 |
|---|---|
| hrtimer_init / hrtimer_start | 初始化并启动高精度定时器 |
| hrtimer_forward_now / HRTIMER_RESTART | 周期性触发 |
| tasklet_init / tasklet_schedule | 软中断下半部 |
| schedule_work / cancel_work_sync | 进程上下文下半部 |
| in_interrupt / in_hardirq / in_softirq | 判断当前上下文 |

## 实测结论
- hrtimer 回调：in_interrupt=1，不能睡眠、不能拿 mutex
- tasklet：in_interrupt=1，同样不能睡眠
- workqueue：in_interrupt=0，可以睡眠、可以拿 mutex

## 编译与验证
    make
    insmod chrdev_hrtimer.ko interval_ms=200
    dmesg | tail -6        # 看三行 ctx 打印
    gcc -Wall test.c -o test && ./test
    rmmod chrdev_hrtimer

## 易错点
- 定时器/软中断回调里绝不能调用 mutex_lock，会触发 sleeping function called from invalid context。
- 卸载顺序必须先 hrtimer_cancel，再 tasklet_kill，最后 cancel_work_sync。
- 中断上下文里的计数器必须用 atomic64，普通 u64 会有并发竞争。
