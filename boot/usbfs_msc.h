// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BOOT_USBFS_MSC_H
#define BOOT_USBFS_MSC_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool usb_mounted;
    bool writing;
    bool done;
    uint32_t bytes_written;
    uint32_t total_bytes;
} boot_usb_state_t;

void boot_usb_init(void);
void boot_usb_poll(uint32_t now_ms);
boot_usb_state_t boot_usb_state(void);

#endif
