#![no_std]
//! Allocation-free interface. Call from SDK task context with exclusive ownership of the BSP.
use core::sync::atomic::{AtomicBool, Ordering};
use rpesp_sys as sys;
pub use sys::{
    Capabilities, Frame, Levels, Power, Stats, PAYLOAD_SIZE, QUEUE_DEPTH, TRANSFER_LIMIT,
};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Error {
    Full,
    Invalid,
    Unsupported,
    Timeout,
    Incompatible,
    State,
    Io,
    NoMemory,
    BadResponse,
    Other(i32),
}
pub type Result<T> = core::result::Result<T, Error>;
fn check(code: i32) -> Result<()> {
    Err(match code {
        sys::OK => return Ok(()),
        sys::FULL => Error::Full,
        sys::INVALID => Error::Invalid,
        sys::UNSUPPORTED => Error::Unsupported,
        sys::TIMEOUT => Error::Timeout,
        sys::INCOMPATIBLE => Error::Incompatible,
        sys::STATE => Error::State,
        sys::IO => Error::Io,
        sys::NO_MEMORY => Error::NoMemory,
        sys::BAD_RESPONSE => Error::BadResponse,
        n => Error::Other(n),
    })
}
#[derive(Clone, Copy, Debug)]
pub struct Message(sys::Message);
impl Message {
    pub fn new(kind: u16, value: u32, data: &[u8]) -> Result<Self> {
        let mut raw = sys::Message {
            kind,
            value,
            ..Default::default()
        };
        raw.payload
            .get_mut(..data.len())
            .ok_or(Error::Invalid)?
            .copy_from_slice(data);
        raw.size = data.len() as u8;
        Ok(Self(raw))
    }
    pub fn kind(&self) -> u16 {
        self.0.kind
    }
    pub fn value(&self) -> u32 {
        self.0.value
    }
    pub fn payload(&self) -> &[u8] {
        &self.0.payload[..self.0.size as usize]
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Platform {
    Rp2350,
    Esp32c5,
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum EventKind {
    Connected,
    Disconnected,
    Incompatible,
    Ready,
    CanIrq,
    Rs485Rx,
    Flags,
}
#[derive(Debug, Clone, Copy)]
pub struct Event {
    pub kind: EventKind,
    pub value: u32,
    pub error: Option<Error>,
}
#[repr(u8)]
#[derive(Debug, Clone, Copy)]
pub enum PinMode {
    Read,
    Input,
    Low,
    High,
}
pub mod feature {
    pub const SPI_HUB: u16 = 1;
    pub const CAN: u16 = 2;
    pub const RS485: u16 = 4;
    pub const RP_I2C: u16 = 8;
    pub const ESP_I2C: u16 = 16;
    pub const INA226: u16 = 32;
    pub const RELAYS: u16 = 64;
    pub const PWM: u16 = 128;
    pub const GPIO: u16 = 256;
    pub const AUTO_INIT: u16 = 512;
    pub const LISTEN_ONLY: u16 = 1024;
    pub const REUSE_GPIO: u16 = 2048;
}

static TAKEN: AtomicBool = AtomicBool::new(false);
/// Single task owner. Dropping this handle does not reset hardware or stop the worker.
pub struct Board {
    platform: Platform,
    _local: core::marker::PhantomData<*mut ()>,
}
impl Board {
    /// Call once after SDK startup. Do not initialize independently from C/C++.
    pub fn init() -> Result<Self> {
        if TAKEN.swap(true, Ordering::AcqRel) {
            return Err(Error::State);
        }
        let result = Self::initialize();
        if result.is_err() {
            TAKEN.store(false, Ordering::Release);
        }
        result
    }
    fn initialize() -> Result<Self> {
        if unsafe { sys::rpesp_abi_version() } != sys::ABI_VERSION {
            return Err(Error::Incompatible);
        }
        let platform = match unsafe { sys::rpesp_platform() } {
            sys::RP2350 => Platform::Rp2350,
            sys::ESP32C5 => Platform::Esp32c5,
            _ => return Err(Error::Incompatible),
        };
        check(unsafe { sys::rpesp_init() })?;
        Ok(Self {
            platform,
            _local: core::marker::PhantomData,
        })
    }
    pub fn platform(&self) -> Platform {
        self.platform
    }
    pub fn init_peripherals(&mut self) -> Result<()> {
        check(unsafe { sys::rpesp_init_peripherals() })
    }
    pub fn poll(&mut self) -> Result<()> {
        check(unsafe { sys::rpesp_poll() })
    }
    pub fn pending(&self) -> u32 {
        unsafe { sys::rpesp_pending() }
    }
    pub fn send(&mut self, m: &Message) -> Result<()> {
        check(unsafe { sys::rpesp_send(&m.0) })
    }
    pub fn receive(&mut self) -> Result<Option<Message>> {
        let mut raw = sys::Message::default();
        let code = unsafe { sys::rpesp_receive(&mut raw) };
        if code == sys::EMPTY {
            return Ok(None);
        }
        check(code)?;
        if raw.size as usize > PAYLOAD_SIZE {
            return Err(Error::BadResponse);
        }
        Ok(Some(Message(raw)))
    }
    /// Negotiate with the RP on ESP, or read the local configuration on RP.
    pub fn capabilities(&mut self) -> Result<Capabilities> {
        let mut caps = Capabilities::default();
        check(unsafe { sys::rpesp_get_capabilities(&mut caps) })?;
        Ok(caps)
    }
    pub fn set_flags(&mut self, flags: u32) -> Result<()> {
        check(unsafe { sys::rpesp_set_flags(flags) })
    }
    pub fn recover(&mut self) -> Result<()> {
        check(unsafe { sys::rpesp_recover() })
    }
    pub fn stats(&self) -> Result<Stats> {
        let mut stats = Stats::default();
        check(unsafe { sys::rpesp_get_stats(&mut stats) })?;
        Ok(stats)
    }
    pub fn next_event(&mut self) -> Result<Option<Event>> {
        let mut raw = sys::Event::default();
        let code = unsafe { sys::rpesp_next_event(&mut raw) };
        if code == sys::EMPTY {
            return Ok(None);
        }
        check(code)?;
        use EventKind::*;
        let kind = match raw.kind {
            0 => Connected,
            1 => Disconnected,
            2 => Incompatible,
            3 => Ready,
            4 => CanIrq,
            5 => Rs485Rx,
            6 => Flags,
            _ => return Err(Error::BadResponse),
        };
        Ok(Some(Event {
            kind,
            value: raw.value,
            error: check(raw.error).err(),
        }))
    }
    pub fn start_events(&mut self, interval_ms: u32) -> Result<()> {
        check(unsafe { sys::rpesp_start_events(interval_ms, 0) })
    }
    pub fn start_push(&mut self, fallback_ms: u32) -> Result<()> {
        check(unsafe { sys::rpesp_start_events(fallback_ms, 1) })
    }
    pub fn stop_events(&mut self) -> Result<()> {
        check(unsafe { sys::rpesp_stop_events() })
    }
    pub fn events_running(&self) -> Result<bool> {
        let mut b = 0;
        check(unsafe { sys::rpesp_events_running(&mut b) })?;
        Ok(b != 0)
    }
    pub fn gpio(&mut self, pin: u8, mode: PinMode) -> Result<bool> {
        let mut sample = 0;
        check(unsafe { sys::rpesp_gpio(pin, mode as u8, &mut sample) })?;
        Ok(sample != 0)
    }
    pub fn relay(&mut self, channel: u8, high: bool) -> Result<()> {
        check(unsafe { sys::rpesp_relay(channel, high as u8) })
    }
    pub fn pwm(&mut self, channel: u8, duty: u16) -> Result<()> {
        check(unsafe { sys::rpesp_pwm(channel, duty) })
    }
    pub fn spi(&mut self, slot: u8, mode: u8, khz: u16, tx: &[u8], rx: &mut [u8]) -> Result<()> {
        if tx.len() != rx.len() {
            return Err(Error::Invalid);
        }
        check(unsafe { sys::rpesp_spi(slot, mode, khz, tx.as_ptr(), rx.as_mut_ptr(), tx.len()) })
    }
    pub fn i2c(&mut self, address: u8, tx: &[u8], rx: &mut [u8]) -> Result<()> {
        check(unsafe { sys::rpesp_i2c(address, tx.as_ptr(), tx.len(), rx.as_mut_ptr(), rx.len()) })
    }
    pub fn rs485_write(&mut self, bytes: &[u8]) -> Result<()> {
        check(unsafe { sys::rpesp_rs485_write(bytes.as_ptr(), bytes.len()) })
    }
    pub fn rs485_read(&mut self, bytes: &mut [u8]) -> Result<usize> {
        let mut n = 0;
        check(unsafe { sys::rpesp_rs485_read(bytes.as_mut_ptr(), bytes.len(), &mut n) })?;
        Ok(n)
    }
}

impl Board {
    pub fn can_begin(&mut self, kbps: u16, listen_only: bool) -> Result<()> {
        check(unsafe { sys::rpesp_can_begin(kbps, listen_only as u8) })
    }
    pub fn can_send(&mut self, frame: &Frame) -> Result<()> {
        check(unsafe { sys::rpesp_can_send(frame) })
    }
    pub fn can_receive(&mut self) -> Result<Option<Frame>> {
        let mut frame = Frame::default();
        let code = unsafe { sys::rpesp_can_receive(&mut frame) };
        if code == sys::EMPTY {
            return Ok(None);
        }
        check(code)?;
        Ok(Some(frame))
    }
    pub fn read_status(&mut self) -> Result<Levels> {
        let mut levels = Levels::default();
        check(unsafe { sys::rpesp_read_status(&mut levels) })?;
        Ok(levels)
    }
    pub fn read_power(&mut self) -> Result<Power> {
        let mut power = Power::default();
        check(unsafe { sys::rpesp_read_power(&mut power) })?;
        Ok(power)
    }
    pub fn local_i2c(&mut self, address: u8, tx: &[u8], rx: &mut [u8]) -> Result<()> {
        check(unsafe {
            sys::rpesp_local_i2c(address, tx.as_ptr(), tx.len(), rx.as_mut_ptr(), rx.len())
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn message_limits() {
        let m = Message::new(7, 42, &[5; 20]).unwrap();
        assert_eq!((m.kind(), m.value(), m.payload()), (7, 42, &[5; 20][..]));
        assert_eq!(Message::new(0, 0, &[0; 21]).unwrap_err(), Error::Invalid);
        assert_eq!(Message::new(0, 0, &[]).unwrap().payload(), &[]);
    }
    #[test]
    fn error_mapping() {
        assert_eq!(check(sys::FULL), Err(Error::Full));
        assert_eq!(check(sys::TIMEOUT), Err(Error::Timeout));
        assert_eq!(check(-99), Err(Error::Other(-99)));
    }
}
