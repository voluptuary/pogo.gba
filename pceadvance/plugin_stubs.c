/* SPDX-License-Identifier: GPL-2.0-or-later */
/* PCEAdvance PogoShell plugin: stubs for the multiboot-client
 * objects (mbclient.c) that the plugin build does not include.
 * ui.c's multiboot menu item reports a link error, as it would with
 * no cable attached. Modified in this repository; see Git history. */
#include "gba.h"

romheader mb_header;
u32 max_multiboot_size;

int SendMBImageToClient(void)
{
    return 2; /* link error (ui.c: "Link error. (Check cable?)") */
}
