"""Wii Party X debug menu: an ImGui window that reads and edits the mod's game state inside Dolphin.

Python 3.10+, packages: dolphin-memory-engine, imgui-bundle (pip install -r requirements.txt).
Run: Play Wii Party X.bat starts the game launcher and arms END. run_debug.bat opens just the menu.

How it works: the mod keeps its state in one wpBoardSave block that starts with two magic words
(XDebug, mod/include/x_state.hpp). This tool attaches to Dolphin.exe, scans the Wii's MEM1 and MEM2
for those words, then reads and writes the block directly (big-endian). The offsets below must match
x_state.hpp.
"""

import argparse
import collections
import os
import struct
import time

import dolphin_memory_engine as dme
from imgui_bundle import hello_imgui, imgui, immapp

from debug_window import EndKey, MenuInstance, configure_window, restore_minimized

TITLE = "Wii Party X Debug"
LOG_PATH = os.path.join(os.environ["APPDATA"], "dev.wiiparty.launcher", "dolphin", "Logs", "dolphin.log")
LOG_TAG = "[weirdmm.wii-party-x] "
ISLAND_LOG_TAG = "[weirdmm.wii-party-x-island] "

# --- x_state.hpp layout ------------------------------------------------------------------------
MAGIC = 0x57505844
SIGNATURE = struct.pack(">II", MAGIC, ~MAGIC & 0xFFFFFFFF)
DEBUG_VERSION = 2
HEADER = SIGNATURE + struct.pack(">I", DEBUG_VERSION)
BLOCK_SIZE = 0x5c
OFF_HEARTBEAT = 0x0C
OFF_FORCE_LANDING = 0x10
OFF_FORCE_MINIGAME = 0x14
OFF_ALL_SHOPS = 0x18
OFF_TINT_SHOPS = 0x19
OFF_TURN_PLAYER = 0x1A
OFF_SPACE_IDX = 0x1C
OFF_ROUND = 0x24
OFF_CAVE_FLAGS = 0x2F
OFF_PLAYERS = 0x30
OFF_COMMAND = 0x50
OFF_COMMAND_PLAYER = 0x51
OFF_COMMAND_SPACE = 0x52
OFF_CHECK_DOUBLES = 0x5B
PLAYER_SIZE = 0x8
P_TOKENS = 0x0
P_ITEMS = 0x2
P_CURSED = 0x6
TOKEN_MAX = 999

ITEMS = ["(empty)", "Double Dice", "Triple Dice", "Lucky Die", "Snail Slime"]
FORCE_LANDINGS = ["Normal", "Token space", "Shop space", "Back to start"]

# The Wii's RAM as Dolphin maps it: MEM1 (24 MB) and MEM2 (64 MB).
RAM_RANGES = [(0x80000000, 0x01800000), (0x90000000, 0x04000000)]
SCAN_CHUNK = 0x100000
RESCAN_SECONDS = 2.0
READ_SECONDS = 1.0 / 15
LIVE_SECONDS = 0.50


