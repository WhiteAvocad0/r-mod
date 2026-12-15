"""Widget-free state of the "Prepare card" step (boot markers), so it can be tested headless.

The person picks a detected SD card from a list and presses Prepare (or Undo). In
the background the card is read and its boot area is backed up automatically and
verified; then either the result is reported (already prepared) or one confirmation
dialog names the card. Only after OK is anything written.

Invariants kept here (tested in tests/test_gui_prep_state.py):

- the dialog and the write use the card from the read that produced the backup
  (``session.snapshot.candidate``), never the list's current text;
- choosing another card, searching again, the card disappearing, or any write
  attempt discards the session (read, plan and backup handle);
- a read that finishes after the choice changed is thrown away (generation counter);
- after OK, the write starts only if the confirmed session is still the current one;
- one card operation at a time, and none while step 8 copies to the card (and step 8
  is blocked while a card operation or a confirmation is pending);
- every report names the backup folder (workflow adds it).
"""
from __future__ import annotations

from pathlib import Path
import sys

TOOLS_DIR = Path(__file__).resolve().parents[1]
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from messages import joined, message, phrase

from cardprep import devices, workflow

FORMAT_WARNING = "Back up your photos and videos before formatting. Formatting erases everything on the card."
EXPLAIN = (
    "On macOS or Windows, use the built-in SD card slot to prepare the card. Undo can restore its original "
    "boot sectors from the backup. Preparing a card on Windows is new and has not been tried with a real "
    "card yet. On Linux, use a card already prepared on a Mac or a Windows PC."
)
# What the system shows before a raw card step: macOS's password window, or Windows's
# User Account Control prompt for the app's card helper.
READING = {"win32": "Reading the card and saving a backup (Windows asks for permission)..."}
WRITING = {"win32": "Writing and verifying (Windows asks for permission)..."}
PERMISSION = {"win32": "Nothing else on the card is changed. Windows will ask for permission to make changes "
                       "(User Account Control), once for each step."}


