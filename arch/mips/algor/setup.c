// SPDX-License-Identifier: GPL-2.0
/*
 * setup.c - boot time setup code
 */

#include <linux/init.h>
#include <linux/export.h>
#include <linux/memblock.h>
#include <linux/irq.h>
#include <linux/irqchip.h>
#include <linux/ioport.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_fdt.h>
#include <linux/logic_pio.h>

#include <asm/bootinfo.h>
#include <asm/reboot.h>
#include <asm/prom.h>
#include <asm/time.h>
#include <asm/irq_cpu.h>
#include <asm/mips-boards/generic.h>
#include <asm/mips-boards/bonito64.h>

#define MALTA_BONITO_PORT_BASE  ((unsigned long)ioremap (0x1fd00000, 0x10000))

/* Bonito64 system controller register base. */
unsigned long _pcictrl_bonito;
unsigned long _pcictrl_bonito_pcicfg;

int pcibios_map_irq(const struct pci_dev *dev, u8 slot, u8 pin)
{
	return 18;
}

int pcibios_plat_dev_init(struct pci_dev *dev)
{
	return 0;
}

void prom_putchar(char c)
{
	while (((*(volatile u8 *)0xbfd003fd) & 0x20) == 0)
		;

	*(volatile u8 *)0xbfd003f8 = c;
}

static void p6064_machine_halt(void)
{
	for (;;)
		continue;
}

static int __init add_legacy_isa_io(struct fwnode_handle *fwnode, resource_size_t hw_start,
				    resource_size_t size)
{
	int ret = 0;
	struct logic_pio_hwaddr *range;
	unsigned long vaddr;

	range = kzalloc(sizeof(*range), GFP_ATOMIC);
	if (!range)
		return -ENOMEM;

	range->fwnode = fwnode;
	range->size = size = round_up(size, PAGE_SIZE);
	range->hw_start = hw_start;
	range->flags = LOGIC_PIO_CPU_MMIO;

	ret = logic_pio_register_range(range);
	if (ret) {
		kfree(range);
		return ret;
	}

	/* Legacy ISA must placed at the start of PCI_IOBASE */
	if (range->io_start != 0) {
		logic_pio_unregister_range(range);
		kfree(range);
		return -EINVAL;
	}

	vaddr = PCI_IOBASE + range->io_start;

	ioremap_page_range(vaddr, vaddr + size, hw_start, pgprot_device(PAGE_KERNEL));

	return 0;
}

static __init void reserve_pio_range(void)
{
	struct device_node *np;

	for_each_node_by_name(np, "isa") {
		struct of_range range;
		struct of_range_parser parser;

		pr_info("ISA Bridge: %pOF\n", np);

		if (of_range_parser_init(&parser, np)) {
			pr_info("Failed to parse resources.\n");
			of_node_put(np);
			break;
		}

		for_each_of_range(&parser, &range) {
			switch (range.flags & IORESOURCE_TYPE_BITS) {
			case IORESOURCE_IO:
				pr_info(" IO 0x%016llx..0x%016llx  ->  0x%016llx\n",
					range.cpu_addr,
					range.cpu_addr + range.size - 1,
					range.bus_addr);
				if (add_legacy_isa_io(&np->fwnode, range.cpu_addr, range.size))
					pr_warn("Failed to reserve legacy IO in Logic PIO\n");
				break;
			case IORESOURCE_MEM:
				pr_info(" MEM 0x%016llx..0x%016llx  ->  0x%016llx\n",
					range.cpu_addr,
					range.cpu_addr + range.size - 1,
					range.bus_addr);
				break;
			}
		}
	}
}