class Game:
    """The mod's block in Dolphin's memory: found by its signature, read as a snapshot."""

    def __init__(self):
        self.addr = None
        self.data = None
        self.status = "Waiting for Dolphin..."
        self._next_read = 0.0
        self._beats = {}
        self._beat_time = 0.0
        self._next_scan = 0.0
        self.live = False

    def _lost(self, status):
        # Leave this frame's snapshot readable if Dolphin closed mid-edit.
        self.addr = None
        self._beats.clear()
        self._beat_time = 0.0
        self.live = False
        self.status = status

    @staticmethod
    def _progress(new, old):
        return old is not None and 0 < (new - old) & 0xffffffff < 0x80000000

    def update(self, hint=None):
        now = time.monotonic()
        if now < self._next_read:
            return
        self.data = None
        self._next_read = now + RESCAN_SECONDS
        try:
            if self.addr is None:
                # DME can keep reporting an old process as hooked after Dolphin exits.
                if dme.is_hooked():
                    dme.un_hook()
                dme.hook()
                if not dme.is_hooked():
                    self._lost("Waiting for Dolphin. Start Wii Party X in PartyLauncher.")
                    return
                self.addr = next(self._scan(hint), None)
                if self.addr is None:
                    self._lost("Dolphin attached. Start Board Game Island with Wii Party X enabled.")
                    return
                self._next_scan = now + RESCAN_SECONDS
                self._beats = {self.addr: None}

            # A freed board block can retain a perfectly valid v2 header. If
            # progress stops, sample all candidates until one actually runs.
            if not self.live and now >= self._next_scan:
                self._next_scan = now + RESCAN_SECONDS
                for addr in self._scan(hint):
                    self._beats.setdefault(addr, None)
            elif hint is not None and hint not in self._beats and self._in_range(hint):
                self._beats[hint] = None

            for addr, old in list(self._beats.items()):
                data = dme.read_bytes(addr, BLOCK_SIZE)
                if len(data) != BLOCK_SIZE or not data.startswith(HEADER):
                    del self._beats[addr]
                    continue
                beat = struct.unpack_from(">I", data, OFF_HEARTBEAT)[0]
                self._beats[addr] = beat
                if self._progress(beat, old):
                    self.addr, self.data = addr, data
                    self._beat_time = now
                    self._beats = {addr: beat}
                    break
                if addr == self.addr:
                    self.data = data
                    if old != beat:
                        self._beat_time = 0.0
            if self.data is None:
                self._lost("Board state changed. Searching again...")
                self._next_read = now + READ_SECONDS
                return
        except (RuntimeError, OSError):
            self._lost("Lost Dolphin. Reconnecting...")
            return
        self._next_read = now + READ_SECONDS
        self.live = self._beat_time > 0 and now - self._beat_time < LIVE_SECONDS
        self.status = f"State at 0x{self.addr:08X}  -  " + ("on the board" if self.live else "waiting for board frames")

    @staticmethod
    def _in_range(addr):
        return addr % 4 == 0 and any(base <= addr <= base + size - BLOCK_SIZE for base, size in RAM_RANGES)

    @staticmethod
    def _valid(addr):
        try:
            return dme.read_bytes(addr, len(HEADER)) == HEADER
        except (RuntimeError, OSError):
            return False

    def _scan(self, hint=None):
        # The board logs its address on load. A previous run's log can have a stale address.
        if hint is not None and self._in_range(hint) and self._valid(hint):
            yield hint
        for base, size in RAM_RANGES:
            for off in range(0, size, SCAN_CHUNK):
                try:
                    chunk = dme.read_bytes(base + off, min(SCAN_CHUNK + 8, size - off))
                except RuntimeError:
                    break  # past the end of this RAM in this Dolphin
                at = chunk.find(SIGNATURE)
                while at >= 0:
                    if at % 4 == 0 and off + at + BLOCK_SIZE <= size and self._valid(base + off + at):
                        yield base + off + at
                    at = chunk.find(SIGNATURE, at + 1)
        return None

    # Snapshot reads.
    def u8(self, off):
        return self.data[off]

    def s16(self, off):
        return struct.unpack_from(">h", self.data, off)[0]

    def u16(self, off):
        return struct.unpack_from(">H", self.data, off)[0]

    def s32(self, off):
        return struct.unpack_from(">i", self.data, off)[0]

    def u32(self, off):
        return struct.unpack_from(">I", self.data, off)[0]

    def write(self, off, fmt, *values):
        self._next_read = 0.0
        if self.addr is None or self.data is None:
            return False
        payload = struct.pack(">" + fmt, *values)
        if off < OFF_FORCE_LANDING or off + len(payload) > BLOCK_SIZE:
            raise ValueError("Edit outside the v2 board mailbox")
        try:
            data = dme.read_bytes(self.addr, BLOCK_SIZE)
            if len(data) == BLOCK_SIZE and data.startswith(HEADER):
                beat = struct.unpack_from(">I", data, OFF_HEARTBEAT)[0]
                age = time.monotonic() - self._beat_time
                # Recheck at write time, including for an already-open edit.
                if not self.live or age >= LIVE_SECONDS or (beat - self.u32(OFF_HEARTBEAT)) & 0xffffffff > 60:
                    self.live = False
                    return False
                field = slice(off, off + len(payload))
                if data[field] != self.data[field]:
                    self.status = "The board changed that value. Refreshing..."
                    return False
                dme.write_bytes(self.addr + off, payload)
                return True
        except (RuntimeError, OSError):
            pass
        self._lost("Board disconnected. Reconnecting...")
        return False

    def command(self, command, player, space=0):
        if not self.data or self.u8(OFF_COMMAND) or not 0 <= player < 4:
            return False
        if command not in (1, 2, 3) or not 0 <= space <= 132:
            return False
        # A single aligned edit avoids publishing a command with a stale target.
        return self.write(OFF_COMMAND, "BBh", command, player, space)

    def player(self, i, off):
        return OFF_PLAYERS + i * PLAYER_SIZE + off


