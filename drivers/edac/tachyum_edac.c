#define DRVNAME "tachyum_edac"

#include <linux/linkage.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/edac.h>
#include <linux/cpuhotplug.h>
#include "asm/cpu_registers.h"
#include "edac_module.h"

enum {
	TACHYUM_MCRS_ERR_UNC_NOTCORRECTED,
	TACHYUM_MCRS_ERR_COR_CORRECTED,
	TACHYUM_MCRS_ERR_UNC_POISONED,
	TACHYUM_MCRS_ERR_UNC_FATAL,
};

static const char * error_msg[] = {
	[TACHYUM_MCRS_ERR_UNC_NOTCORRECTED] = "uncorrectable/not corrected",
	[TACHYUM_MCRS_ERR_COR_CORRECTED] = "correctable/corrected",
	[TACHYUM_MCRS_ERR_UNC_POISONED] = "uncorrectable/poisoned",
	[TACHYUM_MCRS_ERR_UNC_FATAL] = "uncorrectable/fatal",
};

static u16 mcr0_thres = 1;
static u16 mcr1_thres = 1;
static u16 mcr2_thres = 1;
static u16 mcr3_thres = 1;
static u16 mcr4_thres = 1;
static u16 mcr5_thres = 1;

static bool mcr0_excen = 1;
static bool mcr1_excen = 1;
static bool mcr2_excen = 1;
static bool mcr3_excen = 1;
static bool mcr4_excen = 1;
static bool mcr5_excen = 1;

/* Set corrected register based on default values - available as module parameters */
static void tachyum_edac_update_corrected(void)
{
	csr_write(mcr0_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr0_excen) | TACHYUM_MCR0_CORRECTED_THRES_DEPS(mcr0_thres));
	csr_write(mcr1_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr1_excen) | TACHYUM_MCR1_CORRECTED_THRES_DEPS(mcr1_thres));
	csr_write(mcr2_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr2_excen) | TACHYUM_MCR2_CORRECTED_THRES_DEPS(mcr2_thres));
	csr_write(mcr3_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr3_excen) | TACHYUM_MCR3_CORRECTED_THRES_DEPS(mcr3_thres));
	csr_write(mcr4_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr4_excen) | TACHYUM_MCR4_CORRECTED_THRES_DEPS(mcr4_thres));
	csr_write(mcr5_corrected, TACHYUM_MCR0_CORRECTED_CME_DEPS(mcr5_excen) | TACHYUM_MCR5_CORRECTED_THRES_DEPS(mcr5_thres));
}

static void tachyum_edac_update_corrected_for_all(void)
{
	int cpu;
	cpumask_t cpu_mask;

	// update 'corrected' on current cpu
	tachyum_edac_update_corrected();
	// broadcast 'corrected' update on remaining cpus
	cpu = smp_processor_id();
	cpu_mask = *cpu_online_mask;
	cpumask_clear_cpu(cpu, &cpu_mask);
	smp_call_function_many(&cpu_mask, (smp_call_func_t)tachyum_edac_update_corrected, NULL, 0);
}

static int tachyum_thres_set(const char *val, const struct kernel_param *kp)
{
	int ret;

	ret = param_set_ushort(val, kp);
	if (ret < 0)
		return ret;
	tachyum_edac_update_corrected_for_all();

	return ret;
}

static int tachyum_excen_set(const char *val, const struct kernel_param *kp)
{
	int ret;

	ret = param_set_bool(val, kp);
	if (ret < 0)
		return ret;
	tachyum_edac_update_corrected_for_all();

	return ret;
}

static const struct kernel_param_ops tachyum_thres_ops = {
	.set = tachyum_thres_set,
	.get = param_get_ushort,
};

static const struct kernel_param_ops tachyum_excen_ops = {
	.set = tachyum_excen_set,
	.get = param_get_bool,
};

