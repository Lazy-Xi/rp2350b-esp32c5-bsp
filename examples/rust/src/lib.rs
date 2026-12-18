#![no_std]
use rpesp::{Board, Message, Platform, Result, QUEUE_DEPTH};

unsafe extern "C" {
    fn rpesp_idle();
}

#[cfg(not(test))]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {
        core::hint::spin_loop();
    }
}

fn run() -> Result<()> {
    let mut board = Board::init()?;
    let client = board.platform() == Platform::Esp32c5;
    if client {
        board.start_push(500)?;
        board.send(&Message::new(1, 42, b"ping")?)?;
    }
    loop {
        if !client {
            board.poll()?;
        }
        if board.pending() < QUEUE_DEPTH as u32 {
            if let Some(m) = board.receive()? {
                if !client && m.kind() == 1 {
                    board.send(&Message::new(2, m.value(), m.payload())?)?;
                } else if client && m.kind() == 2 {
                    // Application receives the reply here.
                    core::hint::black_box(m.value());
                }
            }
        }
        unsafe {
            rpesp_idle();
        }
    }
}

#[no_mangle]
pub extern "C" fn rpesp_rust_main() -> i32 {
    match run() {
        Ok(()) => 0,
        Err(_) => -1,
    }
}
