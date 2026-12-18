#pragma once

constexpr cfg::Options rpesp_config(cfg::Options o) {
    o.rp_i2c = false;
    o.auto_init = false;
    o.parity = cfg::Parity::even;
    o.stop_bits = 2;
    return o;
}
