//! The INA226 and connectors J7/J8 share this bus with external pull-ups.

use esp_hal::{
    Blocking,
    i2c::master::{Config, ConfigError, I2c},
    peripherals::{GPIO4, GPIO5, I2C0},
};

pub type Bus<'d> = I2c<'d, Blocking>;

pub fn init<'d>(
    controller: I2C0<'d>,
    sda: GPIO4<'d>,
    scl: GPIO5<'d>,
) -> Result<Bus<'d>, ConfigError> {
    Ok(I2c::new(controller, Config::default())?
        .with_sda(sda)
        .with_scl(scl))
}
