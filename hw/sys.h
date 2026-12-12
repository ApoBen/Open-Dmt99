// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SYS_H
#define SYS_H
#include <stdint.h>
void sys_init(void);      // güç tutma, bekçi, saat, 1 ms sayaç; main'in ilk işi
uint32_t now_ms(void);
void sys_feed(void);      // bekçiyi besler; 4 s beslenmezse cihaz yeniden başlar
void power_off(void);     // dönmez
#endif
