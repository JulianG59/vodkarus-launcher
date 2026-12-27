//! What a crash or a freeze says about itself: the exception with its frames,
//! the stacks of all threads and what the shader builders wait for. A stack
//! dump is far longer than the log tails, which would keep only its end.
use std::collections::BTreeSet;
use std::fmt::Write as _;

/// For each kind, the most a report shows.
const CRASH_BYTES: usize = 4 * 1024;
const STACKS_BYTES: usize = 7 * 1024;
const WAIT_BYTES: usize = 1024;
/// Lines of other threads that may come between those of a dump.
const MOST_BETWEEN: usize = 16;

#[derive(Clone, Copy, PartialEq)]
enum Part {
    Crash,
    Stacks,
}

#[derive(Clone, Default)]
pub(super) struct Evidence {
    attempt: u32,
    crash: String,
    /// The crash is one nothing handled, not a first-chance report.
    unhandled: bool,
    waits: Vec<String>,
    stacks: Option<Stacks>,
    open: Option<(Part, usize)>,
}

/// One line per thread: those inside a driver or another program first.
#[derive(Clone, Default)]
struct Stacks {
    head: String,
    thread: Option<(String, String)>,
    seen: BTreeSet<String>,
    foreign: String,
    ours: String,
    repeated: usize,
}

impl Stacks {
    fn line(&mut self, line: &str) {
        if line.starts_with("thread ") {
            self.end_thread();
            // Its start address and priority are left out.
            let name = line.split(" start ").next().unwrap_or(line);
            self.thread = Some((name.to_owned(), String::new()));
        } else if let Some(frame) = frame(line)
            && let Some((_, frames)) = &mut self.thread
        {
            let _ = write!(frames, " {frame}");
        }
    }

    fn end_thread(&mut self) {
        let Some((name, frames)) = self.thread.take() else { return };
        if !self.seen.insert(frames.clone()) {
            self.repeated += 1;
            return;
        }
        let known = ["ntdll+", "KERNELBASE+", "KERNEL32+", "win32u+", "USER32+", "ucrtbase+", "vodkarus+", "larp-image"];
        let foreign = frames.split_whitespace().any(|f| !known.iter().any(|k| f.starts_with(k)));
        let lines = if foreign { &mut self.foreign } else { &mut self.ours };
        if lines.len() < STACKS_BYTES {
            let _ = writeln!(lines, "{name}:{frames}");
        }
    }

    fn text(&self) -> String {
        let mut all = self.clone();
        all.end_thread();
        format!("{}\n({} threads with a stack shown for another)\n{}{}", all.head, all.repeated, all.foreign, all.ours)
    }
}

/// `#3  nvwgf2umx.dll+0x460b97` as `nvwgf2umx+460b97`.
fn frame(line: &str) -> Option<String> {
    let (number, at) = line.strip_prefix('#')?.split_once(' ')?;
    number.parse::<u32>().ok()?;
    Some(at.trim().replacen(".dll+0x", "+", 1).replacen(".exe+0x", "+", 1))
}

impl Evidence {
    pub(super) fn record(&mut self, attempt: u32, text: &str) {
        let unhandled = text.starts_with("larp: unhandled exception ")
            || (text.starts_with("thread '") && (text.contains("overflowed its stack") || text.contains("panicked at ")));
        let crash = unhandled || text.starts_with("larp: first-chance exception ");
        let stacks = text.starts_with("larp: stacks of ");
        let wait = text.contains(" larp_gpu::stall: stall: ") || text.contains(": pipelines: no progress for ");
        if (crash || stacks || wait) && attempt != self.attempt {
            *self = Self { attempt, ..Self::default() };
        }
        if crash {
            // The crash reporter can fault after the crash itself.
            self.open = None;
            if self.crash.is_empty() || (unhandled && !self.unhandled) {
                self.crash = format!("{text}\n");
                self.unhandled = unhandled;
                self.open = Some((Part::Crash, 0));
            }
        } else if stacks {
            self.open = None;
            if self.stacks.is_none() {
                self.stacks = Some(Stacks { head: text.to_owned(), ..Stacks::default() });
                self.open = Some((Part::Stacks, 0));
            }
        } else if wait {
            if self.waits.len() < 3 {
                self.waits.push(text[..text.floor_char_boundary(WAIT_BYTES)].to_owned());
            }
        } else if let Some((part, between)) = self.open.filter(|_| attempt == self.attempt) {
            let line = text.trim();
            if part == Part::Crash && between == 0 && self.crash.ends_with(":\n") && self.crash.lines().count() == 1 {
                // What a panic says is on the line below it.
                let _ = writeln!(self.crash, "  {line}");
                self.open = Some((part, 1));
                return;
            }
            if !text.starts_with("  ") {
                self.open = (between < MOST_BETWEEN).then_some((part, between + 1));
                return;
            }
            self.open = Some((part, 0));
            if part == Part::Crash {
                if self.crash.len() + line.len() < CRASH_BYTES {
                    let _ = writeln!(self.crash, "  {line}");
                }
            } else if let Some(stacks) = &mut self.stacks {
                stacks.line(line);
            }
        }
    }

