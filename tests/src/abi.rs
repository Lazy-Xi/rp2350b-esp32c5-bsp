#![no_std]
use rpesp::{Board, Error, Message, Platform, Result};

#[cfg(not(test))]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe extern "C" {
        fn abort() -> !;
    }
    unsafe { abort() }
}

unsafe extern "C" {
    fn mock_reply();
}

fn roundtrip() -> Result<bool> {
    let mut board = Board::init()?;
    if board.platform() != Platform::Esp32c5 || !matches!(Board::init(), Err(Error::State)) {
        return Ok(false);
    }
    let caps = board.capabilities()?;
    if caps.version != 2 || caps.max_transfer != 32 || board.receive()?.is_some() {
        return Ok(false);
    }
    board.recover()?;
    board.send(&Message::new(100, 0x1234, b"rust")?)?;
    board.poll()?;
    unsafe { mock_reply() };
    board.poll()?;
    let Some(msg) = board.receive()? else {
        return Ok(false);
    };
    board.poll()?;
    Ok(msg.kind() == 101
        && msg.value() == 0x1234
        && msg.payload() == b"rust"
        && board.stats()?.connected != 0
        && board.pending() == 0)
}

#[no_mangle]
pub extern "C" fn rust_roundtrip() -> i32 {
    if matches!(roundtrip(), Ok(true)) {
        0
    } else {
        1
    }
}
