
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/of_platform.h>

#define	DEVICE_NAME		"tachyum-mcc"

#ifndef _str
#define _str(x) #x
#endif
#ifndef str
#define str(x) _str(x)
#endif

#define MCC_REGOFS_ERR_INSERT		(0x18)

#define MCC_REGOFS_EPMU_COUNTER0	(0x400000)
#define MCC_REGOFS_EPMU_COUNTER1	(0x400008)
#define MCC_REGOFS_EPMU_COUNTER2	(0x400010)
#define MCC_REGOFS_EPMU_COUNTER3	(0x400018)
#define MCC_REGOFS_EPMU_COUNTER4	(0x400020)
#define MCC_REGOFS_EPMU_COUNTER5	(0x400028)
#define MCC_REGOFS_EPMU_COUNTER6	(0x400030)
#define MCC_REGOFS_EPMU_COUNTER7	(0x400038)

#define MCC_REGOFS_EPMU_COUNTER0_CNTL	(0x400040)
#define MCC_REGOFS_EPMU_COUNTER1_CNTL	(0x400048)
#define MCC_REGOFS_EPMU_COUNTER2_CNTL	(0x400050)
#define MCC_REGOFS_EPMU_COUNTER3_CNTL	(0x400058)
#define MCC_REGOFS_EPMU_COUNTER4_CNTL	(0x400060)
#define MCC_REGOFS_EPMU_COUNTER5_CNTL	(0x400068)
#define MCC_REGOFS_EPMU_COUNTER6_CNTL	(0x400070)
#define MCC_REGOFS_EPMU_COUNTER7_CNTL	(0x400078)

#define MCC_REGOFS_GLBL_CNTL		(0x400080)
#define MCC_REGOFS_BANK_ERR		(0x000200)
#define MCC_REGOFS_BANK			(0x000100)

struct mcc_device {
	void __iomem *base;
};

struct mcc_kobj {
	struct kobject kobject;
	struct mcc_device * mcc_device;
};

static ssize_t mccreg_show(
	struct device *dev, struct device_attribute *attr, char *buf, u64 regofs)
{
	struct mcc_device *mcc = (struct mcc_device*)dev_get_drvdata(dev);
	unsigned long value;
	
	value = readq(mcc->base + regofs);
	return sprintf(buf, "0x%lx\n", value);
}

static ssize_t mccreg_store(
	struct device *dev, struct device_attribute *attr, const char *buf, size_t count, u64 regofs)
{
	struct mcc_device *mcc = (struct mcc_device*)dev_get_drvdata(dev);
	unsigned long value;

	if (!_kstrtoul(buf, 16, &value))
		writeq(value, mcc->base + regofs);
	else
		pr_warn("err_inject_store: incorrect format \n");
	return count;
}

#define ATTR_BLOCK(gen_name, gen_ofs, gen_perm)							\
static ssize_t gen_name##_show(									\
	struct device *dev, struct device_attribute *attr, char *buf)				\
{												\
	return mccreg_show(dev, attr, buf, gen_ofs);						\
}												\
												\
static ssize_t gen_name##_store(								\
	struct device *dev, struct device_attribute *attr, const char *buf, size_t count)	\
{												\
	return mccreg_store(dev, attr, buf, count, gen_ofs);					\
}												\
												\
static struct device_attribute gen_name##_attr = {						\
	.attr = { .name = str(gen_name), .mode = gen_perm},					\
	.show = gen_name##_show,								\
	.store = gen_name##_store								\
};

ATTR_BLOCK(err_inject, MCC_REGOFS_ERR_INSERT, 0640)

ATTR_BLOCK(epmu_counter0, MCC_REGOFS_EPMU_COUNTER0, 0640)
ATTR_BLOCK(epmu_counter1, MCC_REGOFS_EPMU_COUNTER1, 0640)
ATTR_BLOCK(epmu_counter2, MCC_REGOFS_EPMU_COUNTER2, 0640)
ATTR_BLOCK(epmu_counter3, MCC_REGOFS_EPMU_COUNTER3, 0640)
ATTR_BLOCK(epmu_counter4, MCC_REGOFS_EPMU_COUNTER4, 0640)
ATTR_BLOCK(epmu_counter5, MCC_REGOFS_EPMU_COUNTER5, 0640)
ATTR_BLOCK(epmu_counter6, MCC_REGOFS_EPMU_COUNTER6, 0640)
ATTR_BLOCK(epmu_counter7, MCC_REGOFS_EPMU_COUNTER7, 0640)

