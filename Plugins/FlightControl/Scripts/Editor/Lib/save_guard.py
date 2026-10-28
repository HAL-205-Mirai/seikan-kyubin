"""Sets the player's save files aside for a test run and puts them back afterwards (plain Python, no Unreal).

backup() copies each existing slot aside, writes a manifest naming every slot and whether the player had it, and
only then deletes the originals. restore() works through the manifest one slot at a time, rewriting it after each,
so a restore that stops halfway (a locked file) resumes on the next call and never deletes a save it already put
back. A manifest left by a run that died is restored before a new backup starts.
"""
import hashlib
import os
import shutil

_MANIFEST = "manifest.txt"


def _manifest(backup_dir):
    return os.path.join(backup_dir, _MANIFEST)


def _read(path):
    with open(path, encoding="utf-8") as f:
        return [(slot, state == "kept") for slot, state in (line.split() for line in f if line.strip())]


def _write(path, entries):
    with open(path, "w", encoding="utf-8") as f:
        f.write("".join(f"{slot} {'kept' if kept else 'absent'}\n" for slot, kept in entries))


def pending(backup_dir):
    """True while a backup has not been fully restored."""
    return os.path.exists(_manifest(backup_dir))


def restore(save_dir, backup_dir):
    """Puts the player's saves back and drops the ones the run wrote. Does nothing without a pending backup."""
    manifest = _manifest(backup_dir)
    if not os.path.exists(manifest):
        return
    entries = _read(manifest)
    while entries:
        slot, kept = entries[0]
        live = os.path.join(save_dir, slot)
        saved = os.path.join(backup_dir, slot)
        if kept:
            # No backup left means an earlier restore already put this slot back: its live file is the player's.
            if os.path.exists(saved):
                os.replace(saved, live)
        elif os.path.exists(live):
            os.remove(live)
        entries.pop(0)
        _write(manifest, entries)
    os.remove(manifest)


def backup(save_dir, backup_dir, slots):
    """Sets the player's saves aside, restoring a backup left by a run that died first."""
    restore(save_dir, backup_dir)
    os.makedirs(backup_dir, exist_ok=True)
    entries = [(slot, os.path.exists(os.path.join(save_dir, slot))) for slot in slots]
    for slot, kept in entries:
        if kept:
            shutil.copy2(os.path.join(save_dir, slot), os.path.join(backup_dir, slot))
    _write(_manifest(backup_dir), entries)  # before the originals go, so a crash can be undone
    for slot, kept in entries:
        if kept:
            os.remove(os.path.join(save_dir, slot))


def digests(save_dir, slots):
    """slot -> SHA-1 of its contents, or None if it does not exist."""
    out = {}
    for slot in slots:
        path = os.path.join(save_dir, slot)
        if os.path.exists(path):
            with open(path, "rb") as f:
                out[slot] = hashlib.sha1(f.read()).hexdigest()
        else:
            out[slot] = None
    return out
