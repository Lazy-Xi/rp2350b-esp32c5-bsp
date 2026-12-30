pub mod wifi;

use embassy_executor::Spawner;
use embassy_net::{Runner, Stack};
use esp_radio::wifi::Interface;

/// Start the DHCPv4 stack once. The runner stays alive across Wi-Fi reconnects.
pub fn init(spawner: Spawner, interface: Interface) -> Stack<'static> {
    static RES: static_cell::StaticCell<embassy_net::StackResources<4>> =
        static_cell::StaticCell::new();
    let rng = esp_hal::rng::Rng::new();
    let seed = ((rng.random() as u64) << 32) | rng.random() as u64;
    let (stack, runner) = embassy_net::new(
        interface,
        embassy_net::Config::dhcpv4(Default::default()),
        RES.init(embassy_net::StackResources::new()),
        seed,
    );
    spawner.spawn(net_task(runner).unwrap());
    stack
}

#[embassy_executor::task]
async fn net_task(mut runner: Runner<'static, Interface>) {
    runner.run().await
}
