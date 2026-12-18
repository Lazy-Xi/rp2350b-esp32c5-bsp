#pragma once

// Copy this file into your application and use it in both CMake builds.
constexpr cfg::Options rpesp_config(cfg::Options o) {
    o.rs485 = false;
    o.relays = false;
    o.reuse_disabled_gpio = true; // Disconnect the modules before reusing GP12-14 and GP20-27.
    o.i2c_hz = 400000;
    // o.hub_cs = {7,6,9,15}; // Override only if the wiring or logical slot order changes.
    // o.parity = cfg::Parity::even;
    // o.stop_bits = 1;
    return o;
}
