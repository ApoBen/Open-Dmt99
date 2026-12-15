// SPDX-License-Identifier: GPL-3.0-or-later
#![no_std]
#![no_main]

extern crate alloc;

mod ble;
mod rvswd;

use alloc::string::String;
use core::fmt::Write as _;
use embassy_executor::Spawner;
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
    tsens::TemperatureSensor,
    uart::{Config as UartConfig, Uart},
};
use esp_println::println;
use esp_radio::{
    ble::controller::BleConnector,
    wifi::{ClientConfig, Config as WifiConfig, ModeConfig, WifiDevice},
};
use esp_storage::FlashStorage;
use smoltcp::{
    iface::{Config as IfaceConfig, Interface, SocketSet, SocketStorage},
    socket::{dhcpv4, tcp},
    time::Instant as SmolInstant,
    wire::{EthernetAddress, HardwareAddress, IpCidr, Ipv4Address, Ipv4Cidr},
};
use static_cell::StaticCell;

unsafe extern "C" {
    fn esp_wifi_set_max_tx_power(power: i8) -> i32;
}

esp_bootloader_esp_idf::esp_app_desc!();

const WIFI_SSID: &str = env!("DMT99_WIFI_SSID");
const WIFI_PASS: &str = env!("DMT99_WIFI_PASS");
const FW_VER: &str = "0.7.5";
const WIFI_CFG_OFF: u32 = 0x009000; // NVS partition sector for BLE-provisioned Wi-Fi credentials

fn load_wifi_cfg(flash: &mut FlashStorage<'_>) -> (String, String) {
    let mut b = [0u8; 104];
    if flash.read(WIFI_CFG_OFF, &mut b).is_ok()
        && b[0] == 0xD9
        && b[1] == 0x90
        && b[2] == 0x57
        && b[3] == 0x46
    {
        let sl = (b[4] as usize).min(32);
        let pl = (b[5] as usize).min(64);
        let want = u16::from_le_bytes([b[102], b[103]]);
        if crc16(&b[..102]) == want && sl > 0 {
            if let (Ok(s), Ok(p)) = (
                core::str::from_utf8(&b[6..6 + sl]),
                core::str::from_utf8(&b[38..38 + pl]),
            ) {
                return (String::from(s), String::from(p));
            }
        }
    }
    (String::from(WIFI_SSID), String::from(WIFI_PASS))
}

fn save_wifi_cfg(flash: &mut FlashStorage<'_>, ssid: &str, pass: &str) {
    let mut sec = [0xFFu8; 4096];
    let sb = ssid.as_bytes();
    let pb = pass.as_bytes();
    let sl = sb.len().min(32);
    let pl = pb.len().min(64);
    sec[0] = 0xD9;
    sec[1] = 0x90;
    sec[2] = 0x57;
    sec[3] = 0x46;
    sec[4] = sl as u8;
    sec[5] = pl as u8;
    sec[6..38].fill(0);
    sec[38..102].fill(0);
    sec[6..6 + sl].copy_from_slice(&sb[..sl]);
    sec[38..38 + pl].copy_from_slice(&pb[..pl]);
    let c = crc16(&sec[..102]);
    sec[102..104].copy_from_slice(&c.to_le_bytes());
    let _ = flash.write(WIFI_CFG_OFF, &sec);
}

fn parse_u8_param(hdr: &[u8], key: &[u8]) -> Option<u8> {
    let pos = find_subslice(hdr, key)? + key.len();
    let mut v: u32 = 0;
    let mut any = false;
    for &b in &hdr[pos..] {
        if b.is_ascii_digit() {
            v = v * 10 + (b - b'0') as u32;
            any = true;
        } else {
            break;
        }
    }
    if any && v <= 255 { Some(v as u8) } else { None }
}

