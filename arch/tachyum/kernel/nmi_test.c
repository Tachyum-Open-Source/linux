#include <linux/linkage.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/cpuhotplug.h>

static volatile u64 tachyum_nmi_test_spin = 1;
static struct kobject *tachyum_nmi_test_kobj = NULL;

// trick for qemu
noinline void tachyum_nmi_test_do_nothing(void)
{
	__asm("fence;nop");
}

static ssize_t tachyum_nmi_test_show(struct kobject *k, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "0x%lx\n", 0);
}

static ssize_t tachyum_nmi_test_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	unsigned long value;

	if (!_kstrtoul(buf, 16, &value))
		if (value == 0xdeadbeef) {
			raw_local_irq_disable();
			while (tachyum_nmi_test_spin)
				tachyum_nmi_test_do_nothing();

		}
	else
		pr_warn("tachyum_nmi_test: incorrect format \n");
	return count;
}

static struct kobj_attribute inject_deadlock =
	__ATTR(inject_deadlock, 0640, tachyum_nmi_test_show, tachyum_nmi_test_store);


static int __init tachyum_nmi_test_init(void)
{
	tachyum_nmi_test_kobj = kobject_create_and_add("nmi_test", NULL);
	if (sysfs_create_file(tachyum_nmi_test_kobj, &inject_deadlock.attr))
		return -ENOMEM;
	return 0;
}

static void __exit tachyum_nmi_test_exit(void)
{
	// platform_driver_unregister(&tile_serial_platform_driver);
	// uart_unregister_driver(&tile_uart_driver);
}

module_init(tachyum_nmi_test_init);
module_exit(tachyum_nmi_test_exit);

MODULE_DESCRIPTION("Tachyum deadlock test driver");
MODULE_LICENSE("GPL v2");
