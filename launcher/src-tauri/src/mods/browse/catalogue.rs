//! The list of mods: Portwatch's public catalogue. It names repositories. The
//! files themselves always come from the author's own GitHub release.
use std::{
    fs,
    io::Read,
    path::Path,
    time::{Duration, SystemTime},
};

use anyhow::{Context, Result, ensure};
use serde::{Deserialize, Serialize};

const URL: &str = "https://portwatch-vi.xyz/data/mods.json";
const CACHE: &str = "mod-catalogue.json";
const LIMIT: u64 = 16 * 1024 * 1024;
const FRESH: Duration = Duration::from_secs(10 * 60);

#[derive(Deserialize)]
struct Raw {
    /// Read one by one, so that a single odd entry does not hide the others.
    mods: Vec<serde_json::Value>,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct RawMod {
    id: String,
    name: String,
    repo: String,
    category: String,
    #[serde(default)]
    likes: u32,
    #[serde(default)]
    works: Vec<Work>,
    #[serde(default)]
    hidden: bool,
    #[serde(default)]
    forge: Option<String>,
    #[serde(default)]
    listed_at: String,
    #[serde(default)]
    gh: Option<GitHub>,
}

#[derive(Deserialize)]
struct Work {
    yes: u32,
    n: u32,
}

#[derive(Deserialize)]
struct GitHub {
    #[serde(default)]
    description: Option<String>,
    #[serde(default)]
    lead: Option<String>,
    #[serde(default)]
    image: Option<String>,
    #[serde(default)]
    avatar: Option<String>,
    #[serde(default)]
    licence: Option<String>,
    #[serde(default)]
    archived: bool,
    #[serde(default)]
    release: Option<RawRelease>,
}

#[derive(Deserialize)]
struct RawRelease {
    tag: String,
    #[serde(default)]
    at: String,
}

#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Listing {
    pub id: String,
    pub name: String,
    pub repo: String,
    category: String,
    likes: u32,
    /// Reports from players of every PC build.
    works: u32,
    tested: u32,
    summary: String,
    /// The first picture of the mod's page, or empty.
    image: String,
    /// The author's picture, or empty.
    logo: String,
    licence: String,
    archived: bool,
    listed_at: String,
    pub tag: String,
    released_at: String,
}

fn short(text: &str, limit: usize) -> String {
    let text = text.split_whitespace().collect::<Vec<_>>().join(" ");
    if text.chars().count() <= limit { text } else { text.chars().take(limit).chain(['…']).collect() }
}

/// Pictures only come from GitHub, like the mods. The page allows the same hosts.
fn picture(url: Option<String>) -> String {
    const HOSTS: [&str; 3] =
        ["https://raw.githubusercontent.com/", "https://avatars.githubusercontent.com/", "https://github.com/user-attachments/"];
    url.filter(|url| url.len() <= 1000 && HOSTS.iter().any(|host| url.starts_with(host))).unwrap_or_default()
}

/// Only mods this launcher can fetch: on GitHub, with a release.
pub(super) fn parse(bytes: &[u8]) -> Result<Vec<Listing>> {
    let raw: Raw = serde_json::from_slice(bytes).context("Reading the mod list")?;
    let mut mods: Vec<Listing> = Vec::new();
    for entry in raw.mods {
        let Ok(entry) = serde_json::from_value::<RawMod>(entry) else { continue };
        let Some(github) = entry.gh else { continue };
        let Some(release) = github.release else { continue };
        if entry.hidden
            || entry.forge.is_some()
            || entry.category == "launchers"
            // The launcher brings the version of this loader it was tested with.
            || entry.repo.eq_ignore_ascii_case("letilav0/VISE")
            || entry.id.is_empty()
            || !super::super::updates::github_repo(&entry.repo)
            || mods.iter().any(|other| other.id == entry.id)
        {
            continue;
        }
        mods.push(Listing {
            id: entry.id,
            name: short(&entry.name, 80),
            repo: entry.repo,
            category: entry.category,
            likes: entry.likes,
            works: entry.works.iter().fold(0, |sum, work| sum.saturating_add(work.yes)),
            tested: entry.works.iter().fold(0, |sum, work| sum.saturating_add(work.n)),
            summary: short(github.description.or(github.lead).as_deref().unwrap_or_default(), 280),
            image: picture(github.image),
            logo: picture(github.avatar),
            licence: short(github.licence.as_deref().unwrap_or_default(), 40),
            archived: github.archived,
            listed_at: entry.listed_at,
            tag: release.tag,
            released_at: release.at,
        });
    }
    ensure!(!mods.is_empty(), "The mod list is empty");
    Ok(mods)
}

