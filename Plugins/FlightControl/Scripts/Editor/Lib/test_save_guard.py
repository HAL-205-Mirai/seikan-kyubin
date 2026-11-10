"""Plain-Python tests for save_guard (no Unreal needed): python Plugins/FlightControl/Scripts/Editor/Lib/test_save_guard.py"""
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import save_guard  # noqa: E402

SLOTS = ("EnhancedInputUserSettings.sav", "SKKBSettings.sav")


class SaveGuardTest(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp()
        self.saves = os.path.join(self.root, "SaveGames")
        self.backup = os.path.join(self.root, "backup")
        os.makedirs(self.saves)

    def tearDown(self):
        shutil.rmtree(self.root)

    def write(self, slot, data):
        with open(os.path.join(self.saves, slot), "wb") as f:
            f.write(data)

    def read(self, slot):
        path = os.path.join(self.saves, slot)
        if not os.path.exists(path):
            return None
        with open(path, "rb") as f:
            return f.read()

    def write_manifest(self, data):
        os.makedirs(self.backup, exist_ok=True)
        with open(os.path.join(self.backup, "manifest.txt"), "wb") as f:
            f.write(data)

    def write_backup(self, slot, data):
        os.makedirs(self.backup, exist_ok=True)
        with open(os.path.join(self.backup, slot), "wb") as f:
            f.write(data)

    def read_backup(self, slot):
        with open(os.path.join(self.backup, slot), "rb") as f:
            return f.read()

    def test_restores_the_players_saves_and_drops_the_runs_own(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        self.assertIsNone(self.read(SLOTS[0]))  # the run starts from defaults
        self.write(SLOTS[0], b"test bindings")
        self.write(SLOTS[1], b"test ui")
        save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")
        self.assertIsNone(self.read(SLOTS[1]))  # the player had none
        self.assertFalse(save_guard.pending(self.backup))

    def test_restoring_twice_changes_nothing(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        save_guard.restore(self.saves, self.backup)
        save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")

    def test_a_restore_that_stopped_halfway_never_deletes_a_restored_save(self):
        self.write(SLOTS[0], b"player bindings")
        self.write(SLOTS[1], b"player ui")
        save_guard.backup(self.saves, self.backup, SLOTS)
        self.write(SLOTS[0], b"test bindings")
        self.write(SLOTS[1], b"test ui")
        real_replace = os.replace
        locked = os.path.join(self.backup, SLOTS[1])

        def replace_then_fail(src, dst):
            if src == locked:
                raise PermissionError("locked")  # the second slot's file is locked
            real_replace(src, dst)

        save_guard.os.replace = replace_then_fail
        try:
            with self.assertRaises(PermissionError):
                save_guard.restore(self.saves, self.backup)
        finally:
            save_guard.os.replace = real_replace
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")
        save_guard.restore(self.saves, self.backup)  # the next run recovers
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")
        self.assertEqual(self.read(SLOTS[1]), b"player ui")
        self.assertFalse(save_guard.pending(self.backup))

    def test_a_backup_left_by_a_run_that_died_is_restored_first(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        self.write(SLOTS[0], b"test bindings")  # the run died here, before restoring
        save_guard.backup(self.saves, self.backup, SLOTS)  # the next run
        save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")

    def test_a_truncated_state_word_raises_and_deletes_nothing(self):
        self.write("A.sav", b"test bindings")  # what the interrupted run wrote
        self.write_backup("A.sav", b"player bindings")
        self.write_manifest(b"A.sav kep\n")
        with self.assertRaises(ValueError):
            save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read("A.sav"), b"test bindings")
        self.assertEqual(self.read_backup("A.sav"), b"player bindings")
        self.assertTrue(save_guard.pending(self.backup))

    def test_an_empty_manifest_raises_and_keeps_the_backups(self):
        self.write("A.sav", b"test bindings")  # what the run wrote before it died
        self.write_backup("A.sav", b"player bindings")
        self.write_manifest(b"")
        with self.assertRaises(ValueError):
            save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read("A.sav"), b"test bindings")
        self.assertEqual(self.read_backup("A.sav"), b"player bindings")
        self.assertTrue(save_guard.pending(self.backup))

    def test_a_cut_line_raises_without_breaking_later_runs(self):
        self.write("A.sav", b"test bindings")
        self.write_backup("A.sav", b"player bindings")
        digest = hashlib.sha1(b"player bindings").hexdigest()
        self.write_manifest(("A.sav kept %s\nB.sav" % digest).encode("utf-8"))
        with self.assertRaises(ValueError):
            save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read("A.sav"), b"test bindings")  # nothing was put back
        self.assertEqual(self.read_backup("A.sav"), b"player bindings")
        self.assertTrue(save_guard.pending(self.backup))

    def test_the_manifest_is_never_left_half_written(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        manifest = os.path.join(self.backup, "manifest.txt")
        with open(manifest, "rb") as f:
            before = f.read()
        entries = save_guard._read(manifest)
        real_replace = os.replace

        def replace_fails(src, dst):
            raise OSError("interrupted before the rename")

        save_guard.os.replace = replace_fails
        try:
            with self.assertRaises(OSError):
                save_guard._write(manifest, entries)
        finally:
            save_guard.os.replace = real_replace
        with open(manifest, "rb") as f:
            self.assertEqual(f.read(), before)

    def test_a_restored_save_that_differs_from_its_backup_fails(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        self.write_backup(SLOTS[0], b"changed behind the manifest's back")
        with self.assertRaises(ValueError):
            save_guard.restore(self.saves, self.backup)
        self.assertTrue(save_guard.pending(self.backup))

    def test_restore_puts_the_backup_back_over_what_the_run_wrote(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        self.write(SLOTS[0], b"test bindings")  # what this run wrote
        save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")

    def test_digests_tell_contents_apart(self):
        self.write(SLOTS[0], b"a")
        before = save_guard.digests(self.saves, SLOTS)
        self.assertIsNone(before[SLOTS[1]])
        self.write(SLOTS[0], b"b")
        self.assertNotEqual(before, save_guard.digests(self.saves, SLOTS))

    def test_a_failed_manifest_removal_does_not_strand_an_empty_manifest(self):
        self.write(SLOTS[0], b"player bindings")
        save_guard.backup(self.saves, self.backup, SLOTS)
        manifest = os.path.join(self.backup, "manifest.txt")
        real_remove = os.remove

        def remove_fails_on_the_manifest(path):
            if path == manifest:
                raise PermissionError("the indexer holds the just-renamed file")
            real_remove(path)

        save_guard.os.remove = remove_fails_on_the_manifest
        try:
            with self.assertRaises(PermissionError):
                save_guard.restore(self.saves, self.backup)
        finally:
            save_guard.os.remove = real_remove
        self.assertTrue(save_guard.pending(self.backup))
        # The manifest still names the last slot instead of being left 0 bytes long; the next call recovers.
        save_guard.restore(self.saves, self.backup)
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")
        self.assertFalse(save_guard.pending(self.backup))

    def test_a_backup_copy_that_differs_from_the_original_is_refused(self):
        self.write(SLOTS[0], b"player bindings")
        real_copy = shutil.copy2

        def copy_with_damage(src, dst, *args, **kwargs):
            real_copy(src, dst, *args, **kwargs)
            with open(dst, "wb") as f:
                f.write(b"damaged")

        save_guard.shutil.copy2 = copy_with_damage
        try:
            with self.assertRaises(ValueError):
                save_guard.backup(self.saves, self.backup, SLOTS)
        finally:
            save_guard.shutil.copy2 = real_copy
        self.assertEqual(self.read(SLOTS[0]), b"player bindings")  # the original was not deleted
        self.assertFalse(save_guard.pending(self.backup))  # no manifest was written
        self.assertEqual(self.read_backup(SLOTS[0]), b"damaged")  # the stray copy stays

    def test_an_old_manifest_format_reports_how_to_recover(self):
        self.write("A.sav", b"test bindings")  # what the interrupted run wrote
        self.write_backup("A.sav", b"player bindings")
        self.write_manifest(b"A.sav kept\n")  # the previous version wrote no digest
        with self.assertRaises(ValueError) as raised:
            save_guard.restore(self.saves, self.backup)
        self.assertIn("Saved/FlightTests/save_backup", str(raised.exception))
        self.assertIn("Saved/SaveGames", str(raised.exception))
        self.assertIn("by hand", str(raised.exception))
        self.assertEqual(self.read("A.sav"), b"test bindings")  # nothing was touched
        self.assertEqual(self.read_backup("A.sav"), b"player bindings")


class SaveGuardCliTest(unittest.TestCase):
    """The command line the runner calls: restore <save_dir> <backup_dir>, exit 0 or 1."""

    def setUp(self):
        self.root = tempfile.mkdtemp()
        self.saves = os.path.join(self.root, "SaveGames")
        self.backup = os.path.join(self.root, "backup")
        os.makedirs(self.saves)

    def tearDown(self):
        shutil.rmtree(self.root)

    @staticmethod
    def run_cli(*args):
        guard = os.path.join(os.path.dirname(os.path.abspath(__file__)), "save_guard.py")
        return subprocess.run([sys.executable, "-I", guard, "restore", *args],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)

    def test_nothing_to_restore_exits_zero(self):
        result = self.run_cli(self.saves, self.backup)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), "NOTHING TO RESTORE")

    def test_restored_exits_zero(self):
        with open(os.path.join(self.saves, "A.sav"), "wb") as f:
            f.write(b"player bindings")
        save_guard.backup(self.saves, self.backup, ("A.sav",))
        result = self.run_cli(self.saves, self.backup)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), "RESTORED")
        with open(os.path.join(self.saves, "A.sav"), "rb") as f:
            self.assertEqual(f.read(), b"player bindings")

    def test_an_error_exits_one(self):
        os.makedirs(self.backup)
        with open(os.path.join(self.backup, "manifest.txt"), "w", encoding="utf-8") as f:
            f.write("A.sav kept\n")  # the previous version's format
        result = self.run_cli(self.saves, self.backup)
        self.assertEqual(result.returncode, 1)
        self.assertIn("bad line", result.stderr)
        self.assertIn("by hand", result.stderr)


if __name__ == "__main__":
    unittest.main()