class PrepState:
    def __init__(self, platform: str | None = None, backup_root: Path | None = None):
        self.platform = sys.platform if platform is None else platform
        self.backup_root = workflow.DEFAULT_BACKUP_ROOT if backup_root is None else Path(backup_root)
        self.candidates: list[devices.Candidate] = []
        self.searched = False
        self.selected: devices.Candidate | None = None
        self.generation = 0
        self.busy: str | None = None
        self.copying = False  # step 8 is copying to a card
        self.session: workflow.Session | None = None  # read and backed up, waiting for confirmation
        self.report: workflow.Report | None = None
        self.error: str | None = None

    # -- choices --------------------------------------------------------------------

    @property
    def supported(self) -> bool:
        return devices.prepare_supported(self.platform)

    @property
    def accepted(self) -> list[devices.Candidate]:
        return [c for c in self.candidates if c.accepted]

    @property
    def refused(self) -> list[devices.Candidate]:
        return [c for c in self.candidates if not c.accepted]

    @property
    def markers_supported(self) -> bool:
        """Whether this step (boot markers, Undo, Restore) works here: macOS and Windows.
        ``supported`` stays macOS only; the Canon Basic card steps use it."""
        return devices.markers_supported(self.platform)

    @property
    def reading_label(self) -> str:
        return READING.get(self.platform, "Reading the card and saving a backup (macOS asks for your password)...")

    def _discard(self) -> None:
        """Forget everything derived from the previous choice or read."""
        self.generation += 1
        self.session = None
        self.report = self.error = None

    def set_candidates(self, candidates: list[devices.Candidate]) -> None:
        self.candidates = list(candidates)
        self.searched = True
        self.selected = None
        self._discard()

    def select(self, whole_id: str | None) -> None:
        """Choose one of the accepted cards by its device id (None clears the choice)."""
        if whole_id is None:
            chosen = None
        else:
            matches = [c for c in self.accepted if c.whole_id == whole_id]
            if not matches:
                raise ValueError(message('{whole_id} is not a detected, accepted SD card', whole_id=whole_id))
            chosen = matches[0]
        if chosen != self.selected:
            self.selected = chosen
            self._discard()

    def card_gone(self, message: str) -> None:
        self.selected = None
        self._discard()
        self.error = message

    # -- what is allowed --------------------------------------------------------------

    @property
    def blocks_copy(self) -> bool:
        """Tab 6 must not touch the card while a card operation or confirmation is pending."""
        return self.busy is not None or self.session is not None

    def blockers(self) -> list[str]:
        reasons = []
        if self.busy:
            reasons.append(message('Wait: {busy}', busy=phrase(self.busy)))
        if self.copying:
            reasons.append("Wait: autoexec.bin is being copied to a card (step 8).")
        if self.session is not None:
            reasons.append("Answer the confirmation first.")
        if not self.markers_supported:
            reasons.append("Preparing cards is offered on macOS and Windows only in this prototype "
                           "(Linux can only list cards, untested).")
        if not self.searched:
            reasons.append("Find SD cards.")
        elif self.selected is None:
            reasons.append("Choose your card from the list." if self.accepted
                           else "No usable SD card was found. Insert the card and search again.")
        return reasons

    # -- background steps -------------------------------------------------------------

    def begin(self, label: str) -> int:
        """Start a card operation; returns the token its results must carry."""
        if self.blockers():
            raise RuntimeError("a card operation is not allowed now: " + " ".join(self.blockers()))
        self.busy = label
        self.report = self.error = None
        return self.generation

    def _current(self, token: int, cand: devices.Candidate) -> bool:
        return token == self.generation and self.selected is not None and devices.same_card(self.selected, cand)

    def read_finished(self, token: int, session: workflow.Session) -> str:
        """'stale' (throw it away: the caller cancels it), 'done' (no write needed) or 'confirm'."""
        self.busy = None
        if not self._current(token, session.snapshot.candidate):
            return "stale"
        if session.report is not None:
            self.report = session.report
            return "done"
        self.session = session
        return "confirm"

    def confirmation(self) -> tuple[str, str]:
        """Title and text of the one confirmation dialog, from the read's own card."""
        s = self.session
        cand, plan = s.snapshot.candidate, s.plan
        sectors = ", ".join(str(w.sector) for w in plan.writes)
        if plan.kind == "mark":
            title, question = "Prepare card", message('Prepare {card}?', card=cand.label())
            what = message(
                "This writes the boot markers: sector(s) {sectors}, {size:,} bytes.",
                sectors=sectors, size=len(plan.writes) * 512)
        else:
            title, question = "Undo card preparation", message('Restore the boot sectors of {card}?', card=cand.label())
            what = message(
                "This puts back sector(s) {sectors} from the backup in {folder}.",
                sectors=sectors, folder=s.source.folder)
        return title, joined("\n\n", [
            question, message('{model}, {whole_id}.', model=cand.model, whole_id=cand.whole_id), what,
            PERMISSION.get(self.platform,
                           "Nothing else on the card is changed. macOS will ask for your administrator password."),
            message('Backup of the card as it is now: {backup}', backup=s.backup.folder)])

    def may_write(self, token: int, session: workflow.Session) -> bool:
        """After OK: only the exact session that was confirmed, if nothing changed meanwhile."""
        return token == self.generation and self.session is session and self.busy is None and not self.copying \
            and self.selected is not None and devices.same_card(self.selected, session.snapshot.candidate)

    def begin_write(self, session: workflow.Session) -> None:
        self.busy = WRITING.get(self.platform, "Writing and verifying (macOS asks for your password)...")
        self.session = None  # a session is used for at most one write attempt

    def finished(self, report: workflow.Report) -> None:
        """Any outcome of a write, a cancel or a refusal."""
        self.busy = None
        self.session = None
        self.generation += 1
        self.report = report

    def failed(self, message: str) -> None:
        self.busy = None
        self.session = None
        self.generation += 1
        self.error = message
