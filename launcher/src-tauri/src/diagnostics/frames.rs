//! How fast the game ran, from the lines the runtime writes anyway: the frame
//! rate every five seconds and the video memory every quarter of a minute.
//! The log tails keep only the last of them, or none after a long error.
use std::fmt::Write as _;

/// A day of play. A longer one keeps its first day.
const MOST: usize = 24 * 60 * 12;
/// Menus and loading screens draw next to nothing and run at any rate.
const LEAST_DRAWS: u32 = 1000;
/// Parts a session is shown in, and the five-second steps of the shortest.
const PARTS: usize = 12;
const LEAST_STEPS: usize = 12;
const LAST: usize = 12;

#[derive(Clone, Default)]
pub(super) struct Frames {
    attempt: u32,
    /// Tenths of a frame per second: real frames, none that frame generation adds.
    rates: Vec<u16>,
    /// Megabytes the runtime's pools held, with the number of rates before each.
    memory: Vec<(usize, u32)>,
}

/// `61.2 fps, ... 5132 draws/frame` as tenths and draws.
fn rate(text: &str) -> Option<(u16, u32)> {
    let (_, line) = text.split_once(" larp_gpu::host: ")?;
    let (fps, rest) = line.split_once(" fps, ")?;
    let fps: f32 = fps.trim().parse().ok()?;
    let draws = rest.split_once(" draws/frame")?.0.rsplit(' ').next()?.parse().ok()?;
    (0.0..6000.0).contains(&fps).then_some(((fps * 10.0).round() as u16, draws))
}

/// `card memory summary pools=Streamed 1134, Textures 947 idle_lowered=0` added up.
fn pools(text: &str) -> Option<u32> {
    let (_, line) = text.split_once(" card memory summary pools=")?;
    let pools = line.split_once('=').map_or(line, |(pools, _)| pools);
    let mut all = 0u32;
    for pool in pools.split(", ") {
        all = all.checked_add(pool.split_whitespace().nth(1)?.parse().ok()?)?;
    }
    (all > 0).then_some(all)
}

fn mean(rates: &[u16]) -> f32 {
    rates.iter().map(|&r| f32::from(r)).sum::<f32>() / rates.len().max(1) as f32 / 10.0
}

impl Frames {
    pub(super) fn record(&mut self, attempt: u32, text: &str) {
        let (rate, pools) = (rate(text), pools(text));
        if rate.is_none() && pools.is_none() {
            return;
        }
        if attempt != self.attempt {
            *self = Self { attempt, ..Self::default() };
        }
        if let Some((rate, draws)) = rate
            && draws >= LEAST_DRAWS
            && self.rates.len() < MOST
        {
            self.rates.push(rate);
        }
        if let Some(pools) = pools
            && !self.rates.is_empty()
            && self.memory.len() < MOST
        {
            self.memory.push((self.rates.len() - 1, pools));
        }
    }