    /// Whole lines, each kind within its own limit.
    pub(super) fn append(&self, report: &mut String, scrub: impl Fn(&str) -> String) {
        let stacks = self.stacks.as_ref().map(Stacks::text).unwrap_or_default();
        let parts = [(self.crash.as_str(), CRASH_BYTES), (&self.waits.join("\n"), 3 * WAIT_BYTES), (&stacks, STACKS_BYTES)];
        if parts.iter().all(|(text, _)| text.is_empty()) {
            return;
        }
        let _ = writeln!(report, "\nFailure details (attempt #{})", self.attempt);
        for (text, most) in parts {
            let mut left = most;
            for line in text.lines().map(&scrub) {
                if line.len() + 1 > left {
                    break;
                }
                left -= line.len() + 1;
                let _ = writeln!(report, "{line}");
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn shown(evidence: &Evidence) -> String {
        let mut text = String::new();
        evidence.append(&mut text, str::to_owned);
        text
    }

    #[test]
    fn a_crash_keeps_its_frames_and_a_later_one_does_not_replace_it() {
        let mut kept = Evidence::default();
        assert!(shown(&kept).is_empty());
        kept.record(2, "larp: first-chance exception 0xc0000005 at nvwgf2umx.dll+0x1");
        kept.record(2, "  rax 0x1");
        kept.record(2, "larp: unhandled exception 0xc0000005 at nvwgf2umx.dll+0xb1722c");
        kept.record(2, "  rax 0x0");
        for i in 0..33 {
            kept.record(2, &format!("  #{i:<2} nvwgf2umx.dll+{i:#x}"));
            kept.record(2, "2026-12-26T00:00:00Z  INFO title: something between");
        }
        kept.record(2, "larp: first-chance exception 0xc0000005 at other.dll+0x2");
        kept.record(2, "  rax 0x7");
        let text = shown(&kept);
        assert!(text.starts_with("\nFailure details (attempt #2)\nlarp: unhandled exception"), "{text}");
        assert!(text.contains("#0  nvwgf2umx.dll+0x0\n") && text.contains("#32 nvwgf2umx.dll+0x20\n"), "{text}");
        assert!(!text.contains("something") && !text.contains("rax 0x7") && !text.contains("rax 0x1"), "{text}");
    }

    #[test]
    fn stacks_are_one_line_a_thread_with_the_driver_first_and_repeats_counted() {
        let mut kept = Evidence::default();
        let wait = "2026-12-26T00:00:19Z  WARN larp_gpu::pipeline::make: pipelines: no progress for 30 seconds waiting=9";
        for _ in 0..9 {
            kept.record(1, wait);
        }
        kept.record(1, "larp: stacks of 300 threads");
        for i in 0..299 {
            kept.record(1, &format!("  thread {i} \"idle\" start ntdll.dll+0x1 priority 8 (base 0)"));
            kept.record(1, &format!("    #0  ntdll.dll+{:#x}", if i < 200 { 7 } else { i }));
            kept.record(1, "    #1  vodkarus.exe+0x10cee5b");
        }
        kept.record(1, "  thread 27188 \"larp-pso-1\" start vodkarus.exe+0x1 priority 8 (base 0)");
        kept.record(1, "    #0  ntdll.dll+0x9");
        kept.record(1, "    #1  nvwgf2umx.dll+0x460b97");
        let text = shown(&kept);
        assert_eq!(text.matches("no progress").count(), 3);
        assert!(text.contains("(199 threads with a stack shown for another)\nthread 27188 \"larp-pso-1\": ntdll+9 nvwgf2umx+460b97\nthread 0 \"idle\": ntdll+7 vodkarus+10cee5b\n"), "{text}");
        assert!(text.len() < CRASH_BYTES + STACKS_BYTES + 3 * WAIT_BYTES + 100);
        // The next attempt keeps nothing of this one once it fails itself.
        kept.record(2, "plain line");
        assert_eq!(shown(&kept), text);
        kept.record(2, "thread '<unknown>' (8108) has overflowed its stack");
        assert_eq!(shown(&kept), "\nFailure details (attempt #2)\nthread '<unknown>' (8108) has overflowed its stack\n");
        kept.record(3, "thread 'main' panicked at crates/a.rs:7:5:");
        kept.record(3, "no such view");
        kept.record(3, "note: run with a backtrace");
        assert_eq!(shown(&kept), "\nFailure details (attempt #3)\nthread 'main' panicked at crates/a.rs:7:5:\n  no such view\n");
    }
}