ATTR_BLOCK(glbl_cntl, MCC_REGOFS_GLBL_CNTL, 0640)
ATTR_BLOCK(bank, MCC_REGOFS_BANK, 0640)
ATTR_BLOCK(bank_err, MCC_REGOFS_BANK_ERR, 0640)

ATTR_BLOCK(epmu_counter0_cntl, MCC_REGOFS_EPMU_COUNTER0_CNTL, 0640)
ATTR_BLOCK(epmu_counter1_cntl, MCC_REGOFS_EPMU_COUNTER1_CNTL, 0640)
ATTR_BLOCK(epmu_counter2_cntl, MCC_REGOFS_EPMU_COUNTER2_CNTL, 0640)
ATTR_BLOCK(epmu_counter3_cntl, MCC_REGOFS_EPMU_COUNTER3_CNTL, 0640)
ATTR_BLOCK(epmu_counter4_cntl, MCC_REGOFS_EPMU_COUNTER4_CNTL, 0640)
ATTR_BLOCK(epmu_counter5_cntl, MCC_REGOFS_EPMU_COUNTER5_CNTL, 0640)
ATTR_BLOCK(epmu_counter6_cntl, MCC_REGOFS_EPMU_COUNTER6_CNTL, 0640)
ATTR_BLOCK(epmu_counter7_cntl, MCC_REGOFS_EPMU_COUNTER7_CNTL, 0640)

// TODO: old aliases for demo, need to be removed
ATTR_BLOCK(total_symbols_corrected, MCC_REGOFS_EPMU_COUNTER4, 0640)
ATTR_BLOCK(single_symbol_error_cases, MCC_REGOFS_EPMU_COUNTER5, 0640)
ATTR_BLOCK(double_symbol_error_cases, MCC_REGOFS_EPMU_COUNTER6, 0640)
ATTR_BLOCK(uncorrectable_errors, MCC_REGOFS_EPMU_COUNTER7, 0640)

static struct attribute *mcc_attrs[] = {
	&err_inject_attr.attr,

	&epmu_counter0_attr.attr,
	&epmu_counter1_attr.attr,
	&epmu_counter2_attr.attr,
	&epmu_counter3_attr.attr,
	&epmu_counter4_attr.attr,
	&epmu_counter5_attr.attr,
	&epmu_counter6_attr.attr,
	&epmu_counter7_attr.attr,

	&glbl_cntl_attr.attr,
	&bank_attr.attr,
	&bank_err_attr.attr,

	&epmu_counter0_cntl_attr.attr,
	&epmu_counter1_cntl_attr.attr,
	&epmu_counter2_cntl_attr.attr,
	&epmu_counter3_cntl_attr.attr,
	&epmu_counter4_cntl_attr.attr,
	&epmu_counter5_cntl_attr.attr,
	&epmu_counter6_cntl_attr.attr,
	&epmu_counter7_cntl_attr.attr,

// TODO: old aliases for demo, need to be removed
	&total_symbols_corrected_attr.attr,
	&single_symbol_error_cases_attr.attr,
	&double_symbol_error_cases_attr.attr,
	&uncorrectable_errors_attr.attr,

	NULL,
};
ATTRIBUTE_GROUPS(mcc);

static int tachyum_mcc_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mcc_device *mcc;

	mcc = devm_kzalloc(dev, sizeof(*mcc), GFP_KERNEL);
	if (!mcc)
		return -ENOMEM;

	platform_set_drvdata(pdev, mcc);

	mcc->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(mcc->base))
		return PTR_ERR(mcc->base);

	/*
	 * The sysfs attributes are registered via the driver's dev_groups,
	 * so the driver core creates them after probe and, crucially, removes
	 * them on unbind before the devm-managed drvdata and iomem are freed.
	 */
	return 0;
}

static void tachyum_mcc_remove(struct platform_device *pdev)
{

}

static const struct of_device_id tachyum_mcc_dt_ids[] = {
	{ .compatible = "tachyum,mcc" },
	{ }
};
MODULE_DEVICE_TABLE(of, tachyum_mcc_dt_ids);

static struct platform_driver tachyum_mcc_driver = {
	.probe		= tachyum_mcc_probe,
	.remove_new	= tachyum_mcc_remove,
	.driver		= {
		.name	= DEVICE_NAME,
		.of_match_table = of_match_ptr(tachyum_mcc_dt_ids),
		.dev_groups = mcc_groups,
	},
};

module_platform_driver(tachyum_mcc_driver);

MODULE_DESCRIPTION("Tachyum MCC driver");
MODULE_LICENSE("GPL");