    pub(super) fn append(&self, report: &mut String) {
        let n = self.rates.len();
        if n == 0 {
            return;
        }
        let mut sorted = self.rates.clone();
        sorted.sort_unstable();
        let at = |part: usize| f32::from(sorted[(n - 1) * part / 100]) / 10.0;
        let _ = writeln!(
            report,
            "Frame rate, attempt #{} (real frames, without menus, in steps of 5 seconds): {:.1} min, average {:.1}, \
             median {:.1}, slowest 5% below {:.1}, lowest {:.1}",
            self.attempt,
            n as f32 / 12.0,
            mean(&self.rates),
            at(50),
            at(5),
            at(0),
        );
        let steps = n.div_ceil(PARTS).max(LEAST_STEPS);
        let _ = write!(report, "  Every {:.1} min:", steps as f32 / 12.0);
        for part in self.rates.chunks(steps) {
            let _ = write!(report, " {:.0}", mean(part));
        }
        let _ = write!(report, "\n  Last minute:");
        for &rate in &self.rates[n.saturating_sub(LAST)..] {
            let _ = write!(report, " {:.0}", f32::from(rate) / 10.0);
        }
        report.push('\n');
        let Some(peak) = self.memory.iter().map(|m| m.1).max() else { return };
        let _ = write!(report, "  Video memory in our pools (GB), peak {:.1}, highest of each part:", f64::from(peak) / 1024.0);
        for part in 0..n.div_ceil(steps) {
            let held = self.memory.iter().filter(|m| m.0 / steps == part).map(|m| m.1).max();
            let _ = match held {
                Some(held) => write!(report, " {:.1}", f64::from(held) / 1024.0),
                None => write!(report, " -"),
            };
        }
        report.push('\n');
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn line(fps: f32, draws: u32) -> String {
        format!(
            "2026-12-26T17:33:41.057463Z  INFO larp_gpu::host: {fps:.1} fps, 15.0 ms/frame (2.8 ms preparing: copies 0.1 ms \
             0.1 MB; 0.0 ms on the GPU; 0.0 ms copying back 0.0 MB), {draws} draws/frame; dropped per frame: 0 without a \
             host pipeline (0 being made), 0 indirect executions; card_copies=27.5/frame card_barriers=55.0/frame"
        )
    }

    fn memory(mb: u32) -> String {
        format!(
            "2026-12-26T17:33:41.250658Z  INFO larp_gpu::cardmem: card memory summary pools=Streamed {mb}, Textures 24, \
             RayTracing 0 idle_lowered=0 idle_raised=0 idle_max_us=0 host_textures_mb=19"
        )
    }

    fn text(frames: &Frames) -> String {
        let mut text = String::new();
        frames.append(&mut text);
        text
    }

    #[test]
    fn a_session_is_summed_up_without_its_menus() {
        let mut frames = Frames::default();
        assert_eq!(text(&frames), "");
        frames.record(1, &line(120.0, 1));
        frames.record(1, &memory(500));
        assert_eq!(text(&frames), "", "a menu alone says nothing");
        for i in 0..24 {
            frames.record(1, &line(if i < 12 { 60.0 } else { 30.0 }, 5132));
            frames.record(1, &memory(if i < 12 { 1000 } else { 4072 }));
            frames.record(1, "larp: first-chance exception 0xc0000005");
        }
        assert_eq!(
            text(&frames),
            "Frame rate, attempt #1 (real frames, without menus, in steps of 5 seconds): 2.0 min, average 45.0, \
             median 30.0, slowest 5% below 30.0, lowest 30.0\n  Every 1.0 min: 60 30\n  \
             Last minute: 30 30 30 30 30 30 30 30 30 30 30 30\n  \
             Video memory in our pools (GB), peak 4.0, highest of each part: 1.0 4.0\n"
        );
    }

    #[test]
    fn a_new_attempt_starts_over_and_a_long_one_stays_short() {
        let mut frames = Frames::default();
        frames.record(1, &line(20.0, 5000));
        for _ in 0..MOST + 100 {
            frames.record(2, &line(61.2, 5000));
        }
        let long = text(&frames);
        assert!(long.contains("attempt #2") && long.contains("average 61.2") && long.contains("lowest 61.2"), "{long}");
        assert_eq!(frames.rates.len(), MOST);
        assert_eq!(long.lines().nth(1).unwrap().split_whitespace().count(), 3 + PARTS);
        assert!(long.len() < 1024);
        // Without a reading of the memory its line is left out.
        assert_eq!(long.lines().count(), 3);
    }

    #[test]
    fn other_lines_are_no_frame_rates() {
        for other in [
            "",
            "61.0 fps, 5000 draws/frame",
            " larp_gpu::host: many fps, 5000 draws/frame",
            " larp_gpu::host: 61.0 fps, no draws/frame",
            " larp_gpu::host: -1.0 fps, 5000 draws/frame",
            " larp_gpu::host: NaN fps, 5000 draws/frame",
            " larp_gpu::frame: frame interval: applied fps=60",
        ] {
            assert_eq!(rate(other), None, "{other}");
        }
        assert_eq!(pools(" card memory summary pools= idle_lowered=0"), None);
        assert_eq!(pools(&memory(1000)), Some(1024));
    }
}