void __init plat_mem_setup(void)
{

	// _machine_restart = p6064_machine_restart;
	_machine_halt = p6064_machine_halt;
	pm_power_off = p6064_machine_halt;

	printk("did %x cmd %x base0 %x base1 %x base2 %x membase %x\n", BONITO_PCIDID, BONITO_PCICMD, BONITO_PCIBASE0, BONITO_PCIBASE1, BONITO_PCIBASE2, BONITO_PCIMEMBASECFG);
	// BONITO_PCIBASE0 = 0;

	printk("oncfg %x gpio %d gpioie %x inten %x, steer %x pol %x isr %x\n", BONITO_BONPONCFG, BONITO_GPIODATA, BONITO_GPIOIE,
		BONITO_INTEN, BONITO_INTSTEER, BONITO_INTPOL, BONITO_INTISR);

	printk("pcimap %x\n", BONITO_PCIMAP);
	BONITO_PCIMAP = (1 << 18) | (6 << 12) | (5 << 6) | (4 << 0);

#if 0
	BONITO_INTENSET = BONITO_GPIO_INR(2) | BONITO_GPIO_INR(3);
	BONITO_INTSTEER = BONITO_GPIO_INR(3);
#else
	BONITO_INTENSET = BONITO_ICU_GPIN(2) | BONITO_ICU_GPIN(1);
	BONITO_INTSTEER = BONITO_ICU_GPIN(1);
	// BONITO_INTENSET = 0x10000000;
#if 0
	BONITO_GPIOIE = BONITO_GPIO_IOW(0) |
			BONITO_GPIO_IOW(1) |
			BONITO_GPIO_IOW(2) |
			BONITO_GPIO_IOW(3);
#endif
#endif
	printk("oncfg %x gpio %d gpioie %x inten %x, steer %x pol %x isr %x\n", BONITO_BONPONCFG, BONITO_GPIODATA, BONITO_GPIOIE,
		BONITO_INTEN, BONITO_INTSTEER, BONITO_INTPOL, BONITO_INTISR);

	// set_io_port_base(MALTA_BONITO_PORT_BASE);
	// set_io_port_base(KSEG1);
	set_io_port_base(PCI_IOBASE);

	BONITO_PCIMEMBASECFG = BONITO_PCIMEMBASECFG &
					~(BONITO_PCIMEMBASECFG_MEMBASE0_CACHED |
					  BONITO_PCIMEMBASECFG_MEMBASE1_CACHED);


#ifdef CONFIG_CPU_LITTLE_ENDIAN
	BONITO_BONGENCFG = BONITO_BONGENCFG &
		~(BONITO_BONGENCFG_MSTRBYTESWAP |
		  BONITO_BONGENCFG_BYTESWAP);
#else
	BONITO_BONGENCFG = BONITO_BONGENCFG |
		BONITO_BONGENCFG_MSTRBYTESWAP |
		BONITO_BONGENCFG_BYTESWAP;
#endif

//	mips_pcibios_init();
}

static unsigned long __init cal_r4koff(void)
{
	mips_hpt_frequency = 400 * 1000 * 1000 / 2;

	return mips_hpt_frequency / HZ;
}



void __init prom_init(void)
{
	void *fdt;

	fdt = get_fdt();

	__dt_setup_arch(fdt);

	_pcictrl_bonito = (unsigned long)ioremap(BONITO_REG_BASE, BONITO_REG_SIZE);
	_pcictrl_bonito_pcicfg = (unsigned long)ioremap(BONITO_PCICFG_BASE, BONITO_PCICFG_SIZE);

	memblock_add(0, 64 * 1024 * 1024);
}

void __init arch_init_irq(void)
{
	struct device_node *intc_node;

	reserve_pio_range();

	intc_node = of_find_compatible_node(NULL, NULL,
					    "mti,cpu-interrupt-controller");
	if (!cpu_has_veic && !intc_node)
		mips_cpu_irq_init();
	of_node_put(intc_node);
	irqchip_init();
}

void __init plat_time_init(void)
{
	unsigned int est_freq;
	unsigned long flags, r4k_offset;

	local_irq_save(flags);

	printk(KERN_INFO "calculating r4koff... ");
	r4k_offset = cal_r4koff();
	printk("%08lx(%d)\n", r4k_offset, (int) r4k_offset);

	est_freq = 2 * r4k_offset * HZ;
	est_freq += 5000;	/* round */
	est_freq -= est_freq % 10000;
	printk(KERN_INFO "CPU frequency %d.%02d MHz\n", est_freq / 1000000,
	       (est_freq % 1000000) * 100 / 1000000);
	local_irq_restore(flags);
}

const char *get_system_type(void)
{
	return "Algorithmics P6064";
}
