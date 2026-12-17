"""Run with python -m unittest discover -s tools on Windows. No live game or controller needed."""

import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import debug_window
import play_debug
import wpx_debug as debug


class WindowTests(unittest.TestCase):
    def test_taps_are_counted_between_frames(self):
        key = debug_window.EndKey()
        self.assertFalse(key.toggled())
        key.presses.put(True)
        self.assertTrue(key.toggled())
        key.presses.put(True)
        key.presses.put(True)
        self.assertFalse(key.toggled())
        self.assertFalse(key.toggled())

    def test_second_launch_requests_show_once(self):
        with patch.object(debug_window, "SHOW_EVENT", rf"Local\WPX.Test.{os.getpid()}"):
            with debug_window.MenuInstance() as first, debug_window.MenuInstance() as second:
                self.assertFalse(first.already_running)
                self.assertTrue(second.already_running)
                second.show()
                self.assertTrue(first.show_requested())
                self.assertFalse(first.show_requested())

    @patch.object(play_debug, "run_menu")
    @patch.object(play_debug.subprocess, "Popen")
    def test_launch_hidden_or_reuse_open_launcher(self, popen, run_menu):
        with tempfile.TemporaryDirectory() as folder, patch.dict("os.environ", WPMOD_LAUNCHER="Test Launcher.exe"), \
                patch.object(play_debug, "SETTINGS", Path(folder) / "settings.json"):
            with patch.object(play_debug, "launcher_open", return_value=False):
                play_debug.main()
            run_menu.assert_called_once_with(hidden=True, session=popen.return_value)
            self.assertEqual(popen.call_args.args[0], ["Test Launcher.exe", "--log"])
            popen.return_value.wait.assert_called_once()
            with patch.object(play_debug, "launcher_open", return_value=True), patch("builtins.print"):
                play_debug.main()
            run_menu.assert_called_with()
            popen.assert_called_once()

    def test_selected_island_never_imports_the_addon(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(play_debug, "SETTINGS", Path(folder) / "settings.json"):
            for enabled in ([], ["weirdmm.wii-party-x"]):
                prefs = {"activeVersion": play_debug.ISLAND_ID, "enabledMods": enabled}
                play_debug.SETTINGS.write_text(json.dumps(prefs))
                with patch("builtins.print") as log:
                    command = play_debug.launch_command(["--launcher", "Test Launcher.exe"])
                self.assertEqual(command, ["Test Launcher.exe", "--log"])
                self.assertEqual("Disable" in str(log.call_args_list), bool(enabled))
                self.assertEqual(json.loads(play_debug.SETTINGS.read_text()), prefs)


class MailboxTests(unittest.TestCase):
    BASE = 0x90000000

    def setUp(self):
        self.memory = bytearray(256)
        # The first signature has the wrong version. The real one spans a chunk boundary.
        self.memory[0:8] = debug.SIGNATURE
        self.memory[60:72] = debug.HEADER
        struct.pack_into(">H", self.memory, 60 + debug.OFF_PLAYERS, 37)
        self.engine = self.enterContext(patch.object(debug, "dme"))
        self.engine.read_bytes.side_effect = self.read
        self.enterContext(patch.object(debug, "RAM_RANGES", [(self.BASE, len(self.memory))]))
        self.enterContext(patch.object(debug, "SCAN_CHUNK", 64))
        self.game = debug.Game()

    def read(self, addr, size):
        off = addr - self.BASE
        self.assertTrue(0 <= off < len(self.memory))
        return bytes(self.memory[off:off + size])

    def test_stale_hint_falls_back_to_scan(self):
        self.game.update(self.BASE)
        self.assertEqual(self.game.addr, self.BASE + 60)
        self.assertEqual(self.game.u16(debug.OFF_PLAYERS), 37)
        self.game.write(debug.OFF_FORCE_LANDING, "i", 2)
        self.engine.write_bytes.assert_not_called()
        self.advance(60)
        self.game.write(debug.OFF_FORCE_LANDING, "i", 2)
        self.engine.write_bytes.assert_called_once_with(self.BASE + 60 + 0x10, b"\x00\x00\x00\x02")

    def advance(self, at, beat=3):
        struct.pack_into(">I", self.memory, at+debug.OFF_HEARTBEAT, beat)
        self.game._next_read = 0
        self.game.update(self.BASE+60)

    def test_frozen_v2_header_is_not_a_live_target(self):
        self.game.update(self.BASE+60)
        self.advance(60)
        self.assertTrue(self.game.live)
        self.game._beat_time -= 1
        self.assertFalse(self.game.command(1, 3, 24))
        self.memory[160:172] = debug.HEADER
        self.game._next_scan = 0
        self.advance(160)
        self.assertFalse(self.game.live)
        self.advance(160,4)
        self.assertTrue(self.game.live)
        self.assertEqual(self.game.addr, self.BASE+160)
        self.assertTrue(self.game.command(1, 3, 24))
        self.engine.write_bytes.assert_called_once_with(self.BASE+160+0x50,b"\1\3\0\x18")

    def test_edit_races_and_disconnection(self):
        self.game.update(self.BASE+60)
        self.advance(60)
        self.memory[60+debug.OFF_COMMAND] = 1
        self.memory[60+debug.OFF_CAVE_FLAGS] = 0x20
        self.assertFalse(self.game.command(2,1))
        self.assertFalse(self.game.write(debug.OFF_CAVE_FLAGS,"B",1))
        self.assertFalse(self.game.command(1, 7, 20))
        self.assertFalse(self.game.command(1, 1, -1))
        self.advance(60,4)
        self.assertFalse(self.game.command(3,0))
        self.engine.read_bytes.side_effect = RuntimeError("Dolphin exited")
        self.assertFalse(self.game.write(debug.OFF_PLAYERS,"H",999))
        self.assertFalse(self.game.live)
        self.assertIsNone(self.game.addr)
        self.engine.write_bytes.assert_not_called()

    def test_recycled_header_requires_fresh_progress(self):
        self.game.update(self.BASE+60)
        self.advance(60,10)
        struct.pack_into(">I",self.memory,60+12,0)
        self.assertFalse(self.game.command(1, 0))
        self.advance(60,0)
        self.assertFalse(self.game.live)
        self.advance(60,1)
        self.assertTrue(self.game.live)
        self.engine.write_bytes.assert_not_called()

    def test_menu_requires_progressing_board_heartbeat(self):
        self.game.update(self.BASE+60)
        self.assertFalse(self.game.live)
        struct.pack_into(">I", self.memory, 60+debug.OFF_HEARTBEAT, 2)
        self.game._next_read=0
        self.game.update()
        self.assertTrue(self.game.live)
        self.game._beat_time-=2
        self.game._next_read=0
        self.game.update()
        self.assertFalse(self.game.live)

    def test_disconnect_during_edit_and_reattach(self):
        self.game.update(self.BASE + 60)
        self.memory[60] = 0
        self.game.write(debug.OFF_PLAYERS, "H", 100)
        self.engine.write_bytes.assert_not_called()
        self.assertIsNone(self.game.addr)
        self.assertEqual(self.game.u16(debug.OFF_PLAYERS), 37)  # finish rendering this frame
        self.memory[60:72] = debug.HEADER
        self.game.update(0xFFFFFFFF)
        self.assertEqual(self.game.addr, self.BASE + 60)
        self.assertEqual(self.engine.hook.call_count, 2)

    def test_stale_process_is_released_after_read_failure(self):
        self.game.update(self.BASE + 60)
        self.engine.read_bytes.side_effect = RuntimeError("Dolphin exited")
        self.game._next_read = 0
        self.game.update()
        self.assertIsNone(self.game.data)
        self.assertIsNone(self.game.addr)
        self.engine.un_hook.reset_mock()
        self.engine.is_hooked.side_effect = [True, False]
        self.game._next_read = 0
        self.game.update()
        self.engine.un_hook.assert_called_once()
        self.assertIn("Waiting for Dolphin", self.game.status)

    def test_partial_log_and_rotation(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / "dolphin.log"
            tail = debug.LogTail()
            with patch.object(debug, "LOG_PATH", log):
                log.write_text(f"{debug.ISLAND_LOG_TAG}new game, block at 0x93460D90, tokens 5 5 5 5\n"
                               f"{debug.LOG_TAG}shop space: 6")
                tail.update()
                self.assertEqual(tail.address, 0x93460D90)
                self.assertFalse(tail.shops)
                with log.open("a") as f:
                    f.write(f"7\n{debug.LOG_TAG}shop space: invalid\n"
                            f"{debug.ISLAND_LOG_TAG}token space: 8\n"
                            f"{debug.ISLAND_LOG_TAG}blank space: 9\n"
                            f"{debug.ISLAND_LOG_TAG}back space: 12\n")
                tail._last = 0
                tail.update()
                self.assertEqual(tail.shops, [67])
                self.assertEqual(tail.tokens, [8])
                self.assertEqual(tail.blanks, [9])
                self.assertEqual(tail.backs, [12])
                log.write_bytes(b"")
                tail._last = 0
                tail.update()
                self.assertIsNone(tail.address)
                self.assertFalse(tail.shops)
                self.assertFalse(tail.tokens)
                self.assertFalse(tail.blanks)
                self.assertFalse(tail.backs)


if __name__ == "__main__":
    unittest.main()
