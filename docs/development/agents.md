# How we use agents

Start with [AGENTS.md](../../AGENTS.md) and [CONTRIBUTING.md](../../CONTRIBUTING.md). [CLAUDE.md](../../CLAUDE.md) imports the shared instructions. Put machine paths, preferred reviewers, install details and private operational procedures in ignored `AGENTS.local.md`. Never include that file in prompts to external contributors or release packages.

## Choose the smallest workflow

Read the relevant SKILL.md in [.agents/skills](../../.agents/skills) if your client does not discover repository skills. The ten general workflows are adapted from [tstack](https://github.com/t3dotgg/tstack/tree/1b7c50ecfdd85154180fa0282a75a7f635ea451e) under its [MIT notice](../../.agents/skills/TSTACK-LICENSE.txt).

| Request | Skill |
| --- | --- |
| Resume or inherit work | `catch-up` summarizes, `modernize` checks relevance, `takeover` continues the original goal with author credit |
| Handle a report or fork | `contribution-triage` checks eligibility, `vodka-investigate` traces a report, `vodka-upstream` compares source revisions |
| Verify behavior | `verify-fix`, `vodka-shader-review`, `vodka-benchmark` |
| Get an independent opinion | `sol-loop` for one bounded review, `council` routes to `vodka-council` for an explicitly requested panel |
| Prepare and follow a PR | `file-pr`, `leaving-pr-comments`, `babysit-pr` |
| Deliver a change | `full-stop` leaves the merge to a human. `full-send` also handles a specifically authorized merge. |
| Prepare a release or test | `vodka-release`, `vodka-playtest`, `vodka-cleanup` |

A workflow name never grants permission to publish, merge, overwrite or contact others. A coordinator records the target checkout and result, splits independent tasks, and gives workers ownership boundaries, forbidden side effects and an acceptance check. Keep the reviewed snapshot stable and give one person or agent control of hardware. Integrate the result against the original goal. Keep disagreements with evidence in the handoff.

## Private task outcomes

Connect a trusted task host's terminal callback to node scripts/outcomes.mjs
--terminal on stdin, or import finishOperation from that module. Send one JSON
object per completed operation. Keep VODKA_OUTCOMES_PATH on private F: storage.
Supply actor.model and actor.harness from execution metadata or set VODKA_MODEL
and VODKA_HARNESS. Use a stable opaque operationKey, the original full subject
revision even for a later revert, and the SHA-256 of the private evidence.
Never send prompts, reports, reviewer names or credentials.

~~~json
{
  "terminal": true, "operation": "review", "operationKey": "review-2",
  "task": "repo/pr/42", "revision": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
  "actor": {"model": "example", "harness": "example"},
  "disposition": "rejected", "verification": "passed",
  "evidenceSha256": "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
}
~~~

Use implementation or review with an explicit accepted or rejected disposition,
and revert with reverted only after the revert completes. Other dispositions
remain unknown. Retries of the same operation and disposition are idempotent.
The visual decision command records verification automatically. A visual
defect alone leaves the code disposition unknown. CI, dry runs, pending work,
observations and fixtures are excluded. No external task host is installed
by the repository.
