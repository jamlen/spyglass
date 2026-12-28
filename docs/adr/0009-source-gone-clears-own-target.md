# 0009: A source that goes away clears only the target it chose

- Status: Accepted
- Date: 2026-12-14
- Supersedes: ADR 0005 rule 5

## Context

ADR 0005 rule 4 makes the latest selection from any source the target, and
rule 5 says a source that goes away "selects none". Taken together, a
browser tab closing would clear a target that EuroScope chose after the
browser's last selection, even though EuroScope is still running and the
controller still has that aircraft selected.

Rule 5 exists so the camera doesn't stay on a target chosen by a source that
can no longer change it: a EuroScope plugin that has timed out, or a browser
tab that has closed. That only matters when that source chose the current
target.

## Decision

1. **A source that goes away clears the selection only if it made the
   current selection.** Otherwise the selection is left as it is. A
   selection of "none" counts: if the source that selected none goes away,
   there is no selection at all.
2. **Only a change is a selection.** The EuroScope plugin repeats its
   `target` on every radar update (ADR 0002), so the session remembers each
   source's last report and ignores a repeat. Otherwise EuroScope would take
   the target back from the browser every few seconds (ADR 0005 rule 4
   already says "the most recent change").
3. **A source that goes away is forgotten.** Its first report when it comes
   back is a change, so it takes the target, even an aircraft that had been
   dropped for range: the controller still has it selected.
4. **The browser is one source.**
   - It goes away when the extension's connection closes.
   - A tab closing or leaving the site is that tab selecting "none", which
     the extension reports. So it clears the target only if the browser made
     the latest selection.
5. **Releasing the camera when the plugin goes away is unchanged** (ADR 0001
   rule 8, ADR 0002 rule 7). That is about who holds the camera, not about
   the target.

## Alternatives rejected

- **Any source going away selects "none"**, as rule 5 reads. It clears a
  target that a live source chose, which the user would see as the camera
  dropping an aircraft for no reason.
- **One source per browser tab.** The session would need to know about tabs,
  which ADR 0005 rule 6 keeps inside the extension.
- **Remembering a source's last report across a reconnect.** EuroScope's
  selection would then be ignored after a timeout until the controller
  picked a different aircraft.

## Consequences

- The session records which source made the current selection, which the
  tray shows anyway (ADR 0005 rule 4), and each source's last report.
- The extension must report "none" when the tab that made its last
  selection closes or leaves the site.
