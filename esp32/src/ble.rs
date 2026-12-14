// SPDX-License-Identifier: GPL-3.0-or-later
use core::cell::RefCell;
use core::sync::atomic::{AtomicBool, Ordering};
use critical_section::Mutex;
use embassy_futures::join::join;
use embassy_futures::select::{Either, select};
use embassy_time::Timer;
use esp_radio::ble::controller::BleConnector;
use trouble_host::prelude::*;

/// Paylaşılan canlı ölçüm paketi (16 bayt):
/// [0] st, [1] mode, [2] unit, [3] decimals, [4] flags, [5] battery,
/// [6..10] value (i32 LE), [10..12] rx_count (u16 LE), [12] cfg3 (tema üst bitleri | Oto-Tut sn << 2), [13] 0, [14] cfg1, [15] cfg2
pub static SHARED_METER: Mutex<RefCell<[u8; 16]>> = Mutex::new(RefCell::new([0u8; 16]));
pub static PENDING_CMD: Mutex<RefCell<Option<([u8; 64], usize)>>> = Mutex::new(RefCell::new(None));
pub static BLE_ENABLED: AtomicBool = AtomicBool::new(true);

pub fn set_ble_enabled(on: bool) {
    BLE_ENABLED.store(on, Ordering::Relaxed);
}

pub fn is_ble_enabled() -> bool {
    BLE_ENABLED.load(Ordering::Relaxed)
}

async fn wait_ble_disabled() {
    while BLE_ENABLED.load(Ordering::Relaxed) {
        Timer::after_millis(100).await;
    }
}

pub fn take_ble_command() -> Option<([u8; 64], usize)> {
    critical_section::with(|cs| PENDING_CMD.borrow_ref_mut(cs).take())
}

pub fn update_shared_meter(pkt: [u8; 16]) {
    critical_section::with(|cs| {
        *SHARED_METER.borrow_ref_mut(cs) = pkt;
    });
}

fn read_shared_meter() -> [u8; 16] {
    critical_section::with(|cs| *SHARED_METER.borrow_ref(cs))
}

#[gatt_server]
struct Server {
    battery: BatteryService,
    meter: MeterService,
}

#[gatt_service(uuid = service::BATTERY)]
struct BatteryService {
    #[characteristic(uuid = characteristic::BATTERY_LEVEL, read, notify, value = 100)]
    level: u8,
}

// Özel Open-DMT99 GATT Servisi
#[gatt_service(uuid = "d9900001-0000-1000-8000-00805f9b34fb")]
struct MeterService {
    #[characteristic(uuid = "d9900002-0000-1000-8000-00805f9b34fb", read, notify)]
    reading: [u8; 16],
    #[characteristic(uuid = "d9900003-0000-1000-8000-00805f9b34fb", write, write_without_response, value = [0u8; 64])]
    command: [u8; 64],
}

#[embassy_executor::task]
pub async fn ble_task(connector: BleConnector<'static>, mac: [u8; 6]) {
    let controller: ExternalController<BleConnector<'static>, 10> =
        ExternalController::new(connector);

    let address = Address::random([mac[0] | 0xC0, mac[1], mac[2], mac[3], mac[4], mac[5]]);
    let mut resources: HostResources<DefaultPacketPool, 1, 2> = HostResources::new();
    let stack = trouble_host::new(controller, &mut resources).set_random_address(address);
    let Host {
        mut peripheral,
        mut runner,
        ..
    } = stack.build();

    let server = Server::new_with_config(GapConfig::Peripheral(PeripheralConfig {
        name: "Open-DMT99",
        appearance: &appearance::power_device::GENERIC_POWER_DEVICE,
    }))
    .expect("ble server");

    let _ = join(runner.run(), async {
        loop {
            if !BLE_ENABLED.load(Ordering::Relaxed) {
                Timer::after_millis(500).await;
                continue;
            }
            let mut adv_data = [0u8; 31];
            let len = AdStructure::encode_slice(
                &[
                    AdStructure::Flags(LE_GENERAL_DISCOVERABLE | BR_EDR_NOT_SUPPORTED),
                    AdStructure::CompleteLocalName(b"Open-DMT99"),
                ],
                &mut adv_data[..],
            )
            .unwrap_or(0);

            if let Ok(advertiser) = peripheral
                .advertise(
                    &Default::default(),
                    Advertisement::ConnectableScannableUndirected {
                        adv_data: &adv_data[..len],
                        scan_data: &[],
                    },
                )
                .await
            {
                if let Either::First(Ok(conn)) = select(advertiser.accept(), wait_ble_disabled()).await {
                    if let Ok(gatt_conn) = conn.with_attribute_server(&server) {
                        let gatt_events = async {
                            loop {
                                match gatt_conn.next().await {
                                    GattConnectionEvent::Disconnected { .. } => break,
                                    GattConnectionEvent::Gatt { event } => {
                                        if let GattEvent::Write(ref we) = event {
                                            if we.handle() == server.meter.command.handle {
                                                let d = we.data();
                                                let mut buf = [0u8; 64];
                                                let n = d.len().min(64);
                                                buf[..n].copy_from_slice(&d[..n]);
                                                critical_section::with(|cs| {
                                                    *PENDING_CMD.borrow_ref_mut(cs) = Some((buf, n));
                                                });
                                            }
                                        }
                                        if let Ok(reply) = event.accept() {
                                            reply.send().await;
                                        }
                                    }
                                    _ => {}
                                }
                            }
                        };

                        let notify_loop = async {
                            let mut last_pkt = [0u8; 16];
                            loop {
                                Timer::after_millis(150).await;
                                if !BLE_ENABLED.load(Ordering::Relaxed) {
                                    break;
                                }
                                let pkt = read_shared_meter();
                                if pkt != last_pkt {
                                    last_pkt = pkt;
                                    let _ = server.meter.reading.notify(&gatt_conn, &pkt).await;
                                    let _ = server.battery.level.notify(&gatt_conn, &pkt[5]).await;
                                }
                            }
                        };

                        let _ = select(gatt_events, notify_loop).await;
                    }
                }
            }
            Timer::after_millis(200).await;
        }
    })
    .await;
}
