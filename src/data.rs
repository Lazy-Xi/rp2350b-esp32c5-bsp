//! Board measurements. The 12 V rail uses U9 (INA226) in continuous mode.

use crate::gpio::i2c::Bus;
use esp_hal::i2c::master::Error;

const ADDRESS: u8 = 0x40; // A1 and A0 tied to ground.
const SHUNT_OHMS: f32 = 0.005; // R3

#[derive(Debug, Clone, Copy)]
pub struct PowerData {
    pub voltage_v: f32,
    pub current_a: f32,
}

impl PowerData {
    pub fn power_w(&self) -> f32 {
        self.voltage_v * self.current_a
    }
}

fn register(bus: &mut Bus<'_>, reg: u8) -> Result<u16, Error> {
    let mut bytes = [0; 2];
    bus.write_read(ADDRESS, &[reg], &mut bytes)?;
    Ok(u16::from_be_bytes(bytes))
}

/// Check the power monitor manufacturer ID before sampling.
pub fn power_monitor_present(bus: &mut Bus<'_>) -> Result<bool, Error> {
    Ok(register(bus, 0xFE)? == 0x5449)
}

/// Read the load-side voltage and signed current without programming CAL.
pub fn power(bus: &mut Bus<'_>) -> Result<PowerData, Error> {
    let voltage = register(bus, 0x02)?;
    let shunt = register(bus, 0x01)? as i16;
    Ok(PowerData {
        voltage_v: f32::from(voltage) * 1.25e-3,
        current_a: f32::from(shunt) * 2.5e-6 / SHUNT_OHMS,
    })
}
