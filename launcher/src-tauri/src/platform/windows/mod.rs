pub(crate) mod lease;
pub(crate) mod instance;
pub(crate) mod shortcut;
mod desktop;
pub(crate) mod dll_search;
pub(crate) use desktop::{open, startup_error, startup_message};
pub(crate) mod checks;
mod approval;
mod driver_cache;
mod dxr;
mod launch;
mod pagefile;
pub(crate) mod review;
pub(crate) use review::{apply as setup_apply, preview as setup_preview};
mod paths;
mod profile;
pub(crate) use launch::*;
pub(crate) use profile::*;
mod display;
mod hardware;
pub(crate) use display::{displays, primary_display};
pub(crate) use hardware::{ask_resizable_bar, detect};
pub(crate) use paths::*;

use crate::config::Config;
use anyhow::Result;
use std::path::Path;
/// See [`checks::recorded_crash`].
pub(crate) fn recorded_crash() -> Option<(String, u64)> {
    checks::recorded_crash("vodkarus.exe")
}

/// Windows logged CPU or RAM hardware errors (WHEA-Logger) in the last day.
pub(crate) fn recent_hardware_errors() -> bool {
    checks::whea_errors(24).is_some_and(|n| n > 0)
}

pub(crate) fn ready(_: &Path) -> Result<()> {
    Ok(())
}
pub(crate) fn accept(_: &Path, _: bool) -> Result<Config> {
    anyhow::bail!("Linux settings import is unavailable")
}
pub(crate) fn dry_check(_: Config) -> Result<String> {
    anyhow::bail!("Linux setup is unavailable")
}
pub(crate) fn install_compiler(_: bool) -> Result<String> {
    anyhow::bail!("Linux compiler setup is unavailable")
}
pub(crate) fn host_facts(_: &Path, _: &Config, facts: super::Capabilities) -> super::Capabilities {
    facts
}
