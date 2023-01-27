/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_MACH_RC32434_SPACES_H
#define _ASM_MACH_RC32434_SPACES_H

#if 0
#define	PCI_IOBASE	mips_io_port_base
#define PCI_IOSIZE	SZ_64K
#define IO_SPACE_LIMIT	(PCI_IOSIZE - 1)

#define pci_remap_iospace pci_remap_iospace
#endif

#define PCI_IOBASE	_AC(0xc0000000, UL)
#define PCI_IOSIZE	SZ_64K
#define MAP_BASE	(PCI_IOBASE + PCI_IOSIZE)

#define IO_SPACE_LIMIT  (PCI_IOSIZE - 1)

#include <asm/mach-generic/spaces.h>

#endif /* __ASM_MACH_RC32434_SPACES_H */
