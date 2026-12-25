//! Discord Rich Presence for Vodkarus over Discord's local IPC pipe.
//! `VODKARUS_DISCORD_RPC=0` turns it off; `VODKARUS_DISCORD_APP_ID` overrides the application.

use std::fs::{File, OpenOptions};
use std::io::{Read, Write};
use std::time::{Duration, SystemTime, UNIX_EPOCH};

/// Application ID from the Discord Developer Portal. Its name is what Discord shows.
const APP_ID: &str = "";
const DISCORD_INVITE: &str = "https://discord.gg/yaPw3DfcqQ";
const RELEASES: &str = "https://github.com/JulianG59/vodkarus-launcher/releases";
const RETRY: Duration = Duration::from_secs(20);

const OP_HANDSHAKE: u32 = 0;
const OP_FRAME: u32 = 1;
const OP_CLOSE: u32 = 2;

pub fn start(trainer: bool) {
    if std::env::var("VODKARUS_DISCORD_RPC").is_ok_and(|v| v.trim() == "0") {
        return;
    }
    let app_id = std::env::var("VODKARUS_DISCORD_APP_ID").unwrap_or_else(|_| APP_ID.to_owned());
    if app_id.is_empty() || !app_id.bytes().all(|b| b.is_ascii_digit()) {
        return;
    }
    let started = SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_secs());
    let _ = std::thread::Builder::new().name("discord-rpc".into()).spawn(move || {
        loop {
            match session(&app_id, started, trainer) {
                Ok(()) => tracing::debug!("discord presence closed"),
                Err(e) => tracing::debug!(error = %e, "discord presence unavailable"),
            }
            std::thread::sleep(RETRY);
        }
    });
}

/// One connection: handshake, set the activity, then hold the pipe open until Discord closes it.
fn session(app_id: &str, started: u64, trainer: bool) -> std::io::Result<()> {
    let mut pipe = connect()?;
    send(&mut pipe, OP_HANDSHAKE, &format!(r#"{{"v":1,"client_id":"{app_id}"}}"#))?;
    let (op, ready) = recv(&mut pipe)?;
    if op == OP_CLOSE || !ready.contains("\"READY\"") {
        return Err(std::io::Error::other(format!("handshake refused: {ready}")));
    }
    send(&mut pipe, OP_FRAME, &activity(std::process::id(), started, trainer))?;
    tracing::info!("discord presence on");
    loop {
        let (op, body) = recv(&mut pipe)?;
        if op == OP_CLOSE {
            return Ok(());
        }
        if body.contains("\"evt\":\"ERROR\"") {
            tracing::warn!(%body, "discord presence rejected");
        }
    }
}

fn connect() -> std::io::Result<File> {
    let mut last = std::io::Error::from(std::io::ErrorKind::NotFound);
    for i in 0..10 {
        match OpenOptions::new().read(true).write(true).open(format!(r"\\.\pipe\discord-ipc-{i}")) {
            Ok(pipe) => return Ok(pipe),
            Err(e) => last = e,
        }
    }
    Err(last)
}

fn activity(pid: u32, started: u64, trainer: bool) -> String {
    let state = if trainer { "Vodkarus trainer on" } else { "Vodkarus" };
    format!(
        concat!(
            r#"{{"cmd":"SET_ACTIVITY","nonce":"1","args":{{"pid":{pid},"activity":{{"#,
            r#""details":"Playing GTA VI","state":"{state}","timestamps":{{"start":{started}}},"#,
            r#""assets":{{"large_image":"vodkarus","large_text":"Vodkarus"}},"#,
            r#""buttons":[{{"label":"Join Discord","url":"{invite}"}},{{"label":"Get Vodkarus","url":"{releases}"}}]}}}}}}"#
        ),
        pid = pid,
        state = state,
        started = started,
        invite = DISCORD_INVITE,
        releases = RELEASES,
    )
}

fn send(pipe: &mut File, op: u32, json: &str) -> std::io::Result<()> {
    let mut frame = Vec::with_capacity(8 + json.len());
    frame.extend(op.to_le_bytes());
    frame.extend((json.len() as u32).to_le_bytes());
    frame.extend(json.as_bytes());
    pipe.write_all(&frame)
}

fn recv(pipe: &mut File) -> std::io::Result<(u32, String)> {
    let mut header = [0u8; 8];
    pipe.read_exact(&mut header)?;
    let op = u32::from_le_bytes(header[..4].try_into().unwrap());
    let len = u32::from_le_bytes(header[4..].try_into().unwrap()) as usize;
    if len > 1 << 20 {
        return Err(std::io::Error::other("oversized discord frame"));
    }
    let mut body = vec![0u8; len];
    pipe.read_exact(&mut body)?;
    Ok((op, String::from_utf8_lossy(&body).into_owned()))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn activity_is_valid_shape() {
        let a = activity(42, 1_700_000_000, true);
        assert!(a.starts_with(r#"{"cmd":"SET_ACTIVITY""#));
        assert!(a.contains(r#""pid":42"#));
        assert!(a.contains(r#""start":1700000000"#));
        assert_eq!(a.matches('{').count(), a.matches('}').count());
        assert_eq!(a.matches('[').count(), a.matches(']').count());
    }

    /// Talks to a running Discord. `VODKARUS_DISCORD_APP_ID` picks the application.
    #[test]
    #[ignore]
    fn live_handshake() {
        let id = std::env::var("VODKARUS_DISCORD_APP_ID").unwrap_or_else(|_| "1".into());
        let mut pipe = connect().expect("discord pipe");
        send(&mut pipe, OP_HANDSHAKE, &format!(r#"{{"v":1,"client_id":"{id}"}}"#)).unwrap();
        let (op, body) = recv(&mut pipe).unwrap();
        println!("op {op}: {body}");
        if op == OP_FRAME {
            send(&mut pipe, OP_FRAME, &activity(std::process::id(), 1_700_000_000, true)).unwrap();
            println!("{:?}", recv(&mut pipe).unwrap());
        }
    }
}
