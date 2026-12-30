#![no_std]
#![no_main]
#![deny(
    clippy::mem_forget,
    reason = "mem::forget is generally not safe to do with esp_hal types, especially those \
    holding buffers for the duration of a data transfer."
)]
#![deny(clippy::large_stack_frames)]

use embassy_executor::Spawner;
use esp_hal::clock::CpuClock;
use esp_hal::timer::timg::TimerGroup;
use esp_radio::wifi::{AuthenticationMethodConfig, sta::StationConfig};
use rp2350b_esp32c5_bsp::network;

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {}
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
    let interface = network::wifi::init(spawner, peripherals.WIFI, station);
    let stack = network::init(spawner, interface);

    loop {
        stack.wait_config_up().await;
        if let Some(config) = stack.config_v4() {
            esp_println::println!("IPv4: {}", config.address);
        }
        stack.wait_config_down().await;
    }
}
