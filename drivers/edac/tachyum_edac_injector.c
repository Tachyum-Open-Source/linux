#define DRVNAME "tachyum_edac_injector"

#include <linux/linkage.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/cpuhotplug.h>
#include "asm/cpu_registers.h"

static struct kobject *tachyum_injector_kobj = NULL;

static ssize_t mcr2_injc0_show(struct kobject *k, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "0x%lx\n", csr_read(mcr2_injc0));
}

static ssize_t mcr2_injc0_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	unsigned long value;

	if (!_kstrtoul(buf, 16, &value))
		csr_write(mcr2_injc0, value);
	else
		pr_warn("mcr2_injc0: incorrect format \n");
	return count;
}

static ssize_t mcr2_injc1_show(struct kobject *k, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "0x%lx\n", csr_read(mcr2_injc1));
}

static ssize_t mcr2_injc1_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	unsigned long value;

	if (!_kstrtoul(buf, 16, &value))
		csr_write(mcr2_injc1, value);
	else
		pr_warn("mcr2_injc1: incorrect format \n");
	return count;
}

static ssize_t mcr2_injs_show(struct kobject *k, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "0x%lx\n", csr_read(mcr2_injs));
}

static ssize_t mcr2_injs_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	unsigned long value;

	if (!_kstrtoul(buf, 16, &value))
		csr_write(mcr2_injs, value);
	else
		pr_warn("mcr2_injs: incorrect format \n");
	return count;
}

static struct kobj_attribute mcr2_injc0_attr =
	__ATTR(mcr2_injc0, 0640, mcr2_injc0_show, mcr2_injc0_store);

static struct kobj_attribute mcr2_injc1_attr =
	__ATTR(mcr2_injc1, 0640, mcr2_injc1_show, mcr2_injc1_store);

static struct kobj_attribute mcr2_injs_attr =
	__ATTR(mcr2_injs, 0640, mcr2_injs_show, mcr2_injs_store);

static int tachyum_edac_injector_probe(struct platform_device *pdev)
{
	tachyum_injector_kobj = kobject_create_and_add("edac_tachyum", NULL);
	if (tachyum_injector_kobj == NULL)
		goto cleanup_injector;
	if (sysfs_create_file(tachyum_injector_kobj, &mcr2_injc0_attr.attr))
		goto cleanup_injc0;
	if (sysfs_create_file(tachyum_injector_kobj, &mcr2_injc1_attr.attr))
		goto cleanup_injc1;
	if (sysfs_create_file(tachyum_injector_kobj, &mcr2_injs_attr.attr))
		goto cleanup_injs;
	return 0;

cleanup_injs:
	sysfs_remove_file(tachyum_injector_kobj, &mcr2_injc1_attr.attr);
cleanup_injc1:
	sysfs_remove_file(tachyum_injector_kobj, &mcr2_injc0_attr.attr);
cleanup_injc0:
	kobject_put(tachyum_injector_kobj);
	tachyum_injector_kobj = NULL;
cleanup_injector:
	return -ENOMEM;
}

static void tachyum_edac_injector_remove(struct platform_device *pdev)
{
	if (tachyum_injector_kobj != NULL) {
		sysfs_remove_file(tachyum_injector_kobj, &mcr2_injs_attr.attr);
		sysfs_remove_file(tachyum_injector_kobj, &mcr2_injc1_attr.attr);
		sysfs_remove_file(tachyum_injector_kobj, &mcr2_injc0_attr.attr);
		kobject_put(tachyum_injector_kobj);
		tachyum_injector_kobj = NULL;
	}
}

static struct platform_driver tachyum_edac_injector_driver = {
	.probe    = tachyum_edac_injector_probe,
	.remove   = tachyum_edac_injector_remove,
	.driver = {
		.name = DRVNAME,
	}
};

static int __init tachyum_edac_injector_init(void)
{
	int result;

	if (IS_ERR(platform_device_register_simple(DRVNAME, 0, NULL, 0)))
		return -ENXIO;

	result = platform_driver_register(&tachyum_edac_injector_driver);
	if (result != 0)
		return result;

	return 0;
}

static void __exit tachyum_edac_injector_exit(void)
{
	platform_driver_unregister(&tachyum_edac_injector_driver);
}

module_init(tachyum_edac_injector_init);
module_exit(tachyum_edac_injector_exit);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Tachyum");
MODULE_DESCRIPTION("EDAC Injector driver for Prodigy");
