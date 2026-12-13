// SPDX-License-Identifier: GPL-3.0-or-later
#![no_std]
#![no_main]

extern crate alloc;

use alloc::string::String;
use core::fmt::Write as _;
use embedded_storage::{ReadStorage, Storage};
use esp_bootloader_esp_idf::{
    ota::OtaImageState,
    ota_updater::OtaUpdater,
    partitions::{self, PARTITION_TABLE_MAX_LEN, PartitionType},
};
use esp_hal::{
    clock::CpuClock,
    gpio::{Level, Output, OutputConfig},
    interrupt::software::SoftwareInterruptControl,
    rng::Rng,
    system::software_reset,
    time::{Duration, Instant},
    timer::timg::TimerGroup,
    uart::{Config as UartConfig, Uart},
};
use esp_println::println;
use esp_radio::wifi::{ClientConfig, Config as WifiConfig, ModeConfig, WifiDevice};
use esp_storage::FlashStorage;
use smoltcp::{
    iface::{Config as IfaceConfig, Interface, SocketSet, SocketStorage},
    socket::{dhcpv4, tcp},
    time::Instant as SmolInstant,
    wire::{EthernetAddress, HardwareAddress, IpCidr, Ipv4Address, Ipv4Cidr},
};

unsafe extern "C" {
    fn esp_wifi_set_max_tx_power(power: i8) -> i32;
}

esp_bootloader_esp_idf::esp_app_desc!();

const WIFI_SSID: &str = env!("DMT99_WIFI_SSID");
const WIFI_PASS: &str = env!("DMT99_WIFI_PASS");
const FW_VER: &str = "0.3.3";

// ESP32 spiffs bölümü (0x290000, 1.37 MB) DMT-99 OTA ön-belleği olarak kullanılır.
const DMT_STAGE_OFF: u32 = 0x290000;
const DMT_MAX_SIZE: usize = 227 * 1024;

#[panic_handler]
fn panic(info: &core::panic::PanicInfo) -> ! {
    println!("PANIC: {info}");
    delay_ms(500);
    software_reset();
}

fn delay_ms(ms: u64) {
    let start = Instant::now();
    while start.elapsed() < Duration::from_millis(ms) {}
}

fn smol_now() -> SmolInstant {
    SmolInstant::from_millis(Instant::now().duration_since_epoch().as_millis() as i64)
}

fn find_subslice(haystack: &[u8], needle: &[u8]) -> Option<usize> {
    haystack.windows(needle.len()).position(|w| w == needle)
}

fn parse_content_length(hdr: &[u8]) -> Option<usize> {
    let text = core::str::from_utf8(hdr).ok()?;
    for line in text.split("\r\n") {
        if let Some((k, v)) = line.split_once(':') {
            if k.trim().eq_ignore_ascii_case("content-length") {
                return v.trim().parse::<usize>().ok();
            }
        }
    }
    None
}

fn crc16(data: &[u8]) -> u16 {
    let mut crc: u16 = 0xFFFF;
    for &b in data {
        crc ^= (b as u16) << 8;
        for _ in 0..8 {
            crc = if (crc & 0x8000) != 0 {
                (crc << 1) ^ 0x1021
            } else {
                crc << 1
            };
        }
    }
    crc
}

#[derive(Default, Clone, Copy)]
struct MeterState {
    rx_count: u32,
    st: u8,
    mode: u8,
    unit: u8,
    decimals: u8,
    flags: u8,
    battery: u8,
    value: i32,
}

enum ReqKind {
    None,
    Status,
    Meter,
    EspOta { total: usize, written: usize },
    DmtOta { total: usize, written: usize },
    NotFound,
}

