use core::net::Ipv4Addr;
use edge_dhcp::{
    Options, Packet,
    server::{Server, ServerOptions},
};
use embassy_executor::Spawner;
use embassy_net::{
    Config, Ipv4Cidr, Stack, StaticConfigV4,
    udp::{PacketMetadata, UdpSocket},
};
use embassy_time::Instant;
use esp_radio::wifi::Interface;

pub const AP_IP: Ipv4Addr = Ipv4Addr::new(192, 168, 4, 1);

pub fn init_ap(spawner: Spawner, interface: Interface) -> Stack<'static> {
    static RES: static_cell::StaticCell<embassy_net::StackResources<4>> =
        static_cell::StaticCell::new();
    let config = Config::ipv4_static(StaticConfigV4 {
        address: Ipv4Cidr::new(AP_IP, 24),
        gateway: None,
        dns_servers: Default::default(),
    });
    let stack = super::start(spawner, interface, config, &RES);
    spawner.spawn(dhcp(stack).unwrap());
    stack
}

#[embassy_executor::task]
async fn dhcp(stack: Stack<'static>) {
    let mut rx_meta = [PacketMetadata::EMPTY; 2];
    let mut tx_meta = [PacketMetadata::EMPTY; 1];
    let mut rx = [0; 1536];
    let mut tx = [0; 768];
    let mut socket = UdpSocket::new(stack, &mut rx_meta, &mut rx, &mut tx_meta, &mut tx);
    socket.bind(67).unwrap();
    // Local access only. Do not advertise a default route or DNS server.
    let mut options = ServerOptions::new(AP_IP, None);
    options.lease_duration_secs = 600;
    let mut server = Server::<_, 16>::new(|| Instant::now().as_secs(), AP_IP);
    let mut buf = [0; 1500];
    loop {
        let Ok((len, peer)) = socket.recv_from(&mut buf).await else {
            continue;
        };
        if peer.endpoint.port != 68 {
            continue;
        }
        let Ok(request) = Packet::decode(&buf[..len]) else {
            continue;
        };
        let mut opts = Options::buf();
        if let Some(reply) = server.handle_request(&mut opts, &options, &request)
            && let Ok(bytes) = reply.encode(&mut buf)
        {
            let _ = socket.send_to(bytes, (Ipv4Addr::BROADCAST, 68)).await;
        }
    }
}
