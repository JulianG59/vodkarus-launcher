//! Reports a player agreed to send. They go to a small relay (`relay/` in the
//! repository), which passes them on to the developers' private channel: the
//! channel's address never is in the launcher, where anyone could read it.
//!
//! The page sends exactly the text it showed or could show the player, built
//! and scrubbed by [`crate::diagnostics`]. Nothing here runs on its own.
use reqwest::StatusCode;
use serde::Deserialize;
use std::time::Duration;

/// Where the relay is. A build without it offers no reports at all.
const RELAY: Option<&str> = option_env!("VODKA_REPORT_URL");
/// More than any report has ([`crate::diagnostics::REPORT_BYTES`]).
const MOST_BYTES: usize = 64 * 1024;
const MOST_NOTE_CHARS: usize = 500;

fn relay(url: Option<&str>) -> Option<reqwest::Url> {
    let url = reqwest::Url::parse(url?.trim()).ok()?;
    (url.scheme() == "https" && url.host_str().is_some() && url.username().is_empty() && url.password().is_none())
        .then_some(url)
}

/// Whether this build can send reports.
pub(crate) fn available() -> bool {
    relay(RELAY).is_some()
}

#[derive(Deserialize)]
struct Received {
    id: String,
}

/// The number the relay gave the report: shown to the player, so nothing but
/// a short plain one is taken.
fn number(received: &[u8]) -> Option<String> {
    let id = serde_json::from_slice::<Received>(received).ok()?.id;
    ((4..=16).contains(&id.len()) && id.bytes().all(|b| b.is_ascii_alphanumeric())).then_some(id)
}

fn body(kind: &str, note: &str, report: &str) -> Option<serde_json::Value> {
    if !matches!(kind, "crash" | "manual") || report.trim().is_empty() || report.len() > MOST_BYTES {
        return None;
    }
    let note: String = note.trim().chars().filter(|c| !c.is_control() || *c == '\n').take(MOST_NOTE_CHARS).collect();
    Some(serde_json::json!({
        "kind": kind, "version": crate::updater::CURRENT_VERSION, "note": note, "report": report,
    }))
}

/// Sends one report and returns its number. The errors are codes the page translates.
#[tauri::command]
pub(crate) async fn send_report(kind: String, note: String, report: String) -> Result<String, &'static str> {
    const FAILED: &str = "report-failed";
    let url = relay(RELAY).ok_or(FAILED)?;
    let body = body(&kind, &note, &report).ok_or(FAILED)?;
    let client = reqwest::Client::builder()
        .https_only(true)
        .redirect(reqwest::redirect::Policy::none())
        .connect_timeout(Duration::from_secs(10))
        .timeout(Duration::from_secs(30))
        .user_agent(concat!("Vodkarus-Launcher/", env!("CARGO_PKG_VERSION")))
        .build()
        .map_err(|_| FAILED)?;
    let reply = client
        .post(url)
        .header(reqwest::header::CONTENT_TYPE, "application/json")
        .body(body.to_string())
        .send()
        .await
        .map_err(|_| FAILED)?;
    match reply.status() {
        StatusCode::OK => {
            let bytes = reply.bytes().await.map_err(|_| FAILED)?;
            number(&bytes).ok_or(FAILED)
        }
        StatusCode::TOO_MANY_REQUESTS => Err("report-busy"),
        _ => Err(FAILED),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_an_https_relay_without_a_sign_in_turns_reports_on() {
        for url in [None, Some(""), Some("http://relay.example/"), Some("https://a:b@relay.example/"), Some("relay.example")] {
            assert!(relay(url).is_none(), "{url:?}");
        }
        assert!(relay(Some(" https://relay.example/report ")).is_some());
    }

    #[test]
    fn a_report_keeps_its_text_and_bounds_the_note() {
        let note = format!(" a\u{7}b\n{}", "é".repeat(600));
        let sent = body("manual", &note, "Vodkarus diagnostics\nline").unwrap();
        assert_eq!(sent["report"], "Vodkarus diagnostics\nline");
        assert_eq!(sent["note"].as_str().unwrap().chars().count(), MOST_NOTE_CHARS);
        assert!(sent["note"].as_str().unwrap().starts_with("ab\né"));
        assert!(body("other", "", "text").is_none());
        assert!(body("crash", "", " \n").is_none());
        assert!(body("crash", "", &"x".repeat(MOST_BYTES + 1)).is_none());
        assert!(crate::diagnostics::REPORT_BYTES < MOST_BYTES);
    }

    #[test]
    fn only_a_plain_number_is_shown() {
        assert_eq!(number(br#"{"id":"K7QX2M"}"#).as_deref(), Some("K7QX2M"));
        for bad in [&br#"{"id":"<b>1234</b>"}"#[..], br#"{"id":"abc"}"#, br#"{"id":"12345678901234567"}"#, b"{}", b"ok"] {
            assert!(number(bad).is_none());
        }
    }
}
