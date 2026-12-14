// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef HW_USB_DISK_H
#define HW_USB_DISK_H
// USB-C şarj/PC bağlantısında W25Q64'teki kayıtlı .BMP ekran görüntülerini
// salt-okunur FAT16 USB bellek (DMT99_SS) olarak dışarı açar.
void usb_disk_start(void);
void usb_disk_stop(void);
void usb_disk_poll(void);
#endif