class LogTail:
    """The mod's lines of Dolphin's log, read as they are written."""

    def __init__(self):
        self.lines = collections.deque(maxlen=400)
        self.shops = []
        self.tokens = []
        self.blanks = []
        self.backs = []
        self.space_lists = {"shop": self.shops, "token": self.tokens, "blank": self.blanks,
                            "back": self.backs}
        self.address = None
        self._pos = 0
        self._last = 0.0

    def update(self):
        now = time.monotonic()
        if now - self._last < 0.5:
            return
        self._last = now
        try:
            with open(LOG_PATH, "rb") as f:
                if os.fstat(f.fileno()).st_size < self._pos:
                    self._pos = 0
                    self.lines.clear()
                    for spaces in self.space_lists.values():
                        spaces.clear()
                    self.address = None
                f.seek(self._pos)
                new = f.read()
        except OSError:
            return  # The launcher may be rotating the file.
        end = new.rfind(b"\n") + 1
        self._pos += end  # retry any partial message on the next read
        for line in new[:end].decode("utf-8", errors="replace").splitlines():
            tag = ISLAND_LOG_TAG if ISLAND_LOG_TAG in line else LOG_TAG
            at = line.find(tag)
            if at < 0:
                continue
            text = line[at + len(tag):]
            self.lines.append(text)
            if "game, block at " in text:
                for spaces in self.space_lists.values():
                    spaces.clear()
                try:
                    self.address = int(text.partition("block at ")[2].partition(",")[0], 16)
                except ValueError:
                    self.address = None
            elif " space: " in text:
                kind, _, value = text.partition(" space: ")
                spaces = self.space_lists.get(kind)
                if spaces is None:
                    continue
                try:
                    idx = int(value)
                except ValueError:
                    continue
                if idx not in spaces:
                    spaces.append(idx)


game = Game()
log = LogTail()
ui_state = {"minigame": 0, "give_item": 1, "log_follow": True, "cmd_player": 0, "cmd_space": 0}


def draw_players():
    turn = game.u8(OFF_TURN_PLAYER)
    flags = imgui.TableFlags_.borders.value | imgui.TableFlags_.row_bg.value
    if not imgui.begin_table("players", 6, flags):
        return
    for name in ["Player", "Tokens", "Item 1", "Item 2", "Item 3", "Slimed"]:
        imgui.table_setup_column(name)
    imgui.table_headers_row()
    for i in range(4):
        imgui.push_id(i)
        imgui.table_next_row()
        imgui.table_next_column()
        space = game.s16(OFF_SPACE_IDX + i * 2)
        label = f"P{i + 1}  sp {space}" + ("  <" if i == turn else "")
        if space in log.shops or (game.u8(OFF_ALL_SHOPS) and (space in log.tokens or space in log.blanks or space in log.backs)):
            imgui.text_colored(imgui.ImVec4(1.0, 0.55, 0.76, 1.0), label + " SHOP")
        elif space in log.tokens:
            imgui.text_colored(imgui.ImVec4(1.0, 0.84, 0.25, 1.0), label + " +3")
        elif space in log.backs:
            imgui.text_colored(imgui.ImVec4(0.45, 0.65, 1.0, 1.0), label + " BACK")
        else:
            imgui.text(label)
        imgui.table_next_column()
        imgui.set_next_item_width(-1)
        changed, tokens = imgui.input_int("##tokens", game.u16(game.player(i, P_TOKENS)), 5, 50)
        if changed:
            game.write(game.player(i, P_TOKENS), "H", max(0, min(TOKEN_MAX, tokens)))
        for slot in range(3):
            imgui.table_next_column()
            imgui.set_next_item_width(-1)
            item = game.u8(game.player(i, P_ITEMS) + slot)
            changed, item = imgui.combo(f"##item{slot}", min(item, len(ITEMS) - 1), ITEMS)
            if changed:
                game.write(game.player(i, P_ITEMS) + slot, "B", item)
        imgui.table_next_column()
        changed, cursed = imgui.checkbox("##cursed", game.u8(game.player(i, P_CURSED)) != 0)
        if changed:
            game.write(game.player(i, P_CURSED), "B", int(cursed))
        imgui.pop_id()
    imgui.end_table()

    if imgui.button("+20 tokens to everyone"):
        for i in range(4):
            game.write(game.player(i, P_TOKENS), "H", min(TOKEN_MAX, game.u16(game.player(i, P_TOKENS)) + 20))
    imgui.same_line()
    if imgui.button("Reset tokens to 0"):
        for i in range(4):
            game.write(game.player(i, P_TOKENS), "H", 0)
    imgui.set_next_item_width(140)
    _, ui_state["give_item"] = imgui.combo("##give", ui_state["give_item"], ITEMS)
    imgui.same_line()
    if imgui.button("Fill every empty slot with it"):
        for i in range(4):
            for slot in range(3):
                at = game.player(i, P_ITEMS) + slot
                if game.u8(at) == 0:
                    game.write(at, "B", ui_state["give_item"])


