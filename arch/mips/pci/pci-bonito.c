// SPDX-License-Identifier: GPL-2.0

#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/pci.h>
#include <linux/platform_device.h>

#include <asm/mips-boards/bonito64.h>

struct pci_reg {
	u32 pcic;
	u32 pcis;
	u32 pcism;
	u32 pcitc;
};

#define PCI_ACCESS_READ  0
#define PCI_ACCESS_WRITE 1

#define CFG_SPACE_REG(offset) (void *)CKSEG1ADDR(_pcictrl_bonito_pcicfg + (offset))
#define ID_SEL_BEGIN 10
#define MAX_DEV_NUM (31 - ID_SEL_BEGIN)

static int bonito_pci_cfg(struct pci_bus *bus, int access,
                                      unsigned int devfn, int where,
                                      u32 *data)
{
	int dev = PCI_SLOT(devfn);
	int func = PCI_FUNC(devfn);
	int reg = where & ~3;
	u32 addr, type, dummy;
	void *addrp;

	if (bus->number == 0) {
		/* Type 0 configuration for onboard PCI bus */
		if (dev > MAX_DEV_NUM)
			return -1;

		addr = BIT(dev + ID_SEL_BEGIN) | (func << 8) | reg;
		type = 0;
	} else {
		/* Type 1 configuration for offboard PCI bus */
		addr = (bus->number << 16) | (dev << 11) | (func << 8) | reg;
		type = 0x10000;
	}

	/* Clear aborts */
	BONITO_PCICMD |= BONITO_PCICMD_MABORT_CLR | BONITO_PCICMD_MTABORT_CLR;
	BONITO_PCIMAP_CFG = (addr >> 16) | type;

	/* Flush Bonito register block */
	dummy = BONITO_PCIMAP_CFG;
	mmiowb();

	addrp = CFG_SPACE_REG(addr & 0xffff);
	if (access == PCI_ACCESS_WRITE) {
			writel(cpu_to_le32(*data), addrp);
			/* Wait till done */
			while (BONITO_PCIMSTAT & 0xF)
				;
	} else {
		*data = le32_to_cpu(readl(addrp));
	}

	/* Detect Master/Target abort */
	if (BONITO_PCICMD & (BONITO_PCICMD_MABORT_CLR |
			    BONITO_PCICMD_MTABORT_CLR)) {
		/* Clear bits */
		BONITO_PCICMD |= (BONITO_PCICMD_MABORT_CLR |
				  BONITO_PCICMD_MTABORT_CLR);
			return -1;
	}
	return 0;
}

static int bonito_pci_config_read(struct pci_bus *bus, unsigned int devfn,
				  int where, int size, u32 *val)
{
	u32 cfgd;

	if (bonito_pci_cfg(bus, PCI_ACCESS_READ, devfn, where, &cfgd) < 0)
		return PCIBIOS_DEVICE_NOT_FOUND;

	switch (size) {
	case 1:
		*val = (cfgd >> ((where & 3) << 3)) & 0xff;
		break;
	case 2:
		*val = (cfgd >> ((where & 3) << 3)) & 0xffff;
		break;
	default:
		*val = cfgd;
		break;
	}
	return PCIBIOS_SUCCESSFUL;
}

static int bonito_pci_config_write(struct pci_bus *bus, unsigned int devfn,
			       int where, int size, u32 val)
{
	u32 cfgd;

	switch (size) {
	case 1:
		if (bonito_pci_cfg(bus, PCI_ACCESS_READ, devfn, where, &cfgd) < 0)
			return PCIBIOS_DEVICE_NOT_FOUND;
		cfgd = (cfgd & ~(0xff << ((where & 3) << 3))) |
			(val << ((where & 3) << 3));
		break;
	case 2:
		if (bonito_pci_cfg(bus, PCI_ACCESS_READ, devfn, where, &cfgd) < 0)
			return PCIBIOS_DEVICE_NOT_FOUND;
		cfgd = (cfgd & ~(0xffff << ((where & 3) << 3))) |
			(val << ((where & 3) << 3));
		break;
	default:
		cfgd = val;
		break;
	}
	bonito_pci_cfg(bus, PCI_ACCESS_WRITE, devfn, where, &cfgd);

	return PCIBIOS_SUCCESSFUL;
}

struct pci_ops bonito_pci_ops = {
	.read = bonito_pci_config_read,
	.write = bonito_pci_config_write,
};

static int bonito_pci_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct resource_entry *entry;
	struct pci_host_bridge *host;
	struct pci_reg *regs;
	int i;

	regs = devm_platform_ioremap_resource(pdev, 0);
#if 0
	if (IS_ERR(regs))
		return PTR_ERR(regs);
#endif


	host = devm_pci_alloc_host_bridge(dev, 0);
	if (!host)
		return -ENOMEM;

	host->ops = &bonito_pci_ops;
	host->sysdata = regs;

	i = 0;
	resource_list_for_each_entry(entry, &host->windows) {
		struct resource *res = entry->res;
		u32 size;

		switch(resource_type(res)) {
		case IORESOURCE_MEM:
			break;
		case IORESOURCE_IO:
			break;
		default:
			continue;
		}
		size = ilog2(resource_size(res));
		if (size < 8)
			continue; /* too small */
	}

	i = 0;
	resource_list_for_each_entry(entry, &host->dma_ranges) {

	}
	return pci_host_probe(host);
}

static const struct of_device_id bonito_pci_of_match[] = {
	{
		.compatible = "algor,bonito-pci"
	},
	{}
};

static struct platform_driver bonito_pci_driver = {
	.probe = bonito_pci_probe,
	.driver = {
		.name = "bonito",
		.of_match_table = of_match_ptr(bonito_pci_of_match),
	},
};
builtin_platform_driver(bonito_pci_driver);

#include <asm/mips-boards/piix4.h>

static void piix_fixup(struct pci_dev *pdev)
{
	u8 reg_val;
	u16 master_data;
	u32 val;

	pci_read_config_byte(pdev, PIIX4_FUNC1_IDETIM_PRIMARY_HI,
			&reg_val);
	pci_write_config_byte(pdev, PIIX4_FUNC1_IDETIM_PRIMARY_HI,
			reg_val|PIIX4_FUNC1_IDETIM_PRIMARY_HI_IDE_DECODE_EN);
	pci_read_config_byte(pdev, PIIX4_FUNC1_IDETIM_SECONDARY_HI,
			&reg_val);
	pci_write_config_byte(pdev, PIIX4_FUNC1_IDETIM_SECONDARY_HI,
			reg_val|PIIX4_FUNC1_IDETIM_SECONDARY_HI_IDE_DECODE_EN);
}

DECLARE_PCI_FIXUP_HEADER(PCI_VENDOR_ID_INTEL, PCI_DEVICE_ID_INTEL_82371AB,
	piix_fixup);