fn fetch() -> Result<Vec<u8>> {
    let response = reqwest::blocking::Client::builder()
        .https_only(true)
        .referer(false)
        .redirect(reqwest::redirect::Policy::none())
        .connect_timeout(Duration::from_secs(8))
        .timeout(Duration::from_secs(30))
        .user_agent(concat!("Vodkarus-Launcher/", env!("CARGO_PKG_VERSION")))
        .build()?
        .get(URL)
        .send()?
        .error_for_status()?;
    let mut bytes = Vec::new();
    response.take(LIMIT + 1).read_to_end(&mut bytes)?;
    ensure!(bytes.len() as u64 <= LIMIT, "The mod list is too large");
    Ok(bytes)
}

/// The list, and whether it is an older copy because the site is unreachable.
pub(super) fn load(base: &Path, refresh: bool) -> Result<(Vec<Listing>, bool)> {
    let cache = base.join(CACHE);
    let saved = || -> Option<Vec<Listing>> {
        parse(&super::super::read_optional(&cache, LIMIT).ok()??).ok()
    };
    let fresh = fs::metadata(&cache)
        .and_then(|meta| meta.modified())
        .is_ok_and(|time| SystemTime::now().duration_since(time).is_ok_and(|age| age < FRESH));
    // An earlier version saved the list without Mango Menu.
    let whole = |mods: &Vec<Listing>| mods.iter().any(|entry| super::menus::is_mango(&entry.repo));
    if fresh && !refresh && let Some(mods) = saved().filter(whole) {
        return Ok((mods, false));
    }
    let complete = |bytes| {
        let old = super::super::read_optional(&cache, LIMIT).ok().flatten();
        super::menus::list_mango(bytes, old.as_deref(), super::release)
    };
    match fetch().map(complete).and_then(|bytes| Ok((parse(&bytes)?, bytes))) {
        Ok((mods, bytes)) => {
            // Without the copy, the next start only has to ask again.
            let _ = crate::settings::atomic_write(&cache, &bytes);
            Ok((mods, false))
        }
        Err(error) => saved().map(|mods| (mods, true)).ok_or(error).context("Cannot reach the mod list."),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_mods_with_a_github_release_are_listed() {
        let release = r#""gh":{"release":{"tag":"v1","at":""},"description":" two \n lines "}"#;
        let json = format!(
            r#"{{"mods":[
                {{"id":"a","name":"A","repo":"o/a","category":"fun","works":[{{"yes":2,"n":3}},{{"yes":1,"n":1}}],{release}}},
                {{"id":"a","name":"Again","repo":"o/a","category":"fun",{release}}},
                {{"id":"b","name":"B","repo":"o/b","category":"fun","hidden":true,{release}}},
                {{"id":"c","name":"C","repo":"o/c","category":"fun","forge":"gitlab",{release}}},
                {{"id":"d","name":"D","repo":"o/d","category":"launchers",{release}}},
                {{"id":"e","name":"E","repo":"https://evil.example/x","category":"fun",{release}}},
                {{"id":"f","name":"F","repo":"o/f","category":"fun","gh":{{}}}},
                {{"id":"g","name":"VISE","repo":"letilav0/VISE","category":"hooks",{release}}},
                {{"id":7}}
            ]}}"#
        );
        let mods = parse(json.as_bytes()).unwrap();
        assert_eq!(mods.len(), 1);
        assert_eq!((mods[0].works, mods[0].tested, mods[0].summary.as_str()), (3, 4, "two lines"));
        assert!(parse(b"{\"mods\":[]}").is_err());
    }

    #[test]
    fn pictures_only_come_from_github() {
        let kept = |url: &str| !picture(Some(url.into())).is_empty();
        assert!(kept("https://raw.githubusercontent.com/o/a/main/banner.png"));
        assert!(kept("https://avatars.githubusercontent.com/u/1?v=4"));
        assert!(!kept("https://raw.githubusercontent.com.evil.example/a.png"));
        assert!(!kept("http://avatars.githubusercontent.com/u/1"));
        assert!(!kept("https://github.com/o/a/raw/main/a.png"));
        assert!(picture(None).is_empty());
    }

    #[test]
    fn a_saved_list_is_used_while_it_is_fresh() {
        let temp = tempfile::tempdir().unwrap();
        let json = br#"{"mods":[{"id":"a","name":"A","repo":"Lorkydey/MangoMenu","category":"menus","gh":{"release":{"tag":"v1"}}}]}"#;
        fs::write(temp.path().join(CACHE), json).unwrap();
        let (mods, old) = load(temp.path(), false).unwrap();
        assert!(mods.len() == 1 && !old);
    }
}
