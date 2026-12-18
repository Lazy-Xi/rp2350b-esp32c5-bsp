#![no_std]
pub fn crc8(data: &[u8]) -> u8 {
    let mut c = 0u8;
    for x in data {
        c ^= x;
        for _ in 0..8 {
            c = (c << 1) ^ if c & 128 != 0 { 7 } else { 0 };
        }
    }
    c
}

#[test]
fn crc8_reference_vectors() {
    assert_eq!(crc8(b""), 0);
    assert_eq!(crc8(b"123456789"), 0xf4);
}
