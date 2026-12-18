#![no_std]
//! Bindings for rpesp/bsp.h. The SDK application links the matching BSP archive.
pub const ABI_VERSION: u32 = 1;
pub const PAYLOAD_SIZE: usize = 20;
pub const QUEUE_DEPTH: usize = 8;
pub const TRANSFER_LIMIT: usize = 32;
pub const RP2350: u32 = 1;
pub const ESP32C5: u32 = 2;
pub const OK: i32 = 0;
pub const EMPTY: i32 = 1;
pub const FULL: i32 = 2;
pub const INVALID: i32 = -1;
pub const UNSUPPORTED: i32 = -2;
pub const TIMEOUT: i32 = -3;
pub const INCOMPATIBLE: i32 = -4;
pub const STATE: i32 = -5;
pub const IO: i32 = -6;
pub const NO_MEMORY: i32 = -7;
pub const BAD_RESPONSE: i32 = -8;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Message {
    pub value: u32,
    pub kind: u16,
    pub size: u8,
    pub payload: [u8; PAYLOAD_SIZE],
    pub reserved: u8,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Event {
    pub value: u32,
    pub error: i32,
    pub kind: u32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Stats {
    pub requests: u32,
    pub faults: u32,
    pub retries: u32,
    pub recoveries: u32,
    pub dropped_events: u32,
    pub wake_errors: u32,
    pub last_error: i32,
    pub connected: u8,
    pub push_supported: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Capabilities {
    pub link_hz: u32,
    pub spi_hz: u32,
    pub baud: u32,
    pub i2c_hz: u32,
    pub shunt_microohms: u32,
    pub features: u16,
    pub can_kbps: u16,
    pub schema: u8,
    pub version: u8,
    pub max_transfer: u8,
    pub spi_slots: u8,
    pub ready: u8,
    pub parity: u8,
    pub stop_bits: u8,
    pub hub_cs: [u8; 4],
    pub can_cs: u8,
    pub can_irq: u8,
    pub rs485_dir: u8,
    pub reserved: [u8; 2],
}
const _: () = {
    assert!(core::mem::size_of::<Message>() == 28);
    assert!(core::mem::size_of::<Event>() == 12);
    assert!(core::mem::size_of::<Stats>() == 32);
    assert!(core::mem::size_of::<Capabilities>() == 40);
};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Frame {
    pub id: u32,
    pub extended: u8,
    pub remote: u8,
    pub length: u8,
    pub data: [u8; 8],
    pub reserved: u8,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Power {
    pub volts: f64,
    pub amps: f64,
    pub watts: f64,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct Levels {
    pub flags: u32,
    pub ready: u8,
    pub can_irq: u8,
    pub rs485_rx: u8,
    pub reserved: u8,
}

unsafe extern "C" {
    pub fn rpesp_can_begin(kbps: u16, listen_only: u8) -> i32;
    pub fn rpesp_can_send(frame: *const Frame) -> i32;
    pub fn rpesp_can_receive(frame: *mut Frame) -> i32;
    pub fn rpesp_read_status(levels: *mut Levels) -> i32;
    pub fn rpesp_read_power(power: *mut Power) -> i32;
    pub fn rpesp_local_i2c(address: u8, tx: *const u8, ntx: usize, rx: *mut u8, nrx: usize) -> i32;
    pub fn rpesp_abi_version() -> u32;
    pub fn rpesp_platform() -> u32;
    pub fn rpesp_init() -> i32;
    pub fn rpesp_init_peripherals() -> i32;
    pub fn rpesp_poll() -> i32;
    pub fn rpesp_send(message: *const Message) -> i32;
    pub fn rpesp_receive(message: *mut Message) -> i32;
    pub fn rpesp_pending() -> u32;
    pub fn rpesp_get_capabilities(caps: *mut Capabilities) -> i32;
    pub fn rpesp_set_flags(flags: u32) -> i32;
    pub fn rpesp_recover() -> i32;
    pub fn rpesp_get_stats(stats: *mut Stats) -> i32;
    pub fn rpesp_next_event(event: *mut Event) -> i32;
    pub fn rpesp_start_events(interval_ms: u32, push: u8) -> i32;
    pub fn rpesp_stop_events() -> i32;
    pub fn rpesp_events_running(running: *mut u8) -> i32;
    pub fn rpesp_gpio(pin: u8, mode: u8, sample: *mut u8) -> i32;
    pub fn rpesp_relay(channel: u8, high: u8) -> i32;
    pub fn rpesp_pwm(channel: u8, duty: u16) -> i32;
    pub fn rpesp_spi(slot: u8, mode: u8, khz: u16, tx: *const u8, rx: *mut u8, len: usize) -> i32;
    pub fn rpesp_i2c(address: u8, tx: *const u8, ntx: usize, rx: *mut u8, nrx: usize) -> i32;
    pub fn rpesp_rs485_write(data: *const u8, len: usize) -> i32;
    pub fn rpesp_rs485_read(data: *mut u8, len: usize, count: *mut usize) -> i32;
}