def draw_board():
    turn = game.u8(OFF_TURN_PLAYER)
    player = f"P{turn + 1}" if turn < 4 else "waiting"
    imgui.text(f"Round {game.s32(OFF_ROUND)}   Turn: {player}")
    imgui.text("Next direct landing (skips jumps):")
    force = game.s32(OFF_FORCE_LANDING)
    for value, name in enumerate(FORCE_LANDINGS):
        imgui.same_line()
        if imgui.radio_button(name, force == value):
            game.write(OFF_FORCE_LANDING, "i", value)
    changed, on = imgui.checkbox("Every plain space is a shop", game.u8(OFF_ALL_SHOPS) != 0)
    if changed:
        game.write(OFF_ALL_SHOPS, "B", int(on))
    imgui.same_line()
    changed, on = imgui.checkbox("Tint shop spaces purple", game.u8(OFF_TINT_SHOPS) != 0)
    if changed:
        game.write(OFF_TINT_SHOPS, "B", int(on))
    if game.u8(OFF_ALL_SHOPS):
        imgui.text_wrapped("All eligible spaces are shops until the override is turned off.")
    else:
        for kind, spaces in log.space_lists.items():
            if spaces:
                imgui.text_wrapped(f"{kind.title()} spaces ({len(spaces)})  " + ", ".join(map(str, sorted(spaces))))

    depths = [game.u8(game.player(i, 7)) for i in range(4)]
    imgui.text("Deeper Volcano: " + "  ".join(
        f"P{i+1} {'clear' if n == 255 else n or '-'}" for i, n in enumerate(depths)))
    changed, on = imgui.checkbox("Force next normal volcano exit to collapse",
                                 (game.u8(OFF_CAVE_FLAGS) & 1) != 0)
    if changed:
        game.write(OFF_CAVE_FLAGS, "B", (game.u8(OFF_CAVE_FLAGS) & ~1) | int(on))

    skies = ["Random", "Sunny", "Rain", "Storm", "Tailwind", "Fog", "Meteors", "Rainbow"]
    changed, weather = imgui.combo("Next round", min(game.u8(0x5a), 7), skies)
    if changed:
        game.write(0x5a, "B", weather)
    imgui.text("Volcano Test skips round weather." if game.u8(0x1b) else
               "Current weather: " + skies[min(game.u8(0x54), 7)])
    imgui.text("Warp runs before the next turn. Path nodes are skipped.")
    _, ui_state["cmd_player"] = imgui.combo("##cmdplayer", ui_state["cmd_player"], ["P1", "P2", "P3", "P4"])
    imgui.same_line()
    imgui.set_next_item_width(80)
    _, ui_state["cmd_space"] = imgui.input_int("Space", ui_state["cmd_space"], 1, 10)
    ui_state["cmd_space"] = max(0, min(132, ui_state["cmd_space"]))
    target = ui_state["cmd_player"]
    if imgui.button("Warp to space"):
        game.command(1, target, ui_state["cmd_space"])
    imgui.same_line()
    if imgui.button("Play next"):
        game.command(2, target)
    imgui.same_line()
    if imgui.button("Queue volcano test"):
        game.command(3, target)
    imgui.text_wrapped("Play next only swaps unplayed turns in this round.")
    armed = game.u8(OFF_CHECK_DOUBLES)
    if imgui.button("Cancel dice check" if armed else "Check 1 + 1, then 4"):
        game.write(OFF_CHECK_DOUBLES, "B", 0 if armed else target + 1)
    imgui.same_line()
    imgui.text(f"P{armed} armed" if armed else "Use Double Dice on this turn")
    imgui.text_wrapped("Use Double Dice on the selected player's next movement roll before leaving the board.")
    if game.u8(OFF_CAVE_FLAGS) & (0x10 << ui_state["cmd_player"]):
        imgui.text("Volcano test queued for next turn")
    if game.u8(OFF_COMMAND):
        imgui.text(f"Command {game.u8(OFF_COMMAND)} pending...")

    forced = game.s32(OFF_FORCE_MINIGAME)
    imgui.set_next_item_width(120)
    _, ui_state["minigame"] = imgui.input_int("Minigame id", ui_state["minigame"], 1, 10)
    imgui.same_line()
    if imgui.button("Force it"):
        game.write(OFF_FORCE_MINIGAME, "i", ui_state["minigame"])
    imgui.same_line()
    if imgui.button("Off"):
        game.write(OFF_FORCE_MINIGAME, "i", 0)
    imgui.text("Forced minigame: " + (str(forced) if forced else "off") + "  (picked whenever a draw has it)")


