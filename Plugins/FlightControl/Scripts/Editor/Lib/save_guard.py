"""Sets the player's save files aside for a test run and puts them back afterwards (plain Python, no Unreal).

backup() copies each existing slot aside, records its SHA-1 in a manifest and only then deletes the originals. The
manifest is written to a temporary file and renamed into place, and restore() checks each backup against its
recorded digest before putting it back, so a truncated manifest or a changed backup fails the run instead of losing
the player's saves. restore() works through the manifest one slot at a time, rewriting it after each slot while any
remain and deleting it after the last, so a restore that stops halfway (a locked file) resumes on the next call and
never deletes a save it already put back. During an editor run the live files are only written by that run (the
runner refuses to start while the project editor is open), so restore() does not compare the live contents; the
runner restores right after the editor exits. A manifest left by a run that died is restored before a new backup
starts.

The command line puts a pending backup back after an editor has exited:
    python save_guard.py restore <save_dir> <backup_dir>
It prints NOTHING TO RESTORE or RESTORED and exits 0, and prints the error and exits 1 if anything is wrong.
"""
import hashlib
import os
import re
import shutil
import sys

_MANIFEST = "manifest.txt"
_HEX = re.compile(r"[0-9a-f]{40}")


def _manifest(backup_dir):
    return os.path.join(backup_dir, _MANIFEST)


def _sha1(path):
    with open(path, "rb") as f:
        return hashlib.sha1(f.read()).hexdigest()


def _read(path):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if not text.strip():
        raise ValueError(f"{path}: empty manifest")
    entries = []
    for number, line in enumerate(text.splitlines(), 1):
        parts = line.split(" ")
        if len(parts) == 2 and parts[0] and parts[1] == "absent":
            entries.append((parts[0], None))
        elif len(parts) == 3 and parts[0] and parts[1] == "kept" and _HEX.fullmatch(parts[2]):
            entries.append((parts[0], parts[2]))
        else:
            raise ValueError(
                f"{path}: bad line {number}: {line!r}. If an older run left this manifest, put any file in "
                f"Saved/FlightTests/save_backup back into Saved/SaveGames by hand, then delete {path}."
            )
    return entries


def _write(path, entries):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        for slot, digest in entries:
            f.write(f"{slot} kept {digest}\n" if digest else f"{slot} absent\n")
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)


def pending(backup_dir):
    """True while a backup has not been fully restored."""
    return os.path.exists(_manifest(backup_dir))


def restore(save_dir, backup_dir):
    """Puts the player's saves back and drops the ones the run wrote. Does nothing without a pending backup.

    Only a slot the manifest marks absent has its live file deleted, and a kept slot's backup must still match the
    digest the manifest recorded. The live contents are not compared: during an editor run only that run writes
    them (the runner refuses to start while the project editor is open), and the runner restores right after the
    editor exits. The manifest is rewritten after each slot, so a restore that stops halfway resumes later.
    """
    manifest = _manifest(backup_dir)
    if not os.path.exists(manifest):
        return
    entries = _read(manifest)
    while entries:
        slot, digest = entries[0]
        live = os.path.join(save_dir, slot)
        saved = os.path.join(backup_dir, slot)
        if digest is not None:
            # No backup left means an earlier restore already put this slot back: its live file is the player's.
            if os.path.exists(saved):
                actual = _sha1(saved)
                if actual != digest:
                    raise ValueError(f"{saved}: digest {actual} does not match the manifest's {digest}")
                os.replace(saved, live)
        elif os.path.exists(live):
            os.remove(live)
        entries.pop(0)
        # Rewrite only while entries remain: after the last slot the manifest is deleted below, and an empty write
        # that failed to be removed would strand a 0-byte manifest that every later read rejects.
        if entries:
            _write(manifest, entries)
    os.remove(manifest)


def backup(save_dir, backup_dir, slots):
    """Sets the player's saves aside, restoring a backup left by a run that died first."""
    restore(save_dir, backup_dir)
    os.makedirs(backup_dir, exist_ok=True)
    entries = []
    for slot in slots:
        live = os.path.join(save_dir, slot)
        if os.path.exists(live):
            saved = os.path.join(backup_dir, slot)
            # Compare the original and the copy before the original is deleted: a damaged copy must not become the
            # player's only save. Nothing is deleted and no manifest is written when they differ; the copy stays.
            digest = _sha1(live)
            shutil.copy2(live, saved)
            copied = _sha1(saved)
            if copied != digest:
                raise ValueError(f"{saved}: digest {copied} does not match the original's {digest}")
            entries.append((slot, digest))
        else:
            entries.append((slot, None))
    _write(_manifest(backup_dir), entries)  # before the originals go, so a crash can be undone
    for slot, digest in entries:
        if digest is not None:
            os.remove(os.path.join(save_dir, slot))


def digests(save_dir, slots):
    """slot -> SHA-1 of its contents, or None if it does not exist."""
    out = {}
    for slot in slots:
        path = os.path.join(save_dir, slot)
        out[slot] = _sha1(path) if os.path.exists(path) else None
    return out


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "restore":
        print("usage: save_guard.py restore <save_dir> <backup_dir>", file=sys.stderr)
        sys.exit(1)
    save_dir, backup_dir = sys.argv[2], sys.argv[3]
    try:
        had_backup = pending(backup_dir)
        restore(save_dir, backup_dir)
    except Exception as exc:
        print(f"{type(exc).__name__}: {exc}", file=sys.stderr)
        sys.exit(1)
    print("RESTORED" if had_backup else "NOTHING TO RESTORE")
