use embassy_executor::Spawner;
use embassy_time::Timer;
use esp_hal::peripherals::WIFI;
use esp_println::println;
use esp_radio::wifi::{
    Config, Interface, WifiController, ap::AccessPointConfig, sta::StationConfig,
};

/// Start the station after esp-rtos and hand its interface to the network stack.
pub fn init(spawner: Spawner, wifi: WIFI<'static>, station: StationConfig) -> Interface {
    let sta = Interface::station();
    start(spawner, wifi, Config::Station(station));
    sta
}

/// Returns the router-facing interface followed by the local hotspot.
pub fn init_ap_sta(
    spawner: Spawner,
    wifi: WIFI<'static>,
    station: StationConfig,
    ap: AccessPointConfig,
) -> (Interface, Interface) {
    let interfaces = (Interface::station(), Interface::access_point());
    start(spawner, wifi, Config::AccessPointStation(station, ap));
    interfaces
}

fn start(spawner: Spawner, wifi: WIFI<'static>, config: Config) {
    let mut controller = WifiController::new(wifi, Default::default())
        .expect("Failed to initialize Wi-Fi controller");
    controller.set_config(&config).unwrap();

    spawner.spawn(connection_task(controller).unwrap());
}

#[embassy_executor::task]
async fn connection_task(mut controller: WifiController<'static>) {
    loop {
        println!("Connecting...");
        if controller.connect_async().await.is_ok() {
            println!("Wi-Fi connected, waiting for DHCP");
            // The link may already be down by the time we start waiting.
            let _ = controller.wait_for_disconnect_async().await;
            println!("Wi-Fi disconnected");
        } else {
            println!("Wi-Fi connection failed");
        }
        Timer::after_secs(3).await;
    }
}