const INDEX_HTML: &str = r#"<!doctype html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Open-DMT99</title><style>
body{margin:0;background:#0d1117;color:#e6edf3;font:16px/1.4 system-ui,sans-serif;display:flex;min-height:100vh;align-items:center;justify-content:center}
.c{width:min(440px,92vw);background:#161b22;border:1px solid #30363d;border-radius:16px;padding:24px;box-shadow:0 12px 32px #0008}
.top{display:flex;justify-content:space-between;align-items:center;color:#8b949e;font-size:14px}
.mode{color:#58a6ff;font-weight:700;font-size:18px}
.val{font:700 64px/1.1 ui-monospace,monospace;text-align:right;margin:24px 0 6px;letter-spacing:-2px}
.unit{font:700 28px/1 ui-monospace,monospace;color:#58a6ff;text-align:right;min-height:32px}
.hv{color:#f85149!important}
.tags{display:flex;gap:8px;flex-wrap:wrap;margin-top:16px;min-height:26px}
.tag{padding:2px 10px;border-radius:99px;font-size:12px;font-weight:700;background:#21262d;color:#c9d1d9}
.t-warn{background:#f85149;color:#0d1117}.t-acc{background:#58a6ff;color:#0d1117}
.btn{margin-top:14px;width:100%;padding:10px;border:1px solid #30363d;border-radius:10px;background:#21262d;color:#e6edf3;font-weight:700;cursor:pointer}
.btn:hover{background:#30363d}
#ss{display:none;width:100%;margin-top:12px;border-radius:8px;border:1px solid #30363d}
.ft{margin-top:18px;padding-top:12px;border-top:1px solid #21262d;display:flex;justify-content:space-between;font-size:12px;color:#8b949e}
</style></head><body><div class="c">
<div class="top"><span id="m" class="mode">Bağlanıyor...</span><span id="b">--%</span></div>
<div id="v" class="val">----</div><div id="u" class="unit"></div>
<div id="t" class="tags"></div>
<button class="btn" onclick="takeSS()">Ekran Görüntüsü Al (SS)</button>
<img id="ss" alt="DMT-99 Ekran">
<div class="ft"><span>Open-DMT99 Wi-Fi</span><span id="rx">rx: 0</span></div>
</div><script>
const M=["Otomatik","DC Gerilim","AC Gerilim","DC Akım","AC Akım","Direnç","Süreklilik","Diyot","Kapasite","Frekans","Doluluk","Sıcaklık","NCV","Canlı Uç"];
const U=["","V","mV","A","mA","µA","Ω","kΩ","MΩ","nF","µF","mF","Hz","kHz","MHz","%","°C","°F"];
let busy=false;
function fmt(v,d){let s=Math.abs(v).toString().padStart(d+1,'0');if(d>0)s=s.slice(0,-d)+'.'+s.slice(-d);return(v<0?'-':'')+s}
function takeSS(){busy=true;let img=document.getElementById('ss');img.onload=img.onerror=()=>{busy=false};img.style.display='block';img.src='/screenshot.bmp?t='+Date.now();}
async function poll(){if(busy)return;try{let r=await fetch('/meter'),j=await r.json();
document.getElementById('m').textContent=M[j.mode]||'Mod '+j.mode;
document.getElementById('b').textContent='Pil %'+j.battery;
document.getElementById('rx').textContent='rx: '+j.rx_count;
let ve=document.getElementById('v'),ue=document.getElementById('u');
if(j.st===1){ve.textContent=fmt(j.value,j.decimals);ue.textContent=U[j.unit]||''}
else if(j.st===2){ve.textContent='OL';ue.textContent=U[j.unit]||''}
else{ve.textContent='----';ue.textContent=''}
let hv=(j.flags&4)!=0,sh=(j.flags&8)!=0;
ve.className='val'+(hv||sh?' hv':'');ue.className='unit'+(hv?' hv':'');
let tg=[];if(j.flags&1)tg.push('<span class="tag">HOLD</span>');
if(j.flags&2)tg.push('<span class="tag t-acc">REL</span>');
if(hv)tg.push('<span class="tag t-warn">HV!</span>');
if(sh)tg.push('<span class="tag t-warn">KISA DEVRE</span>');
document.getElementById('t').innerHTML=tg.join('');
}catch(e){}}
setInterval(poll,300);poll();
</script></body></html>"#;

// ESP32 spiffs bölümü: 0x290000..0x2CFFFF DMT-99 OTA, 0x2D0000..0x2FFFFF ekran görüntüsü BMP
const DMT_STAGE_OFF: u32 = 0x290000;
const DMT_MAX_SIZE: usize = 227 * 1024;
const SS_STAGE_OFF: u32 = 0x2D0000;
const SS_BMP_HDR_LEN: usize = 70;
const SS_BMP_TOTAL: usize = SS_BMP_HDR_LEN + 320 * 240 * 2; // 153,670 bayt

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
    radio_cfg: u8, // bit0: wifi_en, bit1: ble_en (0 = legacy default -> both on)
    cfg1: u8,
    cfg2: u8,
    cfg3: u8, // bit0-1: tema üst bitleri, bit2-4: Oto-Tut süresi (sn)
}

enum ReqKind {
    None,
    Index,
    Status,
    Meter,
    Screenshot { sent: usize, hdr_sent: bool },
    ScreenshotRle { buf: alloc::vec::Vec<u8>, sent: usize, hdr_sent: bool },
    EspOta { total: usize, written: usize },
    DmtOta { total: usize, written: usize },
    RvswdProbe,
    RvswdFlash { total: usize, written: usize, addr: u32 },
    CtrlOk,
    NotFound,
}

fn capture_dmt99_rle<D: esp_hal::DriverMode>(
    uart: &mut Uart<'_, D>,
) -> Result<alloc::vec::Vec<u8>, &'static str> {
    let mut cmd = [0u8; 8];
    cmd[0] = 0xD9;
    cmd[1] = 0x53; // CMD_SS
    let hc = crc16(&cmd[..6]);
    cmd[6..8].copy_from_slice(&hc.to_le_bytes());

    let mut acked = false;
    for _ in 0..5 {
        let mut drain = [0u8; 64];
        while let Ok(n) = uart.read_buffered(&mut drain) {
            if n == 0 {
                break;
            }
        }
        let start = Instant::now();
        let mut rx = [0u8; 16];
        let mut len: usize = 0;
        let mut got_sync = false;
        while start.elapsed() < Duration::from_secs(2) {
            let mut b = [0u8; 16];
            if let Ok(n) = uart.read_buffered(&mut b) {
                for &ch in &b[..n] {
                    if len == 0 && ch != 0xD9 { continue; }
                    if len == 1 && ch != 0x54 { len = if ch == 0xD9 { 1 } else { 0 }; continue; }
                    rx[len] = ch;
                    len += 1;
                    if len == 16 {
                        if crc16(&rx[..14]) == u16::from_le_bytes([rx[14], rx[15]]) {
                            got_sync = true;
                            break;
                        }
                        len = 0;
                    }
                }
            }
            if got_sync { break; }
        }
        if !got_sync { return Err("No telemetry"); }

        let _ = uart.write(&cmd);
        let _ = uart.flush();

        let t_rdy = Instant::now();
        let mut prev = 0u8;
        while t_rdy.elapsed() < Duration::from_millis(80) {
            let mut b = [0u8; 16];
            if let Ok(n) = uart.read_buffered(&mut b) {
                for &ch in &b[..n] {
                    if prev == 0xAA && ch == 0x53 {
                        acked = true;
                        break;
                    }
                    prev = ch;
                }
            }
            if acked { break; }
        }
        if acked { break; }
    }
    if !acked { return Err("DMT-99 did not ACK screenshot"); }

    let mut rle_buf = alloc::vec::Vec::with_capacity(24 * 1024);
    let t_cap = Instant::now();
    let mut done = false;
    while !done && t_cap.elapsed() < Duration::from_secs(10) {
        let mut b = [0u8; 64];
        if let Ok(n) = uart.read_buffered(&mut b) {
            for &ch in &b[..n] {
                if rle_buf.len() % 3 == 0 && ch == 0 {
                    done = true;
                    break;
                }
                if rle_buf.len() < 48 * 1024 {
                    rle_buf.push(ch);
                }
            }
        }
    }
    Ok(rle_buf)
}

fn capture_dmt99_screenshot<D: esp_hal::DriverMode>(
    uart: &mut Uart<'_, D>,
    flash: &mut FlashStorage<'_>,
) -> Result<(), &'static str> {
    let rle_buf = capture_dmt99_rle(uart)?;

    // 70-bayt 16-bit RGB565 BMP başlığı (320x240, top-down height = -240, BI_BITFIELDS)
    let mut hdr = [0u8; SS_BMP_HDR_LEN];
    hdr[0] = b'B'; hdr[1] = b'M';
    hdr[2..6].copy_from_slice(&(SS_BMP_TOTAL as u32).to_le_bytes());
    hdr[10..14].copy_from_slice(&(SS_BMP_HDR_LEN as u32).to_le_bytes());
    hdr[14..18].copy_from_slice(&56u32.to_le_bytes()); // BITMAPV3INFOHEADER (40 + 16 masks)
    hdr[18..22].copy_from_slice(&320i32.to_le_bytes());
    hdr[22..26].copy_from_slice(&(-240i32).to_le_bytes()); // top-down
    hdr[26..28].copy_from_slice(&1u16.to_le_bytes());
    hdr[28..30].copy_from_slice(&16u16.to_le_bytes()); // 16-bit RGB565
    hdr[30..34].copy_from_slice(&3u32.to_le_bytes());  // BI_BITFIELDS
    hdr[34..38].copy_from_slice(&(320u32 * 240u32 * 2u32).to_le_bytes());
    hdr[54..58].copy_from_slice(&0x0000F800u32.to_le_bytes()); // R mask
    hdr[58..62].copy_from_slice(&0x000007E0u32.to_le_bytes()); // G mask
    hdr[62..66].copy_from_slice(&0x0000001Fu32.to_le_bytes()); // B mask

    let mut sec = [0u8; 4096];
    sec[..SS_BMP_HDR_LEN].copy_from_slice(&hdr);
    let mut sec_len: usize = SS_BMP_HDR_LEN;
    let mut flash_off: u32 = 0;
    let mut pixels: usize = 0;

    for chunk in rle_buf.chunks_exact(3) {
        let cnt = chunk[0] as usize;
        let lo = chunk[1];
        let hi = chunk[2];
        for _ in 0..cnt {
            if pixels >= 320 * 240 { break; }
            sec[sec_len] = lo;
            sec_len += 1;
            if sec_len == 4096 {
                let _ = flash.write(SS_STAGE_OFF + flash_off, &sec);
                flash_off += 4096;
                sec_len = 0;
            }
            sec[sec_len] = hi;
            sec_len += 1;
            if sec_len == 4096 {
                let _ = flash.write(SS_STAGE_OFF + flash_off, &sec);
                flash_off += 4096;
                sec_len = 0;
            }
            pixels += 1;
        }
    }
    if sec_len > 0 {
        let _ = flash.write(SS_STAGE_OFF + flash_off, &sec);
    }
    if pixels < 320 * 240 {
        return Err("Screenshot incomplete");
    }
    Ok(())
}

fn run_dmt99_ota<D: esp_hal::DriverMode>(
    uart: &mut Uart<'_, D>,
    flash: &mut FlashStorage<'_>,
    total_size: usize,
) -> Result<(), &'static str> {
    let sz = total_size as u32;
    let mut cmd = [0u8; 8];
    cmd[0] = 0xD9;
    cmd[1] = 0x0A;
    cmd[2..6].copy_from_slice(&sz.to_le_bytes());
    let hc = crc16(&cmd[..6]);
    cmd[6..8].copy_from_slice(&hc.to_le_bytes());

    // 5 denemeye kadar taze telemetri penceresini yakalayıp CMD_OTA gönder;
    // eğer DMT-99 zaten ota_run_ram() içindeyse (0x52 'R' gönderiyorsa) doğrudan sayfa aktarımına geç!
    let mut synced_page0 = false;
    let mut already_in_ota = false;
    for _attempt in 0..5 {
        let mut drain = [0u8; 64];
        while let Ok(n) = uart.read_buffered(&mut drain) {
            if n == 0 {
                break;
            }
        }

        let start = Instant::now();
        let mut rx = [0u8; 16];
        let mut len: usize = 0;
        let mut got_sync = false;
        let mut r_hits: u8 = 0;
        while start.elapsed() < Duration::from_secs(2) {
            let mut b = [0u8; 16];
            if let Ok(n) = uart.read_buffered(&mut b) {
                for &ch in &b[..n] {
                    if ch == 0x52 && len == 0 {
                        r_hits += 1;
                        if r_hits >= 2 {
                            already_in_ota = true;
                            break;
                        }
                    }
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
            if got_sync || already_in_ota {
                break;
            }
        }
        if already_in_ota {
            break;
        }
        if !got_sync {
            return Err("No telemetry from DMT-99");
        }

        let _ = uart.write(&cmd);
        let _ = uart.flush();

        // 80 ms içinde [0xAA, 0x52, 0x00, 0x00] bekle
        let t_rdy = Instant::now();
        let mut ack = [0u8; 4];
        let mut alen: usize = 0;
        while t_rdy.elapsed() < Duration::from_millis(80) {
            let mut b = [0u8; 16];
            if let Ok(n) = uart.read_buffered(&mut b) {
                for &ch in &b[..n] {
                    let want = [0xAA, 0x52, 0x00, 0x00][alen];
                    if ch == want {
                        ack[alen] = ch;
                        alen += 1;
                        if alen == 4 {
                            synced_page0 = true;
                            break;
                        }
                    } else {
                        alen = if ch == 0xAA { 1 } else { 0 };
                    }
                }
            }
            if synced_page0 {
                break;
            }
        }
        if synced_page0 {
            break;
        }
    }
    if !synced_page0 && !already_in_ota {
        return Err("DMT-99 did not ACK OTA start after 5 tries");
    }

    // Sayfa gönderici
    let mut pg = [0xFFu8; 258];
    let send_page = |uart: &mut Uart<'_, D>, flash: &mut FlashStorage<'_>, page: u32, pg: &mut [u8; 258]| {
        let off = page * 256;
        pg[..256].fill(0xFF);
        let _ = flash.read(DMT_STAGE_OFF + off, &mut pg[..256]);
        let pc = crc16(&pg[..256]);
        pg[256] = (pc & 0xFF) as u8;
        pg[257] = (pc >> 8) as u8;
        for &b in pg.iter() {
            let _ = uart.write(&[b]);
            let t0 = Instant::now();
            while t0.elapsed() < Duration::from_micros(240) {} // 13.8 bit süresi @ 57600 (güvenli ekstra stop bit)
        }
    };
    if synced_page0 {
        send_page(uart, flash, 0, &mut pg);
    }

    let t_xfer = Instant::now();
    let mut req_buf = [0u8; 3];
    let mut req_len: usize = 0;
    while t_xfer.elapsed() < Duration::from_secs(120) {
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
                        send_page(uart, flash, page, &mut pg);
                    }
                }
            }
        }
    }
    Err("DMT-99 OTA transfer timeout")
}

#[esp_rtos::main]
async fn main(spawner: Spawner) {
    let config = esp_hal::Config::default().with_cpu_clock(CpuClock::_80MHz);
    let peripherals = esp_hal::init(config);

    let mut led = Output::new(peripherals.GPIO8, Level::High, OutputConfig::default());
    let tsens = TemperatureSensor::new(peripherals.TSENS, Default::default()).ok();

    esp_alloc::heap_allocator!(#[esp_hal::ram(reclaimed)] size: 64 * 1024);
    esp_alloc::heap_allocator!(size: 64 * 1024);

    let mut flash = FlashStorage::new(peripherals.FLASH);
    let mut active_slot = "unknown";
    let mut ota_validated = false;
    {
        let mut pt_buf = [0u8; PARTITION_TABLE_MAX_LEN];
        if let Ok(mut ota) = OtaUpdater::new(&mut flash, &mut pt_buf) {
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

    // 8N1 (RX 8N1 uyumlu; TX send_page içinde bayt-bayt flush ile ekstra stop-bit nefes payı bırakır)
    let mut uart = Uart::new(
        peripherals.UART1,
        UartConfig::default().with_baudrate(57_600),
    )
    .expect("uart1")
    .with_tx(peripherals.GPIO0)
    .with_rx(peripherals.GPIO1);

    let timg0 = TimerGroup::new(peripherals.TIMG0);
    let sw_int = SoftwareInterruptControl::new(peripherals.SW_INTERRUPT);
    esp_rtos::start(timg0.timer0, sw_int.software_interrupt0);

    static RADIO_CTRL: StaticCell<esp_radio::Controller<'static>> = StaticCell::new();
    let radio_ctrl = RADIO_CTRL.init(esp_radio::init().expect("esp_radio::init"));
    let (mut wifi_ctrl, interfaces) =
        esp_radio::wifi::new(radio_ctrl, peripherals.WIFI, WifiConfig::default())
            .expect("wifi::new");

    let (mut cur_ssid, mut cur_pass) = load_wifi_cfg(&mut flash);
    let mut wifi_configured = !cur_ssid.is_empty();
    let mut wifi_active = wifi_configured;
    if wifi_configured {
        let client_cfg = ModeConfig::Client(
            ClientConfig::default()
                .with_ssid(cur_ssid.clone())
                .with_password(cur_pass.clone()),
        );
        let _ = wifi_ctrl.set_config(&client_cfg);
        let _ = wifi_ctrl.set_power_saving(esp_radio::wifi::PowerSaveMode::Maximum);
        let _ = wifi_ctrl.start();
        unsafe {
            let _ = esp_wifi_set_max_tx_power(34); // 8.5 dBm
        }
        let _ = wifi_ctrl.connect();
    }

    let mut device: WifiDevice<'_> = interfaces.sta;
    let mac = device.mac_address();

    // BLE GATT (Open-DMT99) eşzamanlı başlat
    match BleConnector::new(radio_ctrl, peripherals.BT, Default::default()) {
        Ok(ble_conn) => {
            println!("BLE connector OK, spawning Open-DMT99 GATT");
            let _ = spawner.spawn(ble::ble_task(ble_conn, mac));
        }
        Err(e) => println!("BLE connector ERR: {:?}", e),
    }
    let rng = Rng::new();
    let mut iface_cfg = IfaceConfig::new(HardwareAddress::Ethernet(EthernetAddress(mac)));
    iface_cfg.random_seed = ((rng.random() as u64) << 32) | (rng.random() as u64);

    let mut iface = Interface::new(iface_cfg, &mut device, smol_now());

    let mut socket_storage: [SocketStorage; 3] = Default::default();
    let mut sockets = SocketSet::new(&mut socket_storage[..]);

    let dhcp_handle = sockets.add(dhcpv4::Socket::new());

    let mut tcp_rx_buf = [0u8; 8192];
    let mut tcp_tx_buf = [0u8; 4096];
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
    let mut raw_ring = [0u8; 12];
    let mut raw_pos: usize = 0;
    let mut pending_ctrl: Option<(u8, u8, u8)> = None;
    let mut latest_pad: u8 = 0;
    let mut last_pad_req: Option<Instant> = None;

    loop {
        if let Some(t) = reboot_at {
            if Instant::now() >= t {
                delay_ms(50);
                software_reset();
            }
        }

        // BLE Write karakteristiğinden gelen komutları (0x01: Kontrol, 0x02: Wi-Fi, 0x03: Gamepad) işle
        if let Some((cbuf, clen)) = ble::take_ble_command() {
            if clen >= 2 && cbuf[0] == 0x03 {
                latest_pad = cbuf[1];
            } else if clen >= 3 && cbuf[0] == 0x01 {
                pending_ctrl = Some((cbuf[1], cbuf[2], 6));
            } else if clen >= 3 && cbuf[0] == 0x02 {
                let sl = (cbuf[1] as usize).min(32);
                if clen >= 3 + sl {
                    let pl = (cbuf[2 + sl] as usize).min(64);
                    if clen >= 3 + sl + pl {
                        if let (Ok(ns), Ok(np)) = (
                            core::str::from_utf8(&cbuf[2..2 + sl]),
                            core::str::from_utf8(&cbuf[3 + sl..3 + sl + pl]),
                        ) {
                            if !ns.is_empty() {
                                cur_ssid = String::from(ns);
                                cur_pass = String::from(np);
                                save_wifi_cfg(&mut flash, &cur_ssid, &cur_pass);
                                wifi_configured = true;
                                wifi_active = true;
                                let _ = wifi_ctrl.stop();
                                let client_cfg = ModeConfig::Client(
                                    ClientConfig::default()
                                        .with_ssid(cur_ssid.clone())
                                        .with_password(cur_pass.clone()),
                                );
                                let _ = wifi_ctrl.set_config(&client_cfg);
                                let _ = wifi_ctrl.set_power_saving(esp_radio::wifi::PowerSaveMode::Maximum);
                                let _ = wifi_ctrl.start();
                                let _ = wifi_ctrl.connect();
                                ip_addr = Ipv4Address::UNSPECIFIED;
                            }
                        }
                    }
                }
            }
        }

        // DMT-99 telemetri paketlerini sürekli oku
        let mut ub = [0u8; 32];
        if let Ok(n) = uart.read_buffered(&mut ub) {
            raw_rx = raw_rx.wrapping_add(n as u32);
            for &ch in &ub[..n] {
                raw_ring[raw_pos] = ch;
                raw_pos = (raw_pos + 1) % 12;
                if u_len == 0 && ch == 0xA6 {
                    // Konsol modu senkron gamepad sorgusu: anında [0xA5, latest_pad, !latest_pad] cevapla!
                    let _ = uart.write(&[0xA5u8, latest_pad, !latest_pad]);
                    let _ = uart.flush();
                    last_pad_req = Some(Instant::now());
                    continue;
                }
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
                        meter.st = u_rx[2] & 3;
                        meter.cfg3 = u_rx[2] >> 2;
                        meter.mode = u_rx[3];
                        meter.unit = u_rx[4];
                        meter.decimals = u_rx[5];
                        meter.flags = u_rx[6];
                        meter.battery = u_rx[7];
                        meter.value = i32::from_le_bytes([u_rx[8], u_rx[9], u_rx[10], u_rx[11]]);
                        meter.cfg1 = u_rx[12];
                        meter.cfg2 = u_rx[13];
                        let mut bp = [0u8; 16];
                        bp[0] = meter.st;
                        bp[1] = meter.mode;
                        bp[2] = meter.unit;
                        bp[3] = meter.decimals;
                        bp[4] = meter.flags;
                        bp[5] = meter.battery;
                        bp[6..10].copy_from_slice(&meter.value.to_le_bytes());
                        bp[10..12].copy_from_slice(&(meter.rx_count as u16).to_le_bytes());
                        bp[12] = meter.cfg3;
                        bp[14] = meter.cfg1;
                        bp[15] = meter.cfg2;
                        ble::update_shared_meter(bp);
                        // Bekleyen uzaktan kontrol komutu varsa telemetri sonrasındaki pencerede yolla ve ACK (0xAA 0x43) doğrula
                        if let Some((ck, cv, left)) = pending_ctrl {
                            let mut c = [0u8; 8];
                            c[0] = 0xD9;
                            c[1] = 0x43; // CMD_CTRL
                            c[2] = ck;
                            c[3] = cv;
                            let hc = crc16(&c[..6]);
                            c[6..8].copy_from_slice(&hc.to_le_bytes());
                            let _ = uart.write(&c);
                            let _ = uart.flush();
                            let t_ack = Instant::now();
                            let mut prev = 0u8;
                            let mut acked = false;
                            while t_ack.elapsed() < Duration::from_millis(20) {
                                let mut ab = [0u8; 8];
                                if let Ok(an) = uart.read_buffered(&mut ab) {
                                    for &ch in &ab[..an] {
                                        if prev == 0xAA && ch == 0x43 {
                                            acked = true;
                                            break;
                                        }
                                        prev = ch;
                                    }
                                }
                                if acked { break; }
                            }
                            if acked || left <= 1 {
                                pending_ctrl = None;
                            } else {
                                pending_ctrl = Some((ck, cv, left - 1));
                            }
                        }
                        let rc = u_rx[12] & 3;
                        meter.radio_cfg = rc;
                        ble::set_ble_enabled((rc & 2) != 0);
                        let want_wifi = wifi_configured && (rc & 1) != 0;
                        if want_wifi != wifi_active {
                            wifi_active = want_wifi;
                            if wifi_active {
                                let _ = wifi_ctrl.start();
                                let _ = wifi_ctrl.connect();
                            } else {
                                let _ = wifi_ctrl.stop();
                                ip_addr = Ipv4Address::UNSPECIFIED;
                            }
                        }
                    }
                    u_len = 0;
                }
            }
        }

        if wifi_active && !matches!(wifi_ctrl.is_connected(), Ok(true)) {
            if last_reconnect.elapsed() >= Duration::from_secs(5) {
                last_reconnect = Instant::now();
                let _ = wifi_ctrl.connect();
            }
        }

        if !wifi_active && !ble::is_ble_enabled() {
            led.set_high(); // Her iki radyo kapalı: LED tamamen sönük (minimum güç)
        } else {
            let period = if ip_addr != Ipv4Address::UNSPECIFIED { 2000 } else { 300 };
            if last_blink.elapsed() >= Duration::from_millis(period) {
                last_blink = Instant::now();
                led.set_low();
            } else if last_blink.elapsed() >= Duration::from_millis(30) {
                led.set_high();
            }
        }

        if wifi_active {
            iface.poll(smol_now(), &mut device, &mut sockets);
        }

        if let Some(dhcpv4::Event::Configured(cfg)) =
            sockets.get_mut::<dhcpv4::Socket>(dhcp_handle).poll()
        {
            ip_addr = cfg.address.address();
            println!("Wi-Fi DHCP IP: {}", ip_addr);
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
            if !ota_validated {
                let mut pt_buf = [0u8; PARTITION_TABLE_MAX_LEN];
                if let Ok(mut ota) = OtaUpdater::new(&mut flash, &mut pt_buf) {
                    let _ = ota.set_current_ota_state(OtaImageState::Valid);
                }
                ota_validated = true;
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

                        if hdr.starts_with(b"GET / ") {
                            req = ReqKind::Index;
                        } else if hdr.starts_with(b"GET /status ") {
                            req = ReqKind::Status;
                        } else if hdr.starts_with(b"GET /meter ") {
                            req = ReqKind::Meter;
                        } else if hdr.starts_with(b"GET /screenshot.rle") {
                            if let Ok(buf) = capture_dmt99_rle(&mut uart) {
                                req = ReqKind::ScreenshotRle { buf, sent: 0, hdr_sent: false };
                            } else {
                                req = ReqKind::NotFound;
                            }
                        } else if hdr.starts_with(b"GET /screenshot.bmp") {
                            if capture_dmt99_screenshot(&mut uart, &mut flash).is_ok() {
                                req = ReqKind::Screenshot { sent: 0, hdr_sent: false };
                            } else {
                                req = ReqKind::NotFound;
                            }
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
                        } else if hdr.starts_with(b"GET /pad?") {
                            if let Some(m) = parse_u8_param(hdr, b"m=") {
                                latest_pad = m;
                                req = ReqKind::CtrlOk;
                            } else {
                                req = ReqKind::NotFound;
                            }
                        } else if hdr.starts_with(b"GET /ctrl?") {
                            if let (Some(k), Some(v)) = (parse_u8_param(hdr, b"k="), parse_u8_param(hdr, b"v=")) {
                                pending_ctrl = Some((k, v, 6));
                                req = ReqKind::CtrlOk;
                            } else {
                                req = ReqKind::NotFound;
                            }
                        } else if hdr.starts_with(b"GET /rvswd/probe ") {
                            req = ReqKind::RvswdProbe;
                        } else if hdr.starts_with(b"POST /rvswd/flash ")
                            || hdr.starts_with(b"POST /rvswd/flash_boot ")
                        {
                            let addr = if hdr.starts_with(b"POST /rvswd/flash_boot ") {
                                0x0800_0000u32
                            } else {
                                0x0800_6400u32
                            };
                            if let Some(cl) = parse_content_length(hdr) {
                                if cl >= 256 && cl <= DMT_MAX_SIZE {
                                    ota_part_offset = DMT_STAGE_OFF;
                                    ota_flash_off = 0;
                                    ota_sec_len = 0;
                                    req = ReqKind::RvswdFlash { total: cl, written: 0, addr };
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

                        if matches!(
                            req,
                            ReqKind::EspOta { .. }
                                | ReqKind::DmtOta { .. }
                                | ReqKind::RvswdFlash { .. }
                        ) {
                            let tail = &hdr_buf[body_start..body_start + already_in_hdr];
                            let (total, written) = match &mut req {
                                ReqKind::EspOta { total, written }
                                | ReqKind::DmtOta { total, written }
                                | ReqKind::RvswdFlash { total, written, .. } => (*total, written),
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

                if matches!(
                    req,
                    ReqKind::EspOta { .. } | ReqKind::DmtOta { .. } | ReqKind::RvswdFlash { .. }
                ) {
                    let kind = match req {
                        ReqKind::DmtOta { .. } => 1u8,
                        ReqKind::RvswdFlash { addr, .. } => if addr == 0x0800_0000 { 3u8 } else { 2u8 },
                        _ => 0u8,
                    };
                    let (total, written) = match &mut req {
                        ReqKind::EspOta { total, written }
                        | ReqKind::DmtOta { total, written }
                        | ReqKind::RvswdFlash { total, written, .. } => (*total, written),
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
                        if kind == 1 {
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
                        } else if kind == 2 || kind == 3 {
                            let target = if kind == 3 { 0x0800_0000u32 } else { 0x0800_6400u32 };
                            match rvswd::flash_from_stage(&mut flash, DMT_STAGE_OFF, target, total as u32) {
                                Ok(pages) => {
                                    let mut r = String::new();
                                    let _ = write!(
                                        r,
                                        "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nRVSWD FLASH OK ({pages} pages -> 0x{target:08X}), rebooting ESP32\n"
                                    );
                                    let _ = sock.send_slice(r.as_bytes());
                                    reboot_at = Some(Instant::now() + Duration::from_millis(300));
                                }
                                Err(msg) => {
                                    let mut r = String::new();
                                    let _ = write!(
                                        r,
                                        "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nRVSWD FLASH ERR: {msg}\n"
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
                ReqKind::Index => {
                    let _ = sock.send_slice(
                        b"HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n\r\n",
                    );
                    let _ = sock.send_slice(INDEX_HTML.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::Status => {
                    let mut resp = String::new();
                    let up = Instant::now().duration_since_epoch().as_secs();
                    let temp_c = tsens
                        .as_ref()
                        .map(|t| t.get_temperature().to_celsius() as i32)
                        .unwrap_or(-99);
                    let mut stg = [0u8; 4];
                    let _ = flash.read(DMT_STAGE_OFF, &mut stg);
                    let mut hx = String::new();
                    for i in 0..12 {
                        let _ = write!(hx, "{:02x}", raw_ring[(raw_pos + i) % 12]);
                    }
                    let _ = write!(
                        resp,
                        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"device\":\"open-dmt99-esp32\",\"ver\":\"{FW_VER}\",\"slot\":\"{active_slot}\",\"ip\":\"{}.{}.{}.{}\",\"uptime_s\":{up},\"temp_c\":{temp_c},\"dmt_rx\":{},\"raw_rx\":{},\"wifi_en\":{},\"ble_en\":{},\"stage0\":\"{:02x}{:02x}{:02x}{:02x}\",\"rx_hex\":\"{hx}\"}}\n",
                        ip_addr.octets()[0],
                        ip_addr.octets()[1],
                        ip_addr.octets()[2],
                        ip_addr.octets()[3],
                        meter.rx_count,
                        raw_rx,
                        if wifi_active { 1 } else { 0 },
                        if ble::is_ble_enabled() { 1 } else { 0 },
                        stg[0], stg[1], stg[2], stg[3],
                    );
                    let _ = sock.send_slice(resp.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::Meter => {
                    let mut resp = String::new();
                    let _ = write!(
                        resp,
                        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"rx_count\":{},\"st\":{},\"mode\":{},\"unit\":{},\"decimals\":{},\"value\":{},\"flags\":{},\"battery\":{},\"cfg1\":{},\"cfg2\":{},\"cfg3\":{}}}\n",
                        meter.rx_count,
                        meter.st,
                        meter.mode,
                        meter.unit,
                        meter.decimals,
                        meter.value,
                        meter.flags,
                        meter.battery,
                        meter.cfg1,
                        meter.cfg2,
                        meter.cfg3,
                    );
                    let _ = sock.send_slice(resp.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::ScreenshotRle { ref buf, ref mut sent, ref mut hdr_sent } => {
                    if !*hdr_sent {
                        let mut h = String::new();
                        let _ = write!(
                            h,
                            "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: {}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                            buf.len()
                        );
                        if sock.send_slice(h.as_bytes()).is_ok() {
                            *hdr_sent = true;
                        }
                    } else if *sent < buf.len() {
                        let end = (*sent + 2048).min(buf.len());
                        if let Ok(w) = sock.send_slice(&buf[*sent..end]) {
                            *sent += w;
                        }
                    } else {
                        sock.close();
                        req = ReqKind::None;
                    }
                }
                ReqKind::Screenshot { ref mut sent, ref mut hdr_sent } => {
                    if !*hdr_sent {
                        let mut h = String::new();
                        let _ = write!(
                            h,
                            "HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: {SS_BMP_TOTAL}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"
                        );
                        if sock.send_slice(h.as_bytes()).is_ok() {
                            *hdr_sent = true;
                        }
                    } else if *sent < SS_BMP_TOTAL {
                        let mut chunk = [0u8; 1024];
                        let want = (SS_BMP_TOTAL - *sent).min(chunk.len());
                        let _ = flash.read(SS_STAGE_OFF + (*sent as u32), &mut chunk[..want]);
                        if let Ok(w) = sock.send_slice(&chunk[..want]) {
                            *sent += w;
                        }
                    } else {
                        sock.close();
                        req = ReqKind::None;
                    }
                }
                ReqKind::RvswdProbe => {
                    let mut resp = String::new();
                    match rvswd::attach() {
                        Ok((rv, st)) => {
                            let fl0 = rv.rmem(0x0800_0000);
                            let ap0 = rv.rmem(0x0800_6400);
                            let ctl = rv.rmem(0x4002_2010);
                            let _ = write!(
                                resp,
                                "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"ok\":true,\"dio\":{},\"clk\":{},\"dmstat\":\"{:08x}\",\"fl0\":\"{:08x}\",\"app0\":\"{:08x}\",\"ctlr\":\"{:08x}\"}}\n",
                                rv.dio, rv.clk, st, fl0, ap0, ctl
                            );
                        }
                        Err(()) => {
                            let _ = write!(
                                resp,
                                "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{{\"ok\":false,\"err\":\"no_rvswd_reply\"}}\n"
                            );
                        }
                    }
                    let _ = sock.send_slice(resp.as_bytes());
                    sock.close();
                    req = ReqKind::None;
                }
                ReqKind::CtrlOk => {
                    let _ = sock.send_slice(
                        b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n{\"ok\":true}\n",
                    );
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
        let busy_tx = matches!(req, ReqKind::Screenshot { .. } | ReqKind::ScreenshotRle { .. });
        let pad_active = last_pad_req.map(|t| t.elapsed() < Duration::from_secs(5)).unwrap_or(false);
        let wait_ms = if busy_tx || pad_active { 1 } else if wifi_active { 8 } else { 40 };
        embassy_time::Timer::after_millis(wait_ms).await;
    }
}
