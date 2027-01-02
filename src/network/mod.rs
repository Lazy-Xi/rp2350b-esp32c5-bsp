mod hotspot;
pub mod wifi;
pub use hotspot::{AP_IP, init_ap};

use embassy_executor::Spawner;
use embassy_net::{Runner, Stack};
use esp_radio::wifi::Interface;

/// Start the DHCPv4 stack once. The runner stays alive across Wi-Fi reconnects.
pub fn init(spawner: Spawner, interface: Interface) -> Stack<'static> {
    static RES: static_cell::StaticCell<embassy_net::StackResources<4>> =
        static_cell::StaticCell::new();
    start(
        spawner,
        interface,
        embassy_net::Config::dhcpv4(Default::default()),
        &RES,
    )
}

fn start(
    spawner: Spawner,
    interface: Interface,
    config: embassy_net::Config,
    resources: &'static static_cell::StaticCell<embassy_net::StackResources<4>>,
) -> Stack<'static> {
    let rng = esp_hal::rng::Rng::new();
    let seed = ((rng.random() as u64) << 32) | rng.random() as u64;
    let (stack, runner) = embassy_net::new(
        interface,
        config,
        resources.init(embassy_net::StackResources::new()),
        seed,
    );
    spawner.spawn(net_task(runner).unwrap());
    stack
}

#[embassy_executor::task(pool_size = 2)]
async fn net_task(mut runner: Runner<'static, Interface>) {
    runner.run().await
}