#define TACHYUM_EDAC_PARAM(name, desc)							\
module_param_cb(name##_thres, &tachyum_thres_ops, &name##_thres, S_IRUGO | S_IWUSR);	\
MODULE_PARM_DESC(name##_thres, desc " threshold");					\
module_param_cb(name##_en, &tachyum_excen_ops, &name##_excen, S_IRUGO | S_IWUSR);		\
MODULE_PARM_DESC(name##_en, desc " exception enabled");

TACHYUM_EDAC_PARAM(mcr0, "MCR0 (frontend)")
TACHYUM_EDAC_PARAM(mcr1, "MCR0 (backend)")
TACHYUM_EDAC_PARAM(mcr2, "MCR0 (dcache)")
TACHYUM_EDAC_PARAM(mcr3, "MCR0 (l2cache)")
TACHYUM_EDAC_PARAM(mcr4, "MCR0 (tlb)")
TACHYUM_EDAC_PARAM(mcr5, "MCR0 (mesh)")

struct tachyum_edac_dev {
	struct edac_device_ctl_info *dci;
	struct platform_device *pdev;
};

struct tachyum_edac_dev *edac_dev = NULL;
#define TACHYUM_MSG_LEN (160)

enum {
	TACHYUM_MCR_FRONTEND,
	TACHYUM_MCR_BACKEND,
	TACHYUM_MCR_DCACHE,
	TACHYUM_MCR_L2CACHE,
	TACHYUM_MCR_TLB,
	TACHYUM_MCR_MESH,
	TACHYUM_NR_OF_MCR /* last */
};

static const char *tachyum_mcr_names[TACHYUM_NR_OF_MCR] = {
	[TACHYUM_MCR_FRONTEND]	= "frontend",
	[TACHYUM_MCR_BACKEND]	= "backend",
	[TACHYUM_MCR_DCACHE]	= "dcache",
	[TACHYUM_MCR_L2CACHE]	= "l2cache",
	[TACHYUM_MCR_TLB]		= "tlb",
	[TACHYUM_MCR_MESH]	= "mesh",
};

static inline u64 tachyum_edac_read_status(u32 bank_type)
{
	switch (bank_type) {
		case TACHYUM_MCR_FRONTEND:
			return csr_read(mcr0_status);
		case TACHYUM_MCR_BACKEND:
			return csr_read(mcr1_status);
		case TACHYUM_MCR_DCACHE:
			return csr_read(mcr2_status);
		case TACHYUM_MCR_L2CACHE:
			return csr_read(mcr3_status);
		case TACHYUM_MCR_TLB:
			return csr_read(mcr4_status);
		case TACHYUM_MCR_MESH:
			return csr_read(mcr5_status);
	}
	return 0;
}

static inline void tachyum_edac_write_status(u32 bank_type, u64 value)
{
	switch (bank_type) {
		case TACHYUM_MCR_FRONTEND:
			csr_write(mcr0_status, value);
			break;
		case TACHYUM_MCR_BACKEND:
			csr_write(mcr1_status, value);
			break;
		case TACHYUM_MCR_DCACHE:
			csr_write(mcr2_status, value);
			break;
		case TACHYUM_MCR_L2CACHE:
			csr_write(mcr3_status, value);
			break;
		case TACHYUM_MCR_TLB:
			csr_write(mcr4_status, value);
			break;
		case TACHYUM_MCR_MESH:
			csr_write(mcr5_status, value);
			break;
	}
}

static inline u64 tachyum_edac_read_address(u32 bank_type)
{
	switch (bank_type) {
		case TACHYUM_MCR_FRONTEND:
			return csr_read(mcr0_address);
		case TACHYUM_MCR_BACKEND:
			return csr_read(mcr1_address);
		case TACHYUM_MCR_DCACHE:
			return csr_read(mcr2_address);
		case TACHYUM_MCR_L2CACHE:
			return csr_read(mcr3_address);
		case TACHYUM_MCR_TLB:
			return csr_read(mcr4_address);
		case TACHYUM_MCR_MESH:
			return csr_read(mcr5_address);
	}
	return 0;
}

static inline u64 tachyum_edac_read_info(u32 bank_type)
{
	switch (bank_type) {
		case TACHYUM_MCR_FRONTEND:
			return csr_read(mcr0_addr_info);
		case TACHYUM_MCR_BACKEND:
			return csr_read(mcr1_addr_info);
		case TACHYUM_MCR_DCACHE:
			return csr_read(mcr2_addr_info);
		case TACHYUM_MCR_L2CACHE:
			return csr_read(mcr3_addr_info);
		case TACHYUM_MCR_TLB:
			return csr_read(mcr4_addr_info);
		case TACHYUM_MCR_MESH:
			return csr_read(mcr5_addr_info);
	}
	return 0;
}

typedef void (*tachyum_edac_decode)(u32 bank_type, char *edac_msg, u32 edac_msg_len, u32 hwcpu, u64 status);

static void tachyum_edac_decode_generic(u32 bank_type, char *edac_msg, u32 edac_msg_len, u32 hwcpu, u64 status)
{
	u64 address, info;

	if (status & TACHYUM_MCR0_STATUS_ADR_MASK) {
		address = tachyum_edac_read_address(bank_type);
		info = tachyum_edac_read_info(bank_type);
		snprintf(edac_msg, TACHYUM_MSG_LEN, "%s, raw: %llx %llx %llx", tachyum_mcr_names[bank_type], status, address, info);
	} else
		snprintf(edac_msg, TACHYUM_MSG_LEN, "%s, raw: %llx", tachyum_mcr_names[bank_type], status);
}

static void tachyum_edac_decode_dcache(u32 bank_type, char *edac_msg, u32 edac_msg_len, u32 hwcpu, u64 status)
{
	u64 address, info;
	u32 err_id = status & 3;
	u32 ecc_syndrome = (status >> 2) & 0x3F;

	if (status & TACHYUM_MCR0_STATUS_ADR_MASK) {
		address = tachyum_edac_read_address(bank_type);
		info = tachyum_edac_read_info(bank_type);
		snprintf(edac_msg, TACHYUM_MSG_LEN,
			"%s, %s error detected. index: %d, way: %d, mem-bank: %d, syndrome: %d, raw: %llx %llx %llx",
			tachyum_mcr_names[bank_type], error_msg[err_id],
			(u8)(((address) >> 8) & 0xFF), (u8)(((address) >> 16) & 1), (u8)(address & 3),
			ecc_syndrome, status, address, info);
	} else
		snprintf(edac_msg, TACHYUM_MSG_LEN,
			"%s, %s error detected. syndrome: %d, raw: %llx",
			tachyum_mcr_names[bank_type], error_msg[err_id],
			ecc_syndrome, status);
}

tachyum_edac_decode make_bank_report[] = {
	[TACHYUM_MCR_FRONTEND] = tachyum_edac_decode_generic,
	[TACHYUM_MCR_BACKEND] = tachyum_edac_decode_generic,
	[TACHYUM_MCR_DCACHE] = tachyum_edac_decode_dcache,
	[TACHYUM_MCR_L2CACHE] = tachyum_edac_decode_generic,
	[TACHYUM_MCR_TLB] = tachyum_edac_decode_generic,
	[TACHYUM_MCR_MESH] = tachyum_edac_decode_generic,
};

static void tachyum_edac_check_report_clear(u32 bank_type, char *edac_msg, u32 edac_msg_len, u32 hwcpu)
{
	u64 status = tachyum_edac_read_status(bank_type);
	if (status & TACHYUM_MCR0_STATUS_V_MASK) {
		make_bank_report[bank_type](bank_type, edac_msg, edac_msg_len, hwcpu, status);
		if (status & TACHYUM_MCR0_STATUS_UNC_MASK)
			edac_device_handle_ue(edac_dev->dci, hwcpu, bank_type, edac_msg);
		else
			edac_device_handle_ce(edac_dev->dci, hwcpu, bank_type, edac_msg);
		tachyum_edac_write_status(bank_type, 0);
	}
}

static void tachyum_edac_clear_all(void)
{
	csr_write(mcr0_status, 0);
	csr_write(mcr1_status, 0);
	csr_write(mcr2_status, 0);
	csr_write(mcr3_status, 0);
	csr_write(mcr4_status, 0);
	csr_write(mcr5_status, 0);
}

static void tachyum_edac_report_mcr(void)
{
	u32 hwcpu;
	char edac_msg[TACHYUM_MSG_LEN + 1];

	if (edac_dev == NULL)
		return;

	hwcpu = FIELD_GET(TACHYUM_xCORE_VCORE_MASK, csr_read(kcore));
	tachyum_edac_check_report_clear(TACHYUM_MCR_FRONTEND, edac_msg, TACHYUM_MSG_LEN, hwcpu);
	tachyum_edac_check_report_clear(TACHYUM_MCR_BACKEND, edac_msg, TACHYUM_MSG_LEN, hwcpu);
	tachyum_edac_check_report_clear(TACHYUM_MCR_DCACHE, edac_msg, TACHYUM_MSG_LEN, hwcpu);
	tachyum_edac_check_report_clear(TACHYUM_MCR_L2CACHE, edac_msg, TACHYUM_MSG_LEN, hwcpu);
	tachyum_edac_check_report_clear(TACHYUM_MCR_TLB, edac_msg, TACHYUM_MSG_LEN, hwcpu);
	tachyum_edac_check_report_clear(TACHYUM_MCR_MESH, edac_msg, TACHYUM_MSG_LEN, hwcpu);
}

static void tachyum_edac_handler(struct pt_regs *regs, u64 isr)
{
	tachyum_edac_report_mcr();
}

static void tachyum_edac_enable_global_mcr(void)
{
	csr_write(mcr_control, TACHYUM_MCR_CONTROL_EN_MASK);
}

static void tachyum_edac_enable_current_mcr(void)
{
	/* Enable all MCR sources for each bank */
	csr_write(mcr0_control, ~(0UL));
	csr_write(mcr1_control, ~(0UL));
	csr_write(mcr2_control, ~(0UL));
	csr_write(mcr3_control, ~(0UL));
	csr_write(mcr4_control, ~(0UL));
	csr_write(mcr5_control, ~(0UL));

	tachyum_edac_update_corrected();

	/* Configure MCR interrupt delivery and lift global enable */
	csr_write(kicmcr, TACHYUM_xICMCR_IRQL_DEPS(TACHYUM_IRQL_DEFAULT) | TACHYUM_xICMCR_EN_MASK);
}

static void tachyum_edac_disable_global_mcr(void)
{
	csr_write(mcr_control, 0);
}

static void tachyum_edac_disable_current_mcr(void)
{
	/* Disable MCR interrupt delivery */
	csr_write(kicmcr, 0);
#if 0
	// NOTE: Confirm with HW that 'mcrx_control' are not pcpu shared
	/* Disable all MCR sources for each bank */
	csr_write(mcr0_control, 0UL);
	csr_write(mcr1_control, 0UL);
	csr_write(mcr2_control, 0UL);
	csr_write(mcr3_control, 0UL);
	csr_write(mcr4_control, 0UL);
	csr_write(mcr5_control, 0UL);
#endif
}

static int tachyum_edac_starting_cpu(unsigned int cpu)
{
	tachyum_edac_clear_all();
	tachyum_edac_enable_current_mcr();
	return 0;
}

static int tachyum_edac_dying_cpu(unsigned int cpu)
{
	tachyum_edac_disable_current_mcr();
	return 0;
}

static int tachyum_edac_probe(struct platform_device *pdev)
{
	struct tachyum_edac_dev *tdev = NULL;
	int ret;

	tdev = devm_kzalloc(&pdev->dev, sizeof(*tdev), GFP_KERNEL);
	platform_set_drvdata(pdev, tdev);

	tdev->pdev = pdev;

	tdev->dci = edac_device_alloc_ctl_info(0, "cpu", num_possible_cpus(), "bank",
			TACHYUM_NR_OF_MCR, 0, edac_device_alloc_index());
	tdev->dci->dev = &pdev->dev;
	tdev->dci->mod_name = "Tachyum MCR";
	tdev->dci->ctl_name = dev_name(&pdev->dev);
	tdev->dci->dev_name = dev_name(&pdev->dev);

	if (edac_device_add_device(tdev->dci)) {
		pr_err("Cannot register edac \n");
		goto err;
	}

	/* Deliver errors to 'tachyum_edac_handler' */
	tachyum_set_error_handler(tachyum_edac_handler);

	edac_dev = tdev;

	ret = cpuhp_setup_state(CPUHP_AP_IRQ_TACHYUM_MCR_STARTING, "irqchip/tachyum/mcr:starting",
			tachyum_edac_starting_cpu, tachyum_edac_dying_cpu);
	if (ret < 0)
		goto err;

	tachyum_edac_enable_global_mcr();
	return 0;

err:
	tachyum_set_error_handler(NULL);
	edac_device_free_ctl_info(tdev->dci);
	return -ENOMEM;
}

static void tachyum_edac_remove(struct platform_device *pdev)
{
	struct tachyum_edac_dev *tdev;

	tachyum_edac_disable_global_mcr();
	//TODO: disable foreach online CPU current MCR

	/* Unset handler */
	tachyum_set_error_handler(NULL);

	cpuhp_remove_state(CPUHP_AP_IRQ_TACHYUM_MCR_STARTING);

	edac_dev = NULL;
	tdev = platform_get_drvdata(pdev);
	if (tdev->dci) {
		edac_device_del_device(tdev->dci->dev);
		edac_device_free_ctl_info(tdev->dci);
		platform_set_drvdata(pdev, NULL);
		tdev->dci = NULL;
	}
}

static void tachyum_edac_shutdown(struct platform_device *pdev)
{
	tachyum_edac_report_mcr();
	tachyum_edac_disable_global_mcr();
	tachyum_set_error_handler(NULL);
	edac_dev = NULL;
}

static struct platform_driver tachyum_edac_driver = {
	.probe    = tachyum_edac_probe,
	.remove   = tachyum_edac_remove,
	.shutdown = tachyum_edac_shutdown,
	.driver = {
		.name = DRVNAME,
	}
};

static int __init tachyum_edac_init(void)
{
	int result;

	if (IS_ERR(platform_device_register_simple(DRVNAME, 0, NULL, 0)))
		return -ENXIO;

	result = platform_driver_register(&tachyum_edac_driver);
	if (result != 0)
		return result;

	return 0;
}

static void __exit tachyum_edac_exit(void)
{
	platform_driver_unregister(&tachyum_edac_driver);
}

module_init(tachyum_edac_init);
module_exit(tachyum_edac_exit);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Tachyum");
MODULE_DESCRIPTION("EDAC Driver for Prodigy");