def draw_log():
    _, ui_state["log_follow"] = imgui.checkbox("Follow", ui_state["log_follow"])
    imgui.same_line()
    if imgui.button("Clear"):
        log.lines.clear()
    imgui.begin_child("log", imgui.ImVec2(0, 0), imgui.ChildFlags_.borders.value)
    for line in log.lines:
        imgui.text_unformatted(line)
    if ui_state["log_follow"]:
        imgui.set_scroll_here_y(1.0)
    imgui.end_child()


def gui(registered=True):
    log.update()
    game.update(log.address)
    if registered:
        imgui.text("END   Show / hide")
    else:
        imgui.text_wrapped("Another program has END. Using fallback key detection.")
    imgui.same_line()
    if imgui.small_button("Hide"):
        hello_imgui.get_runner_params().app_window_params.hidden = True
    imgui.text_wrapped(game.status)
    imgui.separator()
    if game.data is not None and game.live:
        if imgui.collapsing_header("Players", imgui.TreeNodeFlags_.default_open.value):
            draw_players()
        if imgui.collapsing_header("Board", imgui.TreeNodeFlags_.default_open.value):
            draw_board()
    if imgui.collapsing_header("Mod log", imgui.TreeNodeFlags_.default_open.value):
        draw_log()


def run_menu(hidden=False, session=None):
    """A standalone window or a companion for the lifetime of SDK play.py."""
    with MenuInstance() as instance:
        if instance.already_running:
            if not hidden:
                instance.show()
            print("Wii Party X Debug is already running. Press END to toggle it.", flush=True)
            return

        with EndKey() as key:
            params = hello_imgui.RunnerParams()
            params.platform_backend_type = hello_imgui.PlatformBackendType.glfw
            window = params.app_window_params
            window.window_title = TITLE
            window.window_geometry.size = (820, 720)
            window.window_geometry.position_mode = hello_imgui.WindowPositionMode.monitor_center
            window.top_most = True
            window.hidden = hidden and key.registered
            params.ini_disable = True
            params.fps_idling.fps_idle = 15
            hwnd = None

            def post_init():
                nonlocal hwnd
                hwnd = configure_window()

            def frame():
                # The running params are a copy of the ones passed to immapp.run().
                runner = hello_imgui.get_runner_params()
                if session is not None and session.poll() is not None:
                    runner.app_shall_exit = True
                    return
                app = runner.app_window_params
                toggle = key.toggled()
                show = instance.show_requested()
                if toggle or show:
                    restored = restore_minimized(hwnd)
                    app.hidden = False if show or restored else not app.hidden
                if not app.hidden:
                    gui(key.registered)

            params.callbacks.post_init = post_init
            params.callbacks.show_gui = frame
            if session is not None:
                # Closing the companion window during a play session should still allow END.
                def hide_on_close():
                    hello_imgui.get_runner_params().app_window_params.hidden = True
                    return False
                params.callbacks.confirm_exit = hide_on_close
            if key.registered:
                print("Wii Party X Debug ready. Press END to show or hide the menu.", flush=True)
            else:
                print("END is already in use. Opening the menu with fallback key detection.", flush=True)
            try:
                immapp.run(params)
            finally:
                if dme.is_hooked():
                    dme.un_hook()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Wii Party X Debug")
    parser.add_argument("--hidden", action="store_true", help="Wait for END before showing the menu.")
    run_menu(hidden=parser.parse_args().hidden)
