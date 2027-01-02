use core::{cell::Cell, fmt::Write};
use critical_section::Mutex;
use embassy_net::{Stack, tcp::TcpSocket};
use embassy_time::{Duration, with_timeout};
use embedded_io_async::Write as _;
use heapless::String;
use rp2350b_esp32c5_bsp::{data, gpio::i2c::Bus};

#[derive(Clone, Copy)]
enum Reading {
    Valid(data::PowerData),
    Fault(&'static str),
}

static LATEST: Mutex<Cell<Reading>> = Mutex::new(Cell::new(Reading::Fault("starting")));

impl Reading {
    fn status(self) -> &'static str {
        match self {
            Self::Valid(_) => "ok",
            Self::Fault(status) => status,
        }
    }
}

pub fn sample(bus: &mut Bus<'_>) {
    let (reading, error) = match data::power_monitor_present(bus) {
        Err(e) => (Reading::Fault("probe_error"), Some(e)),
        Ok(false) => (Reading::Fault("wrong_id"), None),
        Ok(true) => match data::power(bus) {
            Ok(m) => (Reading::Valid(m), None),
            Err(e) => (Reading::Fault("read_error"), Some(e)),
        },
    };
    let previous = critical_section::with(|cs| LATEST.borrow(cs).replace(reading));
    let status = reading.status();
    if status != previous.status() {
        esp_println::println!("INA226 0x40: {status}, I2C error: {error:?}");
    }
}

fn json() -> String<192> {
    let mut body = String::new();
    match critical_section::with(|cs| LATEST.borrow(cs).get()) {
        Reading::Valid(m) => write!(
            body,
            r#"{{"status":"ok","voltage_v":{:.3},"current_a":{:.4},"power_w":{:.3}}}"#,
            m.voltage_v,
            m.current_a,
            m.power_w()
        ),
        Reading::Fault(status) => write!(
            body,
            r#"{{"status":"{status}","voltage_v":null,"current_a":null,"power_w":null}}"#
        ),
    }
    .unwrap();
    body
}

pub fn start(spawner: embassy_executor::Spawner, stacks: [Stack<'static>; 2]) {
    use static_cell::ConstStaticCell;
    static BUFFERS: ConstStaticCell<[[[u8; 5120]; 2]; 2]> =
        ConstStaticCell::new([[[0; 5120]; 2]; 2]);
    for (stack, pair) in stacks.into_iter().zip(BUFFERS.take()) {
        for buffer in pair {
            spawner.spawn(serve(stack, buffer).unwrap());
        }
    }
}

#[embassy_executor::task(pool_size = 4)]
async fn serve(stack: Stack<'static>, buffer: &'static mut [u8]) {
    let (rx, rest) = buffer.split_at_mut(1536);
    let (tx, request) = rest.split_at_mut(1536);
    let mut socket = TcpSocket::new(stack, rx, tx);
    loop {
        if socket.accept(80).await.is_ok() {
            let _ = with_timeout(Duration::from_secs(5), respond(&mut socket, request)).await;
        }
        socket.abort();
    }
}

async fn respond(
    socket: &mut TcpSocket<'_>,
    request: &mut [u8],
) -> Result<(), embassy_net::tcp::Error> {
    let mut used = 0;
    while used < request.len() {
        let n = socket.read(&mut request[used..]).await?;
        if n == 0 {
            return Ok(());
        }
        let start = used.saturating_sub(3);
        used += n;
        if request[start..used].windows(4).any(|w| w == b"\r\n\r\n") {
            break;
        }
    }
    let request = &request[..used];
    let payload;
    let (status, mime, body) = if request.starts_with(b"GET / HTTP/") {
        ("200 OK", "text/html", include_str!("index.html"))
    } else if request.starts_with(b"GET /api/power HTTP/") {
        payload = json();
        ("200 OK", "application/json", payload.as_str())
    } else {
        ("404 Not Found", "text/plain", "Not Found")
    };
    send(socket, status, mime, body).await
}

async fn send(
    socket: &mut TcpSocket<'_>,
    status: &str,
    mime: &str,
    body: &str,
) -> Result<(), embassy_net::tcp::Error> {
    let mut header = String::<160>::new();
    write!(header, "HTTP/1.1 {status}\r\nContent-Type: {mime}; charset=utf-8\r\nContent-Length: {}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", body.len()).unwrap();
    socket.write_all(header.as_bytes()).await?;
    socket.write_all(body.as_bytes()).await?;
    socket.close();
    socket.flush().await
}
