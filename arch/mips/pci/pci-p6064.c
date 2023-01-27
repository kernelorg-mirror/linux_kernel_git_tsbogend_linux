// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 1999, 2000, 2004, 2005	 MIPS Technologies, Inc.
 *	All rights reserved.
 *	Authors: Carsten Langgaard <carstenl@mips.com>
 *		 Maciej W. Rozycki <macro@mips.com>
 *
 * Copyright (C) 2004 by Ralf Baechle (ralf@linux-mips.org)
 *
 * MIPS boards specific PCI support.
 */
#include <linux/types.h>
#include <linux/pci.h>
#include <linux/kernel.h>
#include <linux/init.h>

#include <asm/mips-boards/bonito64.h>

static struct resource bonito64_mem_resource = {
	.name	= "Bonito PCI MEM",
	.flags	= IORESOURCE_MEM,
};

static struct resource bonito64_io_resource = {
	.name	= "Bonito PCI I/O",
	.start	= 0x00000000UL,
	.end	= 0x000fffffUL,
	.flags	= IORESOURCE_IO,
};

extern struct pci_ops bonito64_pci_ops;

static struct pci_controller bonito64_controller = {
	.pci_ops	= &bonito64_pci_ops,
	.io_resource	= &bonito64_io_resource,
	.mem_resource	= &bonito64_mem_resource,
	.io_offset	= 0x00000000UL,
};

void __init mips_pcibios_init(void)
{
	struct pci_controller *controller;
	resource_size_t start, end, map, start1, end1, map1, map2, map3, mask;

	/* Set up resource ranges from the controller's registers.  */
	map = BONITO_PCIMAP;
	map1 = (BONITO_PCIMAP & BONITO_PCIMAP_PCIMAP_LO0) >>
	       BONITO_PCIMAP_PCIMAP_LO0_SHIFT;
	map2 = (BONITO_PCIMAP & BONITO_PCIMAP_PCIMAP_LO1) >>
	       BONITO_PCIMAP_PCIMAP_LO1_SHIFT;
	map3 = (BONITO_PCIMAP & BONITO_PCIMAP_PCIMAP_LO2) >>
	       BONITO_PCIMAP_PCIMAP_LO2_SHIFT;
	/* Combine as many adjacent windows as possible.  */
	map = map1;
	start = BONITO_PCILO0_BASE;
	end = 1;
	if (map3 == map2 + 1) {
		map = map2;
		start = BONITO_PCILO1_BASE;
		end++;
	}
	if (map2 == map1 + 1) {
		map = map1;
		start = BONITO_PCILO0_BASE;
		end++;
	}
	bonito64_mem_resource.start = start;
	bonito64_mem_resource.end = start +
				    BONITO_PCIMAP_WINBASE(end) - 1;
	bonito64_controller.mem_offset = start -
					 BONITO_PCIMAP_WINBASE(map);

	controller = &bonito64_controller;

	/* PIIX4 ACPI starts at 0x1000 */
	if (controller->io_resource->start < 0x00001000UL)
		controller->io_resource->start = 0x00001000UL;

	iomem_resource.end &= 0xfffffffffULL;			/* 64 GB */
	ioport_resource.end = controller->io_resource->end;

	controller->io_map_base = mips_io_port_base;

	register_pci_controller(controller);
}
