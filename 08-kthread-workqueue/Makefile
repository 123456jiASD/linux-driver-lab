KERNELDIR := /root/kernel-dev/linux-7.3.8
PWD := $(shell pwd)

obj-m := chrdev_kthread.o

all:
	make -C $(KERNELDIR) M=$(PWD) modules

clean:
	make -C $(KERNELDIR) M=$(PWD) clean

