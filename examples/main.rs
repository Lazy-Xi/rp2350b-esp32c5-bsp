#![no_std]
#![no_main]
#![deny(
    clippy::mem_forget,
    reason = "mem::forget is generally not safe to do with esp_hal types, especially those \
    holding buffers for the duration of a data transfer."
)]
#![deny(clippy::large_stack_frames)]

#[path = "main/web.rs"]
mod web;

use core::fmt::Write;
use embassy_executor::Spawner;
use embassy_time::Timer;
use esp_hal::clock::CpuClock;
use esp_hal::timer::timg::TimerGroup;
use esp_radio::wifi::{AuthenticationMethodConfig, ap::AccessPointConfig, sta::StationConfig};
use rp2350b_esp32c5_bsp::{gpio::i2c, network};

#[panic_handler]
fn panic(info: &core::panic::PanicInfo) -> ! {
    esp_println::println!("{info}");
    loop {
        core::hint::spin_loop()
    }
}

extern crate alloc;

// This creates a default app-descriptor required by the esp-idf bootloader.
// For more information see: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/app_image_format.html#application-description>
esp_bootloader_esp_idf::esp_app_desc!();

#[allow(
    clippy::large_stack_frames,
    reason = "it's not unusual to allocate larger buffers etc. in main"
)]
#[esp_rtos::main]
async fn main(spawner: Spawner) -> ! {
    // generator version: 2.0.0
    // generator parameters: -o esp32c5 -o esp32c5-wroom-1 -o vscode -o wifi -o alloc -o unstable-hal -o embassy

    let config = esp_hal::Config::default().with_cpu_clock(CpuClock::max());
    let peripherals = esp_hal::init(config);

    esp_alloc::heap_allocator!(#[esp_hal::ram(reclaimed)] size: 65536);

    let timg0 = TimerGroup::new(peripherals.TIMG0);
    esp_rtos::start(timg0.timer0, peripherals.FROM_CPU_INTR0);

    let station = StationConfig::default()
        .with_ssid(env!("WIFI_SSID").try_into().expect("invalid SSID"))
        .with_authentication(AuthenticationMethodConfig::Wpa2Personal(
            env!("WIFI_PASSWORD").try_into().expect("invalid password"),
        ));
    let ssid = option_env!("AP_SSID").unwrap_or("ESP32C5-Power");
    let mut generated = heapless::String::<16>::new();
    let password = option_env!("AP_PASSWORD").unwrap_or_else(|| {
        let rng = esp_hal::rng::Rng::new();
        write!(generated, "{:08x}{:08x}", rng.random(), rng.random()).unwrap();
        esp_println::println!("Temporary AP password: {}", generated.as_str());
        generated.as_str()
    });
    assert!(
        (8..=63).contains(&password.len()),
        "invalid AP password length"
    );
    let ap = AccessPointConfig::default()
        .with_ssid(ssid.try_into().expect("invalid AP SSID"))
        .with_authentication(AuthenticationMethodConfig::Wpa2Personal(
            password.try_into().expect("invalid AP password"),
        ));
    let (sta, ap) = network::wifi::init_ap_sta(spawner, peripherals.WIFI, station, ap);
    let local = network::init_ap(spawner, ap);
    let stack = network::init(spawner, sta);
    spawner.spawn(log_ap(local, ssid).unwrap());
    spawner.spawn(log_address(stack).unwrap());
    web::start(spawner, [local, stack]);
    let mut bus = i2c::init(peripherals.I2C0, peripherals.GPIO4, peripherals.GPIO5)
        .expect("I2C0 setup failed");
    loop {
        web::sample(&mut bus);
        Timer::after_millis(500).await;
    }
}

#[embassy_executor::task]
async fn log_ap(stack: embassy_net::Stack<'static>, ssid: &'static str) {
    loop {
        stack.wait_link_up().await;
        esp_println::println!("AP {ssid}: http://{}/", network::AP_IP);
        stack.wait_link_down().await;
        esp_println::println!("AP stopped");
    }
}

#[embassy_executor::task]
async fn log_address(stack: embassy_net::Stack<'static>) {
    loop {
        stack.wait_config_up().await;
        if let Some(config) = stack.config_v4() {
            esp_println::println!("STA: http://{}/", config.address.address());
        }
        stack.wait_config_down().await;
    }
}