fn run_dmt99_ota<D: esp_hal::DriverMode>(
    uart: &mut Uart<'_, D>,
    flash: &mut FlashStorage<'_>,
    total_size: usize,
) -> Result<(), &'static str> {
    // 0. Eski telemetri baytlarını FIFO'dan boşalt ki taze çerçevenin 3 ms RX penceresini tam yakalayalım
    let mut drain = [0u8; 64];
    while let Ok(n) = uart.read_buffered(&mut drain) {
        if n == 0 {
            break;
        }
    }

    // 1. DMT-99'dan bir sonraki TAZE 16-bayt telemetri çerçevesini bekle (en çok 3 sn)
    let start = Instant::now();
    let mut rx = [0u8; 32];
    let mut len: usize = 0;
    let mut got_sync = false;
    while start.elapsed() < Duration::from_secs(3) {
        let mut b = [0u8; 16];
        if let Ok(n) = uart.read_buffered(&mut b) {
            for &ch in &b[..n] {
                if len == 0 && ch != 0xD9 {
                    continue;
                }
                if len == 1 && ch != 0x54 {
                    len = if ch == 0xD9 { 1 } else { 0 };
                    continue;
                }
                rx[len] = ch;
                len += 1;
                if len == 16 {
                    let want = u16::from_le_bytes([rx[14], rx[15]]);
                    if crc16(&rx[..14]) == want {
                        got_sync = true;
                        break;
                    }
                    len = 0;
                }
            }
        }
        if got_sync {
            break;
        }
    }
    if !got_sync {
        return Err("No telemetry from DMT-99 (is app running?)");
    }

    // 2. Hemen CMD_OTA gönder: [0xD9, 0x0A, size(4B LE), crc16(2B LE)]
    let sz = total_size as u32;
    let mut cmd = [0u8; 8];
    cmd[0] = 0xD9;
    cmd[1] = 0x0A;
    cmd[2..6].copy_from_slice(&sz.to_le_bytes());
    let hc = crc16(&cmd[..6]);
    cmd[6..8].copy_from_slice(&hc.to_le_bytes());
    let _ = uart.write(&cmd);

    // 3. DMT-99'dan 0xAA (READY) bekle (en çok 1 sn)
    let t_rdy = Instant::now();
    let mut ready = false;
    while t_rdy.elapsed() < Duration::from_secs(1) {
        let mut b = [0u8; 8];
        if let Ok(n) = uart.read_buffered(&mut b) {
            if b[..n].contains(&0xAA) {
                ready = true;
                break;
            }
        }
    }
    if !ready {
        return Err("DMT-99 did not ACK OTA start");
    }

    // 4. Sayfa isteklerini ('R', p_lo, p_hi) yanıtla; 0x55 (DONE) gelince bitir
    let t_xfer = Instant::now();
    let mut req_buf = [0u8; 3];
    let mut req_len: usize = 0;
    let mut pg = [0xFFu8; 258];

    while t_xfer.elapsed() < Duration::from_secs(60) {
        let mut b = [0u8; 16];
        if let Ok(n) = uart.read_buffered(&mut b) {
            for &ch in &b[..n] {
                if req_len == 0 {
                    if ch == 0x55 {
                        return Ok(());
                    }
                    if ch == 0x52 {
                        req_buf[0] = ch;
                        req_len = 1;
                    }
                } else {
                    req_buf[req_len] = ch;
                    req_len += 1;
                    if req_len == 3 {
                        req_len = 0;
                        let page = u16::from_le_bytes([req_buf[1], req_buf[2]]) as u32;
                        let off = page * 256;
                        pg[..256].fill(0xFF);
                        let _ = flash.read(DMT_STAGE_OFF + off, &mut pg[..256]);
                        let pc = crc16(&pg[..256]);
                        pg[256] = (pc & 0xFF) as u8;
                        pg[257] = (pc >> 8) as u8;
                        let mut sent = 0;
                        while sent < 258 {
                            if let Ok(w) = uart.write(&pg[sent..]) {
                                sent += w;
                            }
                        }
                    }
                }
            }
        }
    }
    Err("DMT-99 OTA transfer timeout")
}

