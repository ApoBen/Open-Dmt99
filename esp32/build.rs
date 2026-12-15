use std::fs;

fn main() {
    println!("cargo:rerun-if-changed=wifi.local");
    let mut ssid = String::new();
    let mut pass = String::new();
    if let Ok(text) = fs::read_to_string("wifi.local") {
        for line in text.lines() {
            let line = line.trim();
            if let Some(v) = line.strip_prefix("WIFI_SSID=") {
                ssid = v.trim().to_string();
            } else if let Some(v) = line.strip_prefix("WIFI_PASS=") {
                pass = v.trim().to_string();
            }
        }
    }
    println!("cargo:rustc-env=DMT99_WIFI_SSID={ssid}");
    println!("cargo:rustc-env=DMT99_WIFI_PASS={pass}");
}
