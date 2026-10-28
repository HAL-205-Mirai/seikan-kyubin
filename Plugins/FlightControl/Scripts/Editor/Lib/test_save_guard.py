"""Plain-Python tests for save_guard (no Unreal needed): python Plugins/FlightControl/Scripts/Editor/Lib/test_save_guard.py"""
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import save_guard  # noqa: E402

SLOTS = ("EnhancedInputUserSettings.sav", "FCSSettings.sav")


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
        calls = []

        def replace_then_fail(src, dst):
            calls.append(src)
            if len(calls) == 2:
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

    def test_digests_tell_contents_apart(self):
        self.write(SLOTS[0], b"a")
        before = save_guard.digests(self.saves, SLOTS)
        self.assertIsNone(before[SLOTS[1]])
        self.write(SLOTS[0], b"b")
        self.assertNotEqual(before, save_guard.digests(self.saves, SLOTS))


if __name__ == "__main__":
    unittest.main()