#[esp_hal::main]
fn main() -> ! {
    let config = esp_hal::Config::default().with_cpu_clock(CpuClock::_80MHz);
    let peripherals = esp_hal::init(config);

    let mut led = Output::new(peripherals.GPIO8, Level::High, OutputConfig::default());

    esp_alloc::heap_allocator!(size: 72 * 1024);

    let mut flash = FlashStorage::new(peripherals.FLASH);
    let mut active_slot = "unknown";
    {
        let mut pt_buf = [0u8; PARTITION_TABLE_MAX_LEN];
        if let Ok(mut ota) = OtaUpdater::new(&mut flash, &mut pt_buf) {
            let _ = ota.set_current_ota_state(OtaImageState::Valid);
            if let Ok(part) = ota.selected_partition() {
                active_slot = match part {
                    esp_bootloader_esp_idf::partitions::AppPartitionSubType::Ota0 => "app0",
                    esp_bootloader_esp_idf::partitions::AppPartitionSubType::Ota1 => "app1",
                    _ => "other",
                };
            }
        }
    }

    println!("open-dmt99-esp32 v{FW_VER} boot (slot={active_slot})");

    // İlk 3 sn GPIO0/GPIO1 serbest & Wi-Fi kapalı: DMT-99 pilde açılış + LCD + ASIC'i güvenle tamamlasın.
    delay_ms(3000);

    // Pin testi (v0.3.1): GPIO1 = TX -> PA13 RX, GPIO0 = RX <- PA14 TX, 57600 baud
    let mut uart = Uart::new(
        peripherals.UART1,
        UartConfig::default().with_baudrate(57_600),
    )
    .expect("uart1")
    .with_tx(peripherals.GPIO1)
    .with_rx(peripherals.GPIO0);

    let timg0 = TimerGroup::new(peripherals.TIMG0);
    let sw_int = SoftwareInterruptControl::new(peripherals.SW_INTERRUPT);
    esp_rtos::start(timg0.timer0, sw_int.software_interrupt0);

    let radio_ctrl = esp_radio::init().expect("esp_radio::init");
    let (mut wifi_ctrl, interfaces) =
        esp_radio::wifi::new(&radio_ctrl, peripherals.WIFI, WifiConfig::default())
            .expect("wifi::new");

    let client_cfg = ModeConfig::Client(
        ClientConfig::default()
            .with_ssid(String::from(WIFI_SSID))
            .with_password(String::from(WIFI_PASS)),
    );
    wifi_ctrl.set_config(&client_cfg).expect("set_config");
    let _ = wifi_ctrl.set_power_saving(esp_radio::wifi::PowerSaveMode::Minimum);
    wifi_ctrl.start().expect("wifi::start");

    unsafe {
        let _ = esp_wifi_set_max_tx_power(34); // 8.5 dBm
    }

    let _ = wifi_ctrl.connect();

    let mut device: WifiDevice<'_> = interfaces.sta;
    let mac = device.mac_address();
    let rng = Rng::new();
    let mut iface_cfg = IfaceConfig::new(HardwareAddress::Ethernet(EthernetAddress(mac)));
    iface_cfg.random_seed = ((rng.random() as u64) << 32) | (rng.random() as u64);

    let mut iface = Interface::new(iface_cfg, &mut device, smol_now());

    let mut socket_storage: [SocketStorage; 3] = Default::default();
    let mut sockets = SocketSet::new(&mut socket_storage[..]);

    let dhcp_handle = sockets.add(dhcpv4::Socket::new());

    let mut tcp_rx_buf = [0u8; 8192];
    let mut tcp_tx_buf = [0u8; 1024];
    let tcp_handle = sockets.add(tcp::Socket::new(
        tcp::SocketBuffer::new(&mut tcp_rx_buf[..]),
        tcp::SocketBuffer::new(&mut tcp_tx_buf[..]),
    ));

    let mut ip_addr = Ipv4Address::UNSPECIFIED;
    let mut last_reconnect = Instant::now();
    let mut last_blink = Instant::now();
    let mut hdr_buf = [0u8; 1024];
    let mut hdr_len: usize = 0;
    let mut req = ReqKind::None;
    let mut ota_sector = [0xFFu8; 4096];
    let mut ota_sec_len: usize = 0;
    let mut ota_flash_off: u32 = 0;
    let mut ota_part_offset: u32 = 0;
    let mut reboot_at: Option<Instant> = None;

    let mut meter = MeterState::default();
    let mut u_rx = [0u8; 16];
    let mut u_len: usize = 0;
    let mut raw_rx: u32 = 0;
    let mut last_b: u8 = 0;

    loop {
        if let Some(t) = reboot_at {
            if Instant::now() >= t {
                delay_ms(50);
                software_reset();
            }
        }

        // DMT-99 telemetri paketlerini sürekli oku
        let mut ub = [0u8; 32];
        if let Ok(n) = uart.read_buffered(&mut ub) {
            raw_rx = raw_rx.wrapping_add(n as u32);
            if n > 0 { last_b = ub[n - 1]; }
            for &ch in &ub[..n] {
                if u_len == 0 && ch != 0xD9 {
                    continue;
                }
                if u_len == 1 && ch != 0x54 {
                    u_len = if ch == 0xD9 { 1 } else { 0 };
                    continue;
                }
                u_rx[u_len] = ch;
                u_len += 1;
                if u_len == 16 {
                    let want = u16::from_le_bytes([u_rx[14], u_rx[15]]);
                    if crc16(&u_rx[..14]) == want {
                        meter.rx_count = meter.rx_count.wrapping_add(1);
                        meter.st = u_rx[2];
                        meter.mode = u_rx[3];
                        meter.unit = u_rx[4];
                        meter.decimals = u_rx[5];
                        meter.flags = u_rx[6];
                        meter.battery = u_rx[7];
                        meter.value = i32::from_le_bytes([u_rx[8], u_rx[9], u_rx[10], u_rx[11]]);
                    }
                    u_len = 0;
                }
            }
        }

        if !matches!(wifi_ctrl.is_connected(), Ok(true)) {
            if last_reconnect.elapsed() >= Duration::from_secs(5) {
                last_reconnect = Instant::now();
                let _ = wifi_ctrl.connect();
            }
        }

        let period = if ip_addr != Ipv4Address::UNSPECIFIED { 2000 } else { 300 };
        if last_blink.elapsed() >= Duration::from_millis(period) {
            last_blink = Instant::now();
            led.set_low();
        } else if last_blink.elapsed() >= Duration::from_millis(30) {
            led.set_high();
        }

        iface.poll(smol_now(), &mut device, &mut sockets);

        if let Some(dhcpv4::Event::Configured(cfg)) =
            sockets.get_mut::<dhcpv4::Socket>(dhcp_handle).poll()
        {
            ip_addr = cfg.address.address();
            iface.update_ip_addrs(|addrs| {
                addrs.clear();
                let _ = addrs.push(IpCidr::Ipv4(Ipv4Cidr::new(
                    cfg.address.address(),
                    cfg.address.prefix_len(),
                )));
            });
            if let Some(router) = cfg.router {
                let _ = iface.routes_mut().add_default_ipv4_route(router);
            }
        }

        let sock = sockets.get_mut::<tcp::Socket>(tcp_handle);
        if !sock.is_open() {
            hdr_len = 0;
            req = ReqKind::None;
            ota_sec_len = 0;
            let _ = sock.listen(80);
        }

        if sock.can_recv() {
            let mut tmp = [0u8; 2048];
            if let Ok(n) = sock.recv_slice(&mut tmp) {
                let mut data = &tmp[..n];

                if matches!(req, ReqKind::None) {
                    let take = data.len().min(hdr_buf.len() - hdr_len);
                    hdr_buf[hdr_len..hdr_len + take].copy_from_slice(&data[..take]);
                    hdr_len += take;

                    if let Some(end) = find_subslice(&hdr_buf[..hdr_len], b"\r\n\r\n") {
                        let body_start = end + 4;
                        let already_in_hdr = hdr_len - body_start;
                        let hdr = &hdr_buf[..end];

                        if hdr.starts_with(b"GET / ") || hdr.starts_with(b"GET /status ") {
                            req = ReqKind::Status;
                        } else if hdr.starts_with(b"GET /meter ") {
                            req = ReqKind::Meter;
                        } else if hdr.starts_with(b"POST /ota/esp32 ") {
                            if let Some(cl) = parse_content_length(hdr) {
                                let mut pt_buf = [0u8; PARTITION_TABLE_MAX_LEN];
                                let next_sub = OtaUpdater::new(&mut flash, &mut pt_buf)
                                    .and_then(|mut ota| ota.next_partition().map(|(_, s)| s))
                                    .ok();
                                if let Some(next_sub) = next_sub {
                                    if let Ok(pt) =
                                        partitions::read_partition_table(&mut flash, &mut pt_buf)
                                    {
                                        if let Ok(Some(entry)) =
                                            pt.find_partition(PartitionType::App(next_sub))
                                        {
                                            ota_part_offset = entry.offset();
                                            let ota_part_size = entry.len();
                                            ota_flash_off = 0;
                                            ota_sec_len = 0;
                                            if cl > 0 && cl <= ota_part_size as usize {
                                                req = ReqKind::EspOta { total: cl, written: 0 };
                                            } else {
                                                req = ReqKind::NotFound;
                                            }
                                        } else {
                                            req = ReqKind::NotFound;
                                        }
                                    } else {
                                        req = ReqKind::NotFound;
                                    }
                                } else {
                                    req = ReqKind::NotFound;
                                }
                            } else {
                                req = ReqKind::NotFound;
                            }
                        } else if hdr.starts_with(b"POST /ota/dmt99 ") {
                            if let Some(cl) = parse_content_length(hdr) {
                                if cl >= 1024 && cl <= DMT_MAX_SIZE {
                                    ota_part_offset = DMT_STAGE_OFF;
                                    ota_flash_off = 0;
                                    ota_sec_len = 0;
                                    req = ReqKind::DmtOta { total: cl, written: 0 };
                                } else {
                                    req = ReqKind::NotFound;
                                }
                            } else {
                                req = ReqKind::NotFound;
                            }
                        } else {
                            req = ReqKind::NotFound;
                        }

                        if matches!(req, ReqKind::EspOta { .. } | ReqKind::DmtOta { .. }) {
                            let tail = &hdr_buf[body_start..body_start + already_in_hdr];
                            let (total, written) = match &mut req {
                                ReqKind::EspOta { total, written }
                                | ReqKind::DmtOta { total, written } => (*total, written),
                                _ => unreachable!(),
                            };
                            let mut chunks = [tail, &data[take..]];
                            for c in &mut chunks {
                                for &b in *c {
                                    if *written < total {
                                        ota_sector[ota_sec_len] = b;
                                        ota_sec_len += 1;
                                        *written += 1;
                                        if ota_sec_len == 4096 {
                                            let _ = flash.write(
                                                ota_part_offset + ota_flash_off,
                                                &ota_sector,
                                            );
                                            ota_flash_off += 4096;
                                            ota_sec_len = 0;
                                        }
                                    }
                                }
                            }
                            data = &[];
                        }
                    }
                }

                if matches!(req, ReqKind::EspOta { .. } | ReqKind::DmtOta { .. }) {
                    let is_dmt = matches!(req, ReqKind::DmtOta { .. });
                    let (total, written) = match &mut req {
                        ReqKind::EspOta { total, written }
                        | ReqKind::DmtOta { total, written } => (*total, written),
                        _ => unreachable!(),
                    };
                    for &b in data {
                        if *written < total {
                            ota_sector[ota_sec_len] = b;
                            ota_sec_len += 1;
                            *written += 1;
                            if ota_sec_len == 4096 {
                                let _ = flash.write(ota_part_offset + ota_flash_off, &ota_sector);
                                ota_flash_off += 4096;
                                ota_sec_len = 0;
                            }
                        }
                    }

                    if *written >= total {
                        if ota_sec_len > 0 {
                            for b in &mut ota_sector[ota_sec_len..] {
                                *b = 0xFF;
                            }
                            let _ = flash.write(ota_part_offset + ota_flash_off, &ota_sector);
                            ota_sec_len = 0;
                        }
                        if is_dmt {
                            match run_dmt99_ota(&mut uart, &mut flash, total) {
                                Ok(()) => {
                                    let _ = sock.send_slice(
                                        b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nDMT99 OTA OK, rebooting\n",
                                    );
                                }
                                Err(msg) => {
                                    let mut r = String::new();
                                    let _ = write!(
                                        r,
                                        "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nDMT99 OTA ERR: {msg}\n"
                                    );
                                    let _ = sock.send_slice(r.as_bytes());
                                }
                            }
                        } else {
                            let mut pt_buf = [0u8; PARTITION_TABLE_MAX_LEN];
                            let ok = OtaUpdater::new(&mut flash, &mut pt_buf)
                                .and_then(|mut ota| ota.activate_next_partition())
                                .is_ok();
                            if ok {
                                let _ = sock.send_slice(
                                    b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nOTA OK, rebooting\n",
                                );
                                reboot_at = Some(Instant::now() + Duration::from_millis(300));
                            } else {
                                let _ = sock.send_slice(
                                    b"HTTP/1.1 500 Internal Server Error\r\nConnection: close\r\n\r\nOTA activate failed\n",
                                );
                            }
                        }
                        sock.close();
                        req = ReqKind::None;
                    }
                }
            }
        }

        if sock.can_send() {
            match req {
                ReqKind::Status => {
                    let mut resp = String::new();
                    let up = Instant::now().duration_since_epoch().as_secs();
                    let _ = write!(
                        resp,
                        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"device\":\"open-dmt99-esp32\",\"ver\":\"{FW_VER}\",\"slot\":\"{active_slot}\",\"ip\":\"{}.{}.{}.{}\",\"uptime_s\":{up},\"dmt_rx\":{},\"raw_rx\":{},\"last_b\":{last_b}}}\n",
                        ip_addr.octets()[0],
                        ip_addr.octets()[1],
                        ip_addr.octets()[2],
                        ip_addr.octets()[3],
                        meter.rx_count,
                        raw_rx,
                    );
                    let _ = sock.send_slice(resp.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::Meter => {
                    let mut resp = String::new();
                    let _ = write!(
                        resp,
                        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"rx_count\":{},\"st\":{},\"mode\":{},\"unit\":{},\"decimals\":{},\"value\":{},\"flags\":{},\"battery\":{}}}\n",
                        meter.rx_count,
                        meter.st,
                        meter.mode,
                        meter.unit,
                        meter.decimals,
                        meter.value,
                        meter.flags,
                        meter.battery,
                    );
                    let _ = sock.send_slice(resp.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::NotFound => {
                    let _ = sock.send_slice(
                        b"HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\nNot Found\n",
                    );
                    sock.close();
                    req = ReqKind::None;
                }
                _ => {}
            }
        }

        if sock.state() == tcp::State::CloseWait {
            sock.close();
        }
    }
}
