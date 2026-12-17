"""Exercise the compiled board callbacks in memory, without a disc or a running game.

Required test dependency: unicorn==2.1.4. Build mod/ first with the game's SDK.
Only project objects run here. The game, remote and drawing calls are test doubles.
"""
import itertools
import json
import math
import struct
import sys
import unittest

from build_release import MOD, SDK

try:
    import unicorn as uc
    import unicorn.ppc_const as ppc
except ImportError:
    raise unittest.SkipTest("Install unicorn==2.1.4 for the compiled board tests")

OBJECTS = MOD / "build" / "obj" / "mr001"
if not (SDK / "tools/python/wpcheck.py").is_file() or not (OBJECTS / "x_market.o").is_file():
    raise unittest.SkipTest("Compile the board with the Wii Party Mod SDK first")

sys.path.insert(0, str(SDK / "tools/python"))
try:
    from wpcheck import Elf
finally:
    sys.path.pop(0)

GAME, PAD, WINDOW, VTABLE = 0x80704000, 0x80707000, 0x80708000, 0x80708400
ISLAND, PLAYER, EXIT = 0x80709000, 0x8070A000, 0x8000F000
A, B, LEFT, RIGHT = 0x800, 0x400, 1, 2
LABELS = json.loads((MOD / "wpmod.json").read_text(encoding="utf-8"))["messages"]["en_EU"]


class Board:
    """Place the project objects in a scratch address space and stub game calls."""
    modules = ("x_board.o", "x_host.o", "x_market.o", "x_spaces.o")
    instruction_limit = 500000

    def __init__(self):
        self.cpu = uc.Uc(uc.UC_ARCH_PPC, uc.UC_MODE_PPC32 | uc.UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x900000)
        self.cpu.reg_write(ppc.UC_PPC_REG_MSR, 0x2000)  # floating point
        self.names, self.stubs, self.full, self.panes = {}, {}, {}, {}
        self.inputs, self.events = [], []
        self.crane = []
        self.ir, self.connected = False, True
        self.label = None
        self.space_manager = 0x80730000
        self.player_manager = 0x80734000
        self.start_space = 0x80732000
        self.link()
        # An external data symbol holds a nullable Space*, never a blr opcode.
        if "gWpLandedSpace" in self.names:
            self.word(self.names["gWpLandedSpace"], 0)
        self.word(self.names["sInstance__32Singleton<19IslandMessageWindow>"], WINDOW)
        self.word(WINDOW, VTABLE)
        for offset, name in ((0x9c,"guideVisible"),(0x248,"guideAlways"),(0x240, "setOpen"), (0x244, "isOpenAnimPlaying"), (0x24C, "isOpen")):
            self.word(VTABLE + offset, self.stub(name))
        self.cpu.mem_write(self.names["sFrameSpeed__6NdTime"], struct.pack(">f", 1 / 60))
        self.cpu.mem_write(self.names["sIsWideScreen__7NdVideo"], b"\1")
        self.cpu.hook_add(uc.UC_HOOK_CODE, self.on_call)

    def word(self, addr, value):
        self.cpu.mem_write(addr, struct.pack(">I", value & 0xFFFFFFFF))

    def read(self, addr):
        return struct.unpack(">I", self.cpu.mem_read(addr, 4))[0]

    def stub(self, name, addr=None):
        if addr is None:
            addr = 0x80300000 + len(self.stubs) * 16
        self.stubs[addr] = name.split("__")[0]
        self.full[addr] = name
        self.names[name] = addr
        self.word(addr, 0x4E800020)  # blr
        return addr

    def link(self):
        objects = []
        for index, filename in enumerate(self.modules):
            raw = (OBJECTS / filename).read_bytes()
            obj = Elf(raw)
            table = struct.unpack_from(">I", raw, 0x20)[0]
            stride = struct.unpack_from(">H", raw, 0x2E)[0]
            bases, local = {}, {}
            for i, section in enumerate(obj.sections):
                if not section["flags"] & 2:  # SHF_ALLOC
                    continue
                start = 0x80400000 + index * 0x80000 + i * 0x10000
                bases[i] = start
                if section["type"] != 8:  # SHT_NOBITS stays zeroed
                    offset = struct.unpack_from(">I", raw, table + stride * i + 16)[0]
                    self.cpu.mem_write(start, raw[offset:offset + section["size"]])
            for sym in obj.symbols:
                if sym["shndx"] not in bases:
                    continue
                addr = bases[sym["shndx"]] + sym["value"]
                local[sym["index"]] = self.names[sym["name"]] = addr
                if sym["name"] == "wpLog__FPCce":
                    self.stub(sym["name"], addr)
                if sym["type"] == 2:
                    # Unicorn lacks Gekko paired singles. Ignore only extra stack
                    # spills, retaining the standard double saves and restores.
                    for pc in range(addr, addr + sym["size"], 4):
                        op = self.read(pc)
                        if op >> 26 in (56, 60) and (op >> 16) & 31 == 1:
                            self.word(pc, 0x60000000)
                        # Larger frames use psq_stx/psq_lx with r1+r0. Require
                        # the matching scalar save/load of the same register.
                        indexed = op & 0xfc1fffff
                        reg = op & 0x03e00000
                        if indexed == 0x1001000e and self.read(pc-4) >> 16 == (0xd8010000 | reg) >> 16:
                            self.word(pc, 0x60000000)
                        if indexed == 0x1001000c and self.read(pc+4) >> 16 == (0xc8010000 | reg) >> 16:
                            self.word(pc, 0x60000000)
            objects.append((obj, bases, local))
        for obj, bases, local in objects:
            for sec, offset, idx, kind, addend in obj.relocations:
                if sec not in bases:
                    continue
                name = obj.symbols[idx - 1]["name"]
                pc = bases[sec] + offset
                target = local.get(idx, self.names.get(name))
                value = (target if target is not None else self.stub(name)) + addend
                if kind == 1:  # ADDR32
                    self.word(pc, value)
                elif kind == 10:  # REL24
                    self.word(pc, (self.read(pc) & 0xFC000003) | ((value - pc) & 0x03FFFFFC))
                elif kind in (4, 6):  # ADDR16_LO, ADDR16_HA
                    half = value if kind == 4 else (value + 0x8000) >> 16
                    self.cpu.mem_write(pc, struct.pack(">H", half & 0xFFFF))
                else:
                    raise AssertionError(f"Unsupported relocation {kind} for {name}")

    def string(self, addr):
        return bytes(self.cpu.mem_read(addr, 96)).split(b"\0")[0].decode()

    def reg(self, i):
        return self.cpu.reg_read(ppc.UC_PPC_REG_0 + i)

    def put(self, i, value):
        self.cpu.reg_write(ppc.UC_PPC_REG_0 + i, value & 0xFFFFFFFF)

    def on_call(self, cpu, pc, size, data):
        name = self.stubs.get(pc)
        if not name:
            return
        full = self.full.get(pc, name)
        obj, arg, index = self.reg(3), self.reg(4), self.reg(5)
        if name.startswith(("_savegpr_", "_restgpr_")):
            for i in range(int(name.split("_")[-1]), 32):
                addr = self.reg(11) - 4 * (32 - i)
                if name.startswith("_save"):
                    self.word(addr, self.reg(i))
                else:
                    self.put(i, self.read(addr))
        elif name in ("wpLog", "region", "show", "close", "playSe", "sleepV", "changeMotion",
                      "SetTranslate", "SetScale", "xCavernProgress", "xCavernCloseMeter", "showNumber"):
            pass
        elif name == "guideAlways":
            self.word(0x80778000,arg)
            self.guide_seen = getattr(self,"guide_seen",False) or bool(arg)
        elif name in ("xWeatherAnimate","guideVisible","xWeatherCave","xCavernTick"):
            pass
        elif name == "xWeatherResume":
            self.events.append(("resume",index))
        elif name == "xWeatherStart":
            self.sky=index
            self.weather_started=getattr(self,"weather_started",0)+1
        elif name == "xWeatherReturn":
            self.weather_returned=getattr(self,"weather_returned",0)+1
        elif name in ("setNumberVisible","setVisible"):
            self.events.append((name,obj,arg))
        elif name in ("setMatTexture","getMatTexObj","setMatTexObj"):
            self.events.append((name,obj))
            self.put(3,int(obj not in getattr(self,"bad_materials",())))
        elif name == "setIdle":
            # PAL setIdle writes STATE_IDLE before choosing the idle animation.
            self.word(obj+0x2fc,0)
        elif name == "xGateHud":
            self.cursor=struct.unpack(">d",struct.pack(">Q",cpu.reg_read(ppc.UC_PPC_REG_FPR1)))[0]
            self.gate = obj
            self.events.append((name,obj))
        elif name == "bind":
            self.word(obj, 0x80729000)
        elif name == "xCavernHide":
            self.cavern = False
        elif name == "xCavernShow":
            self.cavern = True
        elif name == "xCavernMeter":
            self.events.append((name, obj))
        elif name in ("pushPose", "popPose", "snapToGoal"):
            self.events.append((name, obj))
        elif name=="setCaveView":
            self.events.append((name,arg,index))
        elif name == "xSlimeGag":
            self.events.append((name, obj, arg, self.read(ISLAND+0xe0), self.read(ISLAND+0xe4)))
        elif name == "getSpace" and hasattr(self, "locations"):
            self.put(3, self.locations[obj])
        elif name == "addCrowd":
            self.events.append((name, obj, arg, index, self.reg(6)))
        elif name == "isBusy":
            self.put(3, 0)
        elif name in ("showSpaceAreas", "showSpaceBg"):
            self.events.append((name, obj, arg, index))
        elif name in ("setTurnHudVisible", "updateRanks"):
            self.events.append((name, arg))
        elif name == "hideNumber":
            self.events.append((name, obj))
        elif name=="startEventRoll":
            self.events.append((name,obj,arg))
        elif name=="setFaceDiePlayers":
            self.events.append((name,arg,index,self.reg(6),self.reg(7)))
        elif name=="isDone":
            self.roll_poll+=1
            self.put(3,self.roll_poll>self.roll_frames)
        elif name=="getDieValue":
            self.put(3,self.snail_face)
        elif name=="cancelRoll":
            self.events.append((name,))
        elif name == "getRollTotal":
            self.put(3, self.read(obj+0x6c))
        elif name == "setPlayerResult":
            self.events.append((name, obj, arg))
        elif name == "waitFade":
            self.events.append((name,))
        elif name == "xCraneCarry":
            assert arg == PLAYER
            self.events.append((name, index))
        elif name == "xCraneStart":
            self.crane = []
            self.put(3, 0x80765000)
        elif name == "xEscape":
            assert obj == 0x80765000 and arg == ISLAND and index == PLAYER
            self.crane.append("escape")
        elif name == "xCranePose":
            assert obj == 0x80765000 and arg == PLAYER
            self.crane.append(tuple(struct.unpack(">d", struct.pack(">Q", cpu.reg_read(reg)))[0]
                                    for reg in (ppc.UC_PPC_REG_FPR1, ppc.UC_PPC_REG_FPR2)))
        elif name == "xCraneEnd":
            assert obj == 0x80765000
            self.crane.append(None)
        elif name == "xPlayerScreen":
            self.put(3, 0)
        elif name in ("getStepsLeft", "getDistance"):
            self.put(3, 0)
        elif full == "getInstance__12SpaceManagerFv":
            self.put(3, self.space_manager)
        elif full == "getInstance__13PlayerManagerFv":
            self.put(3, self.player_manager)
        elif name == "getStartSpace":
            self.put(3, self.start_space)
        elif name in ("fadeOutBlack", "fadeInBlack"):
            self.events.append((name,))
        elif name in ("setSpace", "setPlayerSpaceIdx", "spreadPlayersOnSpace", "moveCameraToSpace"):
            self.events.append((name, obj, arg))
        elif name in ("syncBody", "placeAllPlayers"):
            self.events.append((name, obj))
        elif name == "frandmod":
            self.put(3, getattr(self, "random_value", 0) % obj)
        elif name == "getIdx" and obj == PLAYER:
            self.put(3, getattr(self, "turn_index", 0))
        elif name == "isPlayerCpu":
            self.put(3, int(getattr(self,"cpu_player",False)))
        elif name in ("getPlayerPad", "getIdx", "isOpenAnimPlaying", "getSpace"):
            self.put(3, 0)
        elif name == "getPlayer":
            self.put(3, getattr(self, "rival", PLAYER))
        elif name == "getTurnPlayer":
            self.put(3, getattr(self,"turn_player",PLAYER))
        elif name == "getSpaceByIdx":
            self.put(3, self.start_space)
        elif name in ("open", "complete"):
            self.put(3, 1)
        elif name == "wpBoardSave":
            self.put(3, getattr(self,"save_address",GAME))
        elif name == "load":
            self.word(0x80760000, 0x80761000)
            self.put(3, 0x80760000)
        elif name == "pane":
            key = self.string(obj), arg
            self.put(3, self.panes.setdefault(key, 0x80710000 + 512 * len(self.panes)))
        elif name == "sin":
            value = struct.unpack(">d", struct.pack(">Q", cpu.reg_read(ppc.UC_PPC_REG_FPR1)))[0]
            cpu.reg_write(ppc.UC_PPC_REG_FPR1, struct.unpack(">Q", struct.pack(">d", math.sin(value)))[0])
        elif name == "getHold":
            self.put(3, getattr(self, "held", 0) & arg)
        elif name == "hasFlag":
            self.put(3, getattr(self, "flags", {}).get(obj, 0) & arg)
        elif name == "getKPad":
            self.put(3, PAD)
        elif name == "isDpdEnabled":
            self.put(3, self.ir)
        elif name == "setDpdEnabled":
            self.ir = bool(arg)
        elif name == "isConnected":
            self.put(3, self.connected)
        elif name == "getTrig":
            key, x, y = self.inputs.pop(0)
            if callable(key):
                key=key()
            self.cpu.mem_write(PAD + 0xFE, b"\2" if self.ir else b"\0")
            self.cpu.mem_write(PAD + 0xC0, struct.pack(">ff", x, y))
            self.put(3, key)
        elif name == "getText":
            self.put(3, 0x80700000 if self.string(obj) in LABELS else 0)
        elif name in ("showMessage", "showMessageNoWait"):
            self.label = self.string(arg)
            self.events.append((name, self.label))
        elif name in ("setNumberArg", "setPlayerNameArg", "setMessageArg"):
            if self.label is None or obj != WINDOW:
                raise AssertionError(f"{name} before loading message text (Dolphin PC 0x803f58d0)")
            self.events.append((name, index, self.string(arg) if name == "setMessageArg" else arg))
        elif name == "isOpen":
            self.put(3, self.label is not None)
        elif name in ("wait", "setOpen"):
            self.events.append((name, self.label))
            self.label = None
        elif name == "xShowTokens":
            self.events.append(("credit", index, self.reg(6), self.reg(7), self.reg(8)))
        else:
            raise AssertionError(f"Unhandled game call {name}")

    def run(self, name, *args):
        pc = next(addr for key, addr in self.names.items() if key.split("__")[0] == name)
        self.cpu.reg_write(ppc.UC_PPC_REG_LR, EXIT)
        self.put(1, 0x80880000)
        for i, arg in enumerate(args, 3):
            self.put(i, arg)
        self.events = []
        self.cpu.emu_start(pc, EXIT, count=self.instruction_limit)
        if self.cpu.reg_read(ppc.UC_PPC_REG_PC) != EXIT or self.label is not None:
            raise AssertionError(f"{name} did not finish cleanly")
        return self.events

    def wallet(self, tokens, bag=(0, 0, 0)):
        self.cpu.mem_write(GAME + 0x30, struct.pack(">H3B3x", tokens, *bag))

    def inventory(self):
        return struct.unpack(">H3B", self.cpu.mem_read(GAME + 0x30, 5))

    def shop(self, *buttons, cpu=False):
        self.inputs = [step if isinstance(step, tuple) else (step, 0, 0) for step in buttons]
        self.run("xVisitShop", 0, GAME + 0x30, cpu)
        return self.inventory()


class BoardTests(unittest.TestCase):
    def setUp(self):
        self.board = Board()

    def test_solo_volcano_turns(self):
        b = self.board
        proc, pm, versus = 0x80750000, b.player_manager, 0x80731000
        b.word(ISLAND+0x98, pm)
        b.run("X_boardStart", proc, 1, 0)
        b.inputs = [(B,0,0)]
        b.run("X_introWelcome", ISLAND)
        self.assertEqual(b.run("X_skipMinigame", 0), [("setPlayerResult",i,i) for i in range(4)])
        self.assertEqual(b.reg(3),1)
        b.run("X_boardStart", proc, 0, 1)
        b.word(proc+0x1ec,1)
        b.word(proc+0x1f0,3)
        b.run("X_roundResults",proc)
        order = [b.read(proc+0x224+i*0x1a0) for i in range(4)]
        self.assertEqual(order,[0,1,2,3])
        self.assertEqual(b.read(proc+0x1f0),0)
        self.assertEqual(b.cpu.mem_read(GAME+0x29,1),b"\0")
        self.assertEqual(b.inventory()[0],5)
        b.word(versus+0x40,3)
        for i in range(40):
            b.word(b.names["gWpLandedSpace"],versus if i%2 else 0)
            b.run("X_turnEnd",ISLAND,PLAYER)
            self.assertEqual(b.read(b.names["gWpLandedSpace"]),0)
            # PAL playTurns increments the island slot before nextTurn
            # wraps the manager cursor and chooses its camera target.
            slot = b.read(ISLAND+0xec)+1
            self.assertLess(slot,4)
            b.word(ISLAND+0xec,slot)
            cursor = (b.read(pm+0x1cc)+1)%4
            self.assertEqual(order[cursor],0)
            b.word(pm+0x1cc,cursor)
            b.run("X_soloPrepared",ISLAND)
            self.assertEqual((b.read(ISLAND+0xec),b.read(pm+0x1cc)),(0,0))

    def test_normal_game_keeps_minigames_and_turns(self):
        b = self.board
        b.run("X_boardStart",0,1,0)
        b.inputs = [(A,0,0)]
        b.run("X_introWelcome",ISLAND)
        b.cpu.mem_write(GAME+0x2f,bytes([16]))  # one-off debug queue
        self.assertEqual(b.run("X_skipMinigame",0),[])
        self.assertEqual(b.reg(3),0)
        b.word(ISLAND+0x98,b.player_manager)
        b.word(ISLAND+0xec,2)
        b.word(b.player_manager+0x1cc,2)
        b.word(b.names["gWpLandedSpace"],b.start_space)
        b.word(b.start_space+0x40,3)
        b.run("X_turnEnd",ISLAND,PLAYER)
        b.run("X_soloPrepared",ISLAND)
        self.assertEqual(b.read(b.names["gWpLandedSpace"]),b.start_space)
        self.assertEqual((b.read(ISLAND+0xec),b.read(b.player_manager+0x1cc)),(2,2))

    def test_load_message_before_arguments(self):
        b = self.board
        b.inputs = [(A, 0, 0)]
        self.assertEqual(b.run("X_introWelcome", ISLAND), [
            ("showMessageNoWait", "m001_910"), ("setNumberArg", 0, 5), ("setOpen", "m001_910")])
        self.assertEqual(b.cpu.mem_read(GAME + 0x2f, 1), bytes([0]))

    def test_bag_leave_or_use(self):
        b = self.board
        # B or 2 leaves the bag: the item stays.
        for key in (B, 0x100):  # 0x100: the 2 button
            b.wallet(12, (2, 0, 0))
            b.inputs = [(key, 0, 0)]
            self.assertEqual(b.run("X_turnStart", ISLAND, PLAYER), [])
            self.assertEqual(b.inventory(), (12, 2, 0, 0))
        # A uses the chosen item, after the used-item message.
        b.wallet(12, (2, 0, 0))
        b.inputs = [(A, 0, 0)]
        events = b.run("X_turnStart", ISLAND, PLAYER)
        self.assertEqual(events[:4], [
            ("showMessage", "m001_907"), ("setPlayerNameArg", 0, 0),
            ("setMessageArg", 1, "m001_951"), ("wait", "m001_907")])
        self.assertEqual(b.inventory(), (12, 0, 0, 0))

    def test_present_minigame_once_and_clamp_space_reward(self):
        b = self.board
        b.wallet(15)
        b.cpu.mem_write(GAME + 0x29, bytes([15, 10, 6, 3, 1]))
        self.assertEqual(b.run("X_turnStart", ISLAND, PLAYER), [("credit", 0, 10, 15, 1)])
        self.assertEqual(b.run("X_turnStart", ISLAND, PLAYER), [])
        self.assertEqual(b.cpu.mem_read(GAME + 0x29, 1), b"\x0e")
        b.word(b.names["gWpLandedSpace"], 0x80731000)
        for tokens, credit in ((5, 3), (998, 1), (999, 0)):
            b.wallet(tokens)
            b.word(GAME + 0x10, 1)
            self.assertEqual(b.run("X_turnEnd", ISLAND, PLAYER), [("credit", 0, credit, tokens + credit, 0)])
            self.assertEqual(b.inventory()[0], tokens + credit)
            self.assertEqual(b.read(GAME + 0x10), 0)

    def test_lucky_die_product(self):
        b = self.board
        first, extra, face = 0x80740000, 0x80740010, 0x80741000
        b.wallet(12, (3, 0, 0))  # Lucky Die
        b.inputs = [(A, 0, 0)]
        b.run("X_turnStart", ISLAND, PLAYER)
        b.word(first, 2)
        b.word(extra, 1)
        b.run("X_moveDice", 0, first, extra)
        self.assertEqual((b.read(first), b.read(extra)), (0, 0))
        b.run("X_moveThirdDie", 0, face)
        self.assertEqual(b.read(face), 0xffffffff)
        for i in range(6):
            b.word(face, i)
            b.run("X_diceFace", 0, face)
            self.assertEqual(b.read(face), i)
        roller, entries, d1, d2 = 0x80742000, 0x80743000, 0x80744000, 0x80745000
        b.word(roller + 0x18, entries)
        b.word(roller + 0x1c, 2)
        b.word(entries, d1)
        b.word(entries + 32, d2)
        for a in range(1, 7):
            for c in range(1, 7):
                b.cpu.mem_write(roller+0x35, bytes([a,c,0,2,0]))
                b.cpu.mem_write(roller+0x74, bytes([1]))
                b.cpu.mem_write(d1+0x1c0, bytes([a]))
                b.cpu.mem_write(d2+0x1c0, bytes([c]))
                b.cpu.mem_write(roller+0x30, bytes([5]))
                b.run("xMultiplyRoll", roller)
                self.assertEqual(b.cpu.mem_read(roller+0x74, 1), bytes([0]))
                self.assertEqual((b.read(roller+0x6c)+a+c) & 0xffffffff, a*c)
                b.word(roller+0x6c, a+c)
                for state in (11, 13, 14):
                    b.cpu.mem_write(roller+0x30, bytes([state]))
                    b.run("xMultiplyRoll", roller)
                    self.assertEqual(b.read(roller+0x6c), a*c)
                    self.assertEqual(b.cpu.mem_read(roller+0x35, 3), bytes([a*c,0,0]))
        b.run("X_moveRolled", 0)
        b.word(roller+0x6c, 12)
        b.run("xMultiplyRoll", roller)
        self.assertEqual(b.read(roller+0x6c), 12)

    def volcano_board(self):
        b = self.board
        b.run("X_boardStart", 0, 1, 0)
        b.locations = {PLAYER: 0x80733000}
        b.skull = 0x80734000
        b.word(b.skull + 0x40, 7)
        # PAL msh26 -> msh27 as observed in Dolphin. Both links point to 19.
        b.word(b.start_space + 0x40, 4)
        b.cpu.mem_write(b.start_space + 0x38, bytes([18]))
        b.cpu.mem_write(b.skull + 0x38, bytes([19]))
        b.word(b.start_space + 0xa0, 0x80735000)
        b.word(b.start_space + 0xa4, 2)
        b.word(b.start_space + 0xa8, 2)
        b.word(0x80735000, b.skull)
        b.word(0x80735004, b.skull)
        b.word(ISLAND + 0x9c, 0x80741000)
        return b

    def test_volcano_rejects_real_fork(self):
        b = self.volcano_board()
        b.word(0x80735004, 0x80736000)
        b.held = 0x200
        events = b.run("X_turnStart", ISLAND, PLAYER)
        self.assertIn(("showMessage", "m001_915"), events)
        self.assertNotIn(("setSpace", PLAYER, b.start_space), events)
        self.assertEqual(b.cpu.mem_read(GAME+0x2e, 1), bytes([0]))

    def test_volcano_guarantee_is_personal_and_once(self):
        b = self.volcano_board()
        b.inputs = [(B, 0, 0)]
        b.run("X_introWelcome", ISLAND)
        b.run("X_turnStart", ISLAND, PLAYER)
        b.run("X_moveRolled", 0)
        b.random_value = 3  # normally a safe exit
        goal = 0x80739000
        b.flags = {goal: 0xa0000, b.start_space: 0x20000}
        b.turn_index = 1
        b.run("X_turnStart", ISLAND, PLAYER)
        self.assertEqual(b.run("X_caveGoal", PLAYER, goal), [])
        self.assertEqual(b.reg(3), 0)
        self.assertEqual(b.cpu.mem_read(GAME+0x2e, 1), bytes([1]))
        b.run("X_boardStart", 0, 0, 1)
        b.turn_index = 0
        b.locations[PLAYER] = b.start_space
        b.word(0x80735000, goal)
        b.word(b.start_space + 0xa4, 1)
        self.assertIn(("showMessage", "m001_921"), b.run("X_turnStart", ISLAND, PLAYER))
        b.run("X_moveRolled", 0)
        b.cpu.mem_write(b.start_space+0x38, bytes([123]))
        b.word(b.start_space+0x40, 0)
        self.assertIn(("showMessage", "m001_918"), b.run("X_caveGoal", PLAYER, goal))
        self.assertEqual(b.cpu.mem_read(GAME+0x2e, 1), bytes([0]))
        self.assertEqual(b.cpu.mem_read(GAME+0x37, 1), bytes([100]))
        b.cpu.mem_write(GAME+0x37, bytes([255]))
        b.run("X_caveGoal", PLAYER, goal)
        self.assertEqual(b.run("X_caveGoal", PLAYER, goal), [])
        self.assertEqual(b.reg(3), 0)

    def test_volcano_shortcut_and_queue(self):
        b = self.volcano_board()
        first, extra, face = 0x80740000, 0x80740010, 0x80741000
        for shortcut in ("welcome", "hold", "debug"):
            b.word(b.start_space + 0xa4, 1 if shortcut == "hold" else 2)
            b.held = 0x200 if shortcut == "hold" else 0
            if shortcut == "welcome":
                b.inputs = [(B, 0, 0)]
                self.assertIn(("showMessage", "m001_916"), b.run("X_introWelcome", ISLAND))
                b.run("X_boardStart", 0, 0, 1)  # back from the minigame
                self.assertEqual(b.cpu.mem_read(GAME + 0x2f, 1), bytes([16]))
            if shortcut == "debug":
                b.cpu.mem_write(GAME + 0x50, bytes([3, 0, 0, 0]))
                self.assertEqual(b.run("xDebugCommand", ISLAND), [])
                self.assertEqual(b.cpu.mem_read(GAME + 0x2f, 1), bytes([16]))
            events = b.run("X_turnStart", ISLAND, PLAYER)
            self.assertIn(("showMessage", "m001_914"), events)
            self.assertIn(("setSpace", PLAYER, b.start_space), events)
            self.assertEqual(b.cpu.mem_read(GAME + 0x2f, 1), bytes([0]))
            b.word(extra, 1)  # first place gold die
            b.run("X_moveDice", 0, first, extra)
            self.assertEqual(b.read(first), 0)
            self.assertEqual(b.read(extra), 0xffffffff)
            b.word(face, 0)
            b.run("X_diceFace", 0, face)
            self.assertEqual(b.read(face), 4)
            b.run("X_moveRolled", 0)
            b.held = 0
            self.assertEqual(b.run("X_turnStart", ISLAND, PLAYER), [])
            b.word(extra, 1)
            b.run("X_moveDice", 0, first, extra)
            self.assertEqual(b.read(extra), 1)

    def test_banner_and_mandatory_gate(self):
        b=self.board
        b.run("X_boardStart",0,1,0)
        b.word(ISLAND+0x98,b.player_manager)
        b.word(PLAYER+0x2e8,b.start_space)
        b.cpu.mem_write(b.start_space+0x38,bytes([123]))
        b.flags={b.start_space:0x20000}
        b.locations={PLAYER:b.start_space}
        b.cpu.mem_write(GAME+0x37,bytes([91]))
        b.run("X_soloPrepared",ISLAND)
        b.run("X_volcanoBanner",PLAYER)
        self.assertTrue(b.cavern)
        b.run("X_turnStart",ISLAND,PLAYER)
        roller=0x80742000
        b.word(b.player_manager+0x1bc,roller)
        b.word(roller+0x6c,1)
        b.run("X_moveRolled",0)
        b.run("X_climbStep",PLAYER)
        for _ in range(15):
            b.run("xAdvanceClimb")
        self.assertEqual(b.gate,1)
        start=b.cursor
        b.inputs=[(0,0,0)]*8+[(A,0,0)]+[(0,0,0)]*50+[(A,0,0)]
        for _ in range(8):
            b.run("xAdvanceClimb")
        self.assertGreater(b.cursor,start)
        self.assertEqual(b.read(PLAYER+0x2fc),17)
        b.run("xAdvanceClimb")
        self.assertEqual(b.gate,2)
        for _ in range(145):
            if b.read(PLAYER+0x2fc)!=17:
                break
            self.assertEqual(b.cpu.mem_read(GAME+0x37,1)[0],90)
            b.run("xAdvanceClimb")
        self.assertEqual(b.gate,0)
        self.assertEqual(b.read(PLAYER+0x2fc),10)

    def test_cave_depth(self):
        b = self.board
        b.run("X_boardStart", 0, 1, 0)
        b.cpu.mem_write(b.start_space+0x38, bytes([123]))
        b.word(PLAYER+0x2e8, b.start_space)
        b.word(ISLAND+0x98, b.player_manager)
        roller = 0x80742000
        b.word(b.player_manager+0x1bc, roller)
        b.word(roller+0x48, 0x80743000)
        goal = 0x80739000
        b.flags = {goal: 0xa0000, b.start_space: 0x20000}
        b.locations = {PLAYER: b.start_space}
        b.run("X_turnStart", ISLAND, PLAYER)
        self.assertEqual(b.run("X_caveGoal", PLAYER, b.start_space), [])
        for n in (1, 2, 3):
            b.random_value = n
            self.assertEqual(b.run("X_caveGoal", PLAYER, goal), [])
            self.assertEqual(b.reg(3), 0)
        b.random_value = 0
        events = b.run("X_caveGoal", PLAYER, goal)
        self.assertEqual(b.reg(3), 1)
        self.assertLess(events.index(("hideNumber", roller)), events.index(("showMessage", "m001_917")))
        self.assertIn(("showMessage", "m001_918"), events)
        self.assertIn(("setSpace", PLAYER, b.start_space), events)
        self.assertEqual(b.cpu.mem_read(GAME+0x37, 1), bytes([100]))
        b.run("X_climbStep", PLAYER)
        self.assertEqual(b.read(PLAYER+0x300), 0)
        b.cpu_player=True
        b.gate=0
        gates=0
        remaining = 100
        for roll in (1, 11, 7, 36, 36, 12):
            b.run("X_boardStart", 0, 0, 1)
            self.assertIn(("xCavernMeter", remaining), b.run("X_turnStart", ISLAND, PLAYER))
            self.assertTrue(b.cavern)
            b.word(roller+0x6c, roll)
            b.run("X_moveRolled", 0)
            b.run("X_climbStep", PLAYER)
            self.assertEqual(b.read(PLAYER+0x2fc), 17)
            self.assertEqual(b.cpu.mem_read(GAME+0x37,1)[0],remaining)
            steps = min(remaining, roll)
            walking=0
            for frame in range(steps*16+500):
                walking+=not b.gate
                events = b.run("xAdvanceClimb")
                if ("xGateHud",3) in events:
                    gates+=1
                if any(e[0]=="xCavernMeter" for e in events):
                    remaining -= 1
                    self.assertIn(("xCavernMeter", remaining or 255), events)
                if b.read(PLAYER+0x2fc)!=17:
                    break
            self.assertAlmostEqual(walking, steps*15, delta=1)
            self.assertEqual(b.read(PLAYER+0x2fc), 10 if remaining else 9)
            self.assertEqual(b.read(PLAYER+0x300), 0 if remaining else 1)
            b.run("X_climbStopped",PLAYER,b.start_space)
            self.assertEqual(b.reg(3), int(remaining>0))
            if remaining:
                b.run("X_turnEnd",ISLAND,PLAYER)
                self.assertTrue(b.cavern)
            b.run("X_caveView", 0, 0, 0)
            self.assertFalse(b.cavern)
        self.assertEqual(gates,10)
        self.assertEqual(remaining,0)
        b.random_value = 0
        self.assertIn(("showMessage", "m001_920"), b.run("X_caveGoal", PLAYER, goal))
        self.assertEqual(b.reg(3), 0)
        self.assertEqual(b.cpu.mem_read(GAME+0x37, 1), bytes([0]))

    def test_last_gate_repeated_miss_then_exit(self):
        b=self.board
        b.run("X_boardStart",0,1,0)
        b.word(ISLAND+0x98,b.player_manager)
        b.word(PLAYER+0x2e8,b.start_space)
        b.cpu.mem_write(b.start_space+0x38,bytes([123]))
        b.flags={b.start_space:0x20000}
        b.locations={PLAYER:b.start_space}
        b.cpu.mem_write(GAME+0x37,b"\1")
        b.run("X_turnStart",ISLAND,PLAYER)
        roller=0x80742000
        b.word(b.player_manager+0x1bc,roller)
        b.word(roller+0x6c,36)
        b.run("X_moveRolled",0)
        b.run("X_climbStep",PLAYER)
        for _ in range(15):
            b.run("xAdvanceClimb")
        for attempt in range(3):
            self.assertEqual(b.gate,1)
            b.inputs=[(A,0,0)]
            b.run("xAdvanceClimb")
            self.assertEqual(b.gate,2)
            for _ in range(45):
                self.assertEqual(b.read(PLAYER+0x2fc),17)
                b.run("xAdvanceClimb")
                if b.gate==1: break
        for _ in range(100):
            b.inputs=[(A if -96<b.cursor<-72 else 0,0,0)]
            b.run("xAdvanceClimb")
            if b.gate==0: break
        self.assertEqual(b.gate,0)
        self.assertEqual(b.read(PLAYER+0x2fc),9)
        self.assertEqual(b.read(PLAYER+0x300),1)

    def test_invalid_warp_ignored(self):
        b=self.board
        for idx in (-1,256,32767):
            b.cpu.mem_write(GAME+0x50,bytes([1,1])+struct.pack(">h",idx))
            self.assertEqual(b.run("xDebugCommand",ISLAND),[])
            self.assertEqual(b.cpu.mem_read(GAME+0x50,1)[0],0)

    def test_debug_warp_command(self):
        b = self.board
        b.word(b.space_manager+0x24,0x80730500)
        b.word(b.space_manager+0x28,1)
        b.word(0x80730500,b.start_space)
        b.cpu.mem_write(b.start_space+0x38,b"\x0c")
        b.cpu.mem_write(GAME + 0x50, bytes([1, 1]) + struct.pack(">h", 12))  # warp P2 to space 12
        events = b.run("xDebugCommand", ISLAND)
        self.assertEqual(b.cpu.mem_read(GAME + 0x50, 1), b"\0")  # the command is cleared
        self.assertEqual(events, [
            ("setSpace", PLAYER, b.start_space), ("setPlayerSpaceIdx", ISLAND, 1),
            ("placeAllPlayers", b.player_manager), ("syncBody", PLAYER),
            ("moveCameraToSpace", ISLAND, b.start_space)])
        # No command: nothing happens.
        self.assertEqual(b.run("xDebugCommand", ISLAND), [])
        b.turn_player=0x80751000
        for at in (0,7,132,255):
            b.cpu.mem_write(GAME+0x50,bytes([1,1,0,at]))
            self.assertEqual(b.run("xDebugCommand",ISLAND),[])
        b.cpu.mem_write(GAME+0x50,bytes([1,1,0,12]))
        b.cpu.mem_write(GAME+0x2e,b"\x03\x30")
        self.assertEqual(b.run("xDebugCommand",ISLAND),events[:-1])
        self.assertEqual(b.cpu.mem_read(GAME+0x2e,2),b"\x01\x10")

    def test_jump_defers_forced_shop_until_direct_landing(self):
        b = self.board
        b.wallet(18)
        b.word(GAME + 0x10, 2)
        b.word(b.names["gWpLandedSpace"], 0)
        b.inputs = [(A, 0, 0)]
        b.run("X_turnEnd", ISLAND, PLAYER)
        self.assertEqual(b.read(GAME + 0x10), 2)
        self.assertEqual(b.inventory(), (18, 0, 0, 0))
        self.assertEqual(len(b.inputs), 1)
        b.word(b.names["gWpLandedSpace"], 0x80731000)
        b.run("X_turnEnd", ISLAND, PLAYER)
        self.assertEqual(b.read(GAME + 0x10), 0)
        self.assertEqual(b.inventory(), (10, 1, 0, 0))

    def test_four_cards_with_dpad_and_pointing(self):
        b = self.board
        for i, cost in enumerate((8, 15, 10, 12)):
            b.wallet(cost)
            self.assertEqual(b.shop(*([RIGHT] * i), A), (0, i + 1, 0, 0))
            for wide in (False, True):
                b.cpu.mem_write(b.names["sIsWideScreen__7NdVideo"], bytes([wide]))
                b.wallet(30)
                x = (130 * i - 195) * (0.75 if wide else 1) / 320
                self.assertEqual(b.shop(0, (0, x, -0.14), (A, x, -0.14)), (30 - cost, i + 1, 0, 0))
                self.assertFalse(b.ir)
                for press in ((0,A),(A,)):
                    b.wallet(999)
                    self.assertEqual(b.shop(*[(k,x,-.14) for k in press]),(999-cost,i+1,0,0))
                    self.assertFalse(b.ir)

    def test_live_bag_edits_never_use_an_unseen_item(self):
        b=self.board
        def edited(bag):
            def apply():
                b.wallet(12,bag)
                return A
            return apply
        for updated in ((0,0,0),(3,0,0),(0,0,1)):
            b.wallet(12,(2,0,0))
            b.inputs=[(edited(updated),0,0),(B,0,0)]
            self.assertEqual(b.run("X_turnStart",ISLAND,PLAYER),[])
            self.assertEqual(b.inventory(),(12,*updated))
            self.assertEqual(b.cpu.mem_read(GAME+0x35,1),b"\0")
        b.wallet(12,(0,1,0))
        b.inputs=[(edited((2,1,0)),0,0)]
        b.run("X_turnStart",ISLAND,PLAYER)
        self.assertEqual(b.inventory(),(12,2,0,0))
        self.assertEqual(b.cpu.mem_read(GAME+0x35,1),b"\1")

    def weather_round(self,mode):
        b=self.board
        proc=0x80750000
        b.run("X_boardStart",proc,0,1)
        for i in range(4):
            b.word(proc+0x224+i*0x1a0,i)
        b.random_value=mode
        b.run("X_roundResults",proc)
        b.random_value=0
        return b

    def test_versus_reload_keeps_weather_payout_and_no_repeat_strike(self):
        proc=0x80750000
        b=self.weather_round(2)
        before=b.cpu.mem_read(GAME+0x29,4)
        # Recreate the board module, keeping only the documented board block.
        fresh=Board()
        fresh.cpu.mem_write(GAME,bytes(b.cpu.mem_read(GAME,0x5c)))
        fresh.cpu.mem_write(proc+0x1f4,b"\1")
        fresh.run("X_boardStart",proc,0,1)
        fresh.run("X_roundResults",proc)
        self.assertEqual(fresh.cpu.mem_read(GAME+0x29,4),before)
        fresh.turn_index=2
        events=fresh.run("X_turnStart",ISLAND,PLAYER)
        self.assertIn(("resume",2),events)
        self.assertIn(("showMessage","m001_937"),events)
        self.assertNotIn(("showMessage","m001_932"),events)
        fresh.run("X_boardStart",proc,0,1)
        self.assertNotIn(("showMessage","m001_937"),fresh.run("X_turnStart",ISLAND,PLAYER))

    def test_next_weather_consumed_once(self):
        self.board.cpu.mem_write(GAME+0x5a,b"\7")
        self.weather_round(1)
        self.assertEqual(bytes(self.board.cpu.mem_read(GAME+0x2a,4)),bytes([20,12,6,2]))
        self.weather_round(1)
        self.assertEqual(self.board.cpu.mem_read(GAME+0x54,1),b"\2")

    def test_rain_requires_unmarked_blank(self):
        b=self.weather_round(1)
        b.word(PLAYER+0x2e8,b.start_space)
        for tile in (1,4,9,22):
            b.cpu.mem_write(b.start_space+0x38,bytes([tile]))
            b.run("X_turnStart",ISLAND,PLAYER)
            b.run("X_moveDice",0,0x80740000,0x80740010)
            roller=0x80742000
            b.cpu.mem_write(roller+0x30,bytes([11]))
            b.word(roller+0x6c,3)
            b.run("xWeatherRoll",roller)
            self.assertEqual(b.read(roller+0x6c),3+(tile==22))

    def test_rank_dice_replaced_and_item_consumed(self):
        b=self.board
        b.run("X_boardStart",0,1,0)
        first,extra,third=0x80740000,0x80740010,0x80741000
        for rank in (1,2,3,-1):
            for item in (1,2,3):
                b.wallet(999,(0,0,item))
                b.inputs=[(A,0,0)]
                b.run("X_turnStart",ISLAND,PLAYER)
                b.word(first,3)
                b.word(extra,rank)
                b.word(third,2)
                b.run("X_moveDice",0,first,extra)
                b.run("X_moveThirdDie",0,third)
                self.assertEqual((b.read(first),b.read(extra),b.read(third)),(0,0,0 if item==2 else 0xffffffff))
                b.run("X_moveRolled",0)
                self.assertEqual(b.cpu.mem_read(GAME+0x35,1),b"\0")

    def test_weather_forecast_rewards_and_lightning(self):
        for mode in range(7):
            b=self.weather_round(mode)
            self.assertEqual(bytes(b.cpu.mem_read(GAME+0x2a,4)),
                             bytes([20,12,6,2] if mode==6 else [10,6,3,1]))
            b.turn_index=0
            events=b.run("X_turnStart",ISLAND,PLAYER)
            self.assertIn(("showMessage","m001_93"+str(mode)),events)
            self.assertEqual(b.sky,mode)
            self.assertTrue(b.guide_seen)
            self.assertEqual(b.weather_started,mode+1)
            self.assertEqual(b.weather_returned,mode+1)
            self.assertEqual(b.read(0x80778000),0)
            self.assertEqual(b.run("X_turnStart",ISLAND,PLAYER),[])
            if mode==2:
                b.turn_index=2
                events=b.run("X_turnStart",ISLAND,PLAYER)
                self.assertIn(("showMessage","m001_937"),events)
                self.assertIn(("setNumberArg",1,3),events)
                self.assertEqual(b.run("X_turnStart",ISLAND,PLAYER),[])
            if mode==6:
                b.word(b.names["gWpLandedSpace"],b.start_space)
                b.word(GAME+0x10,1)
                self.assertIn(("credit",0,6,b.inventory()[0]+6,0),b.run("X_turnEnd",ISLAND,PLAYER))
                self.assertEqual(b.weather_started,mode+1)
                self.assertEqual(b.weather_returned,mode+1)

    def test_forecast_line_budget(self):
        for mode in range(7):
            lines=LABELS["m001_"+str(930+mode)].splitlines()
            self.assertLessEqual(len(lines),3)
            self.assertLessEqual(max(map(len,lines)),21)
            self.assertLessEqual(len(lines[-1]),19)

    def test_weather_rolls(self):
        first,extra,roller=0x80740000,0x80740010,0x80742000
        for mode,flag,bonus in [(0,0,0),(1,0,1),(1,1,0),(3,0,2),(4,0,0)]:
            b=self.weather_round(mode)
            b.word(PLAYER+0x2e8,b.start_space)
            b.word(b.start_space+0xbc,flag)
            b.run("X_turnStart",ISLAND,PLAYER)
            b.run("X_moveDice",0,first,extra)
            b.word(roller+0x6c,7)
            b.cpu.mem_write(roller+0x68,bytes([1]))
            b.cpu.mem_write(roller+0x30,bytes([5]))
            b.word(roller+0x48,0x80745000)
            b.word(b.player_manager+0x1bc,roller)
            b.word(roller+0x18,0x80743000)
            b.word(roller+0x1c,1)
            b.word(0x80743000,0x80744000)
            events=b.run("xWeatherRoll",roller)
            if mode==4:
                self.assertIn(("setVisible",0x80744000,0),events)
                self.assertEqual(b.cpu.mem_read(roller+0x68,1)[0],1)
            self.assertEqual(b.read(roller+0x6c),7)
            for state in ((11,15) if mode==4 else (11,12,14)):
                b.cpu.mem_write(roller+0x30,bytes([state]))
                b.run("xWeatherRoll",roller)
                self.assertEqual(b.read(roller+0x6c),7+bonus)
                self.assertEqual(b.cpu.mem_read(roller+0x68,1)[0],int(mode!=4))
            events=b.run("X_moveRolled",0)
            if mode==4:
                self.assertEqual(b.cpu.mem_read(roller+0x68,1)[0],1)
                self.assertEqual(b.cpu.mem_read(roller+0x30,1)[0],14)
            self.assertEqual(b.run("xWeatherRoll",roller),[])

    def test_fog_doubles_keep_native_bonus_and_clear_for_next_player(self):
        b=self.weather_round(4)
        r,panel,entry,die=0x80742000,0x80745000,0x80743000,0x80744000
        b.word(b.player_manager+0x1bc,r)
        b.word(r+0x4c,panel)
        b.word(r+0x18,entry)
        b.word(r+0x1c,1)
        b.word(entry,die)
        for pair,bonus,already_added in itertools.product(range(1,7),range(1,7),(False,True)):
            b.run("X_moveDice",0,0x80740000,0x80740010)
            b.cpu.mem_write(r+0x68,bytes([1]))
            b.cpu.mem_write(r+0x75,bytes([1]))
            b.cpu.mem_write(r+0x35,bytes([bonus,0,0,1,0]))
            b.word(panel+0x19c,3)  # WAIT_THIRD
            b.word(panel+0x1a0,2*pair)
            b.word(r+0x6c,bonus+2*pair*already_added)
            for state in (10,2,3,4,5,11,11):
                b.cpu.mem_write(r+0x30,bytes([state]))
                self.assertNotIn(("setVisible",die,0),b.run("xWeatherRoll",r))
                self.assertEqual(b.cpu.mem_read(r+0x68,1)[0],1)
            self.assertEqual(b.read(r+0x6c),2*pair+bonus)
            self.assertEqual(b.read(panel+0x1a0),2*pair)
            self.assertEqual(b.cpu.mem_read(r+0x35,1)[0],bonus)
            # Native SHOW_DICE needs an untouched subtotal and bonus.
            for state in (12,13,14):
                b.cpu.mem_write(r+0x30,bytes([state]))
                b.run("xWeatherRoll",r)
            b.run("X_moveRolled",0)
            self.assertEqual(b.read(r+0x6c),2*pair+bonus)
        b.run("X_moveDice",1,0x80740000,0x80740010)
        b.cpu.mem_write(r+0x75,bytes([0]))
        b.cpu.mem_write(r+0x39,bytes([1]))
        for state in (3,4,5,11):
            b.cpu.mem_write(r+0x30,bytes([state]))
            events=b.run("xWeatherRoll",r)
            self.assertEqual(("setVisible",die,0) in events,state>=5)
        self.assertEqual(b.cpu.mem_read(r+0x68,1)[0],0)
        b.run("X_moveRolled",1)
        self.assertEqual(b.cpu.mem_read(r+0x68,1)[0],1)

    def test_tailwind_doubles_display(self):
        b=self.weather_round(3)
        roller,display=0x80742000,0x80745000
        for pair,third in itertools.product(range(1,7),repeat=2):
            b.run("X_moveDice",0,0x80740000,0x80740010)
            b.word(roller+0x4c,display)
            b.cpu.mem_write(roller+0x75,b"\x01")
            b.cpu.mem_write(roller+0x30,bytes([11]))
            b.cpu.mem_write(roller+0x35,bytes([third,0,0,1,0]))
            b.word(roller+0x6c,2*pair+third)
            b.word(display+0x1a0,2*pair)
            b.run("xWeatherRoll",roller)
            # PAL DiceNumber2::addDieValue appends the bonus die to the pair.
            face=b.cpu.mem_read(roller+0x35,1)[0]
            self.assertEqual(face,third)
            b.word(display+0x1a0,b.read(display+0x1a0)+face)
            b.cpu.mem_write(roller+0x30,bytes([12]))
            b.run("xWeatherRoll",roller)
            self.assertEqual(b.read(display+0x1a0),2*pair+third+2)
            self.assertEqual(b.read(display+0x1a0),b.read(roller+0x6c))
            b.run("X_moveRolled",0)

    def test_all_item_faces_with_tailwind(self):
        # The native roller supplies the sum. Exercise item selection hooks,
        # display fields, doubles suppression, and repeated RESULT frames.
        b=self.weather_round(3)
        r=0x80742000
        for item,count in [(1,2),(2,3),(3,2)]:
            for values in itertools.product(range(1,7),repeat=count):
                b.cpu.mem_write(GAME+0x35,bytes([item]))
                b.run("X_moveDice",0,0x80740000,0x80740010)
                b.cpu.mem_write(r+0x35,bytes(values).ljust(3,b"\0")+bytes([count,0]))
                b.cpu.mem_write(r+0x74,b"\1\0")
                b.run("X_diceThrown",r)
                self.assertEqual(b.cpu.mem_read(r+0x74,1)[0],int(item==1))
                b.word(r+0x6c,sum(values))
                total=(math.prod(values) if item==3 else sum(values))+2
                for state in (11,12,14):
                    b.cpu.mem_write(r+0x30,bytes([state]))
                    b.run("xMultiplyRoll",r)
                    b.run("xWeatherRoll",r)
                    self.assertEqual(b.read(r+0x6c),total)
                    self.assertEqual(bytes(b.cpu.mem_read(r+0x35,3)),bytes([total,0,0]))
                b.run("X_moveRolled",0)

    def test_tailwind_lucky_climb(self):
        b=self.weather_round(3)
        roller=0x80742000
        b.word(b.player_manager+0x1bc,roller)
        b.word(ISLAND+0x98,b.player_manager)
        b.word(PLAYER+0x2e8,b.start_space)
        b.cpu.mem_write(b.start_space+0x38,bytes([123]))
        b.flags={b.start_space:0x20000}
        b.locations={PLAYER:b.start_space}
        b.cpu.mem_write(GAME+0x37,bytes([100]))
        b.run("X_turnStart",ISLAND,PLAYER)
        b.cpu.mem_write(GAME+0x35,bytes([3]))
        b.run("X_moveDice",0,0x80740000,0x80740010)
        b.cpu.mem_write(roller+0x35,bytes([6,3,0,2,0]))
        b.word(roller+0x6c,9)
        for state in (11,12,14):
            b.cpu.mem_write(roller+0x30,bytes([state]))
            b.run("xMultiplyRoll",roller)
            b.run("xWeatherRoll",roller)
            self.assertEqual(b.read(roller+0x6c),20)
            self.assertEqual(bytes(b.cpu.mem_read(roller+0x35,3)),bytes([20,0,0]))
        b.run("X_moveRolled",0)
        b.run("X_climbStep",PLAYER)
        self.assertEqual(b.read(PLAYER+0x300),20)
        self.assertEqual(b.cpu.mem_read(GAME+0x37,1)[0],100)

    def test_weather_meteors_and_cleanup(self):
        b=self.board
        sm,slots,base=b.space_manager,0x80730500,0x80731000
        b.word(sm+0x24,slots)
        b.word(sm+0x28,7)
        for i,idx in enumerate([22,55,70,5,21,56,11]):
            tile=base+256*i
            b.word(slots+4*i,tile)
            b.cpu.mem_write(tile+0x38,bytes([idx]))
            b.word(tile+0x90,0x80763000)
            b.word(tile+0x94,0x80762000)
        b.run("X_spacesBuilt",sm)
        self.weather_round(5)
        hazards=[]
        for i in range(7):
            b.run("xSpaceKind",base+256*i,0)
            if b.reg(3)==4:
                hazards.append(base+256*i)
        self.assertEqual(len(hazards),3)
        b.random_value=2
        b.run("xWeatherSpaces",1)
        for tile in hazards:
            b.run("xSpaceKind",tile,0)
            self.assertEqual(b.reg(3),4)
        b.run('xSpaceKind',base+256*6,0)
        self.assertEqual(b.reg(3),1)
        b.wallet(2)
        b.word(b.names["gWpLandedSpace"],hazards[0])
        events=b.run("X_turnEnd",ISLAND,PLAYER)
        self.assertIn(("setNumberArg",1,2),events)
        self.assertEqual(b.inventory()[0],0)
        events=b.run("xWeatherSpaces",0)
        self.assertEqual(events.count(("setMatTexObj",0x80762000)),3)
        for tile in hazards:
            b.run("xSpaceKind",tile,0)
            self.assertEqual(b.reg(3),0)

    def test_plain_spaces_and_landing(self):
        b = self.board
        manager, slots, space = 0x80730000, 0x80730100, 0x80731000
        # mr001 SpaceManager::mSpaces and the mIdx, mType and mFlags fields.
        b.word(manager + 0x24, slots)
        b.word(manager + 0x28, 26)
        # Follow the PAL board's walking order. The last two fixtures have a
        # non-blank type and a special flag respectively, even with known IDs.
        route = [11, 22, 33, 44, 55, 66, 70, 1, 4, 5, 8, 9, 10, 16, 21, 23,
                 28, 54, 56, 58, 61, 64, 65, 67]
        for i, idx in enumerate(route + [11, 44]):
            b.word(slots + 4*i, space + i*256)
            b.cpu.mem_write(space + i*256 + 0x38, bytes([idx]))
            b.word(space + i*256 + 0x90,0x80763000)
            b.word(space + i*256 + 0x94,0x80762000+i*4)
        b.word(space + 24*256 + 0x40, 1)
        b.word(space + 25*256 + 0xBC, 1)
        b.run("X_spacesBuilt", manager)

        def kinds(override):
            result = []
            for i in range(26):
                b.run("xSpaceKind", space + i*256, override)
                result.append(b.reg(3))
            return result

        normal = kinds(0)
        self.assertEqual(normal[:5], [1, 0, 1, 2, 0])
        self.assertEqual(normal[-2:], [0, 0])
        self.assertEqual([normal[:24].count(k) for k in range(4)], [6, 10, 6, 2])
        self.assertEqual(kinds(1), [2]*24 + [0, 0])
        self.assertEqual(kinds(0), normal)
        b.wallet(18, (4, 1, 0))
        for i, kind in enumerate(normal):
            if kind in (2, 3):
                continue
            b.word(b.names["gWpLandedSpace"], space + i*256)
            b.wallet(18, (4, 1, 0))
            events = b.run("X_turnEnd", ISLAND, PLAYER)
            self.assertEqual(events, [("credit", 0, 3, 21, 0)] if kind == 1 else [])
            self.assertEqual(b.inventory(), (21 if kind == 1 else 18, 4, 1, 0))

        # Repaint once with a missing token model, a shop with no material
        # and a failed GX binding on the Back to Start tile.
        b.word(space+0x94,0)
        b.word(space+3*256+0x90,0)
        b.bad_materials={0x80762000+11*4}
        b.run("xWeatherSpaces",0)
        for i in (0,3,11):
            b.word(b.names["gWpLandedSpace"],space + i*256)
            self.assertEqual(b.run("X_turnEnd",ISLAND,PLAYER),[])
            self.assertEqual(b.inventory(),(18,4,1,0))

    def test_snail_roll_all_rivals_and_wait_timeout(self):
        b=self.board
        r=0x80742000
        b.word(b.player_manager+0x1bc,r)
        b.word(r+0x54,4)
        b.roll_frames=4
        for user,face in itertools.product(range(4),range(6)):
            b.snail_face=face
            b.roll_poll=0
            events=b.run("xRollSnailTarget",PLAYER,user)
            rivals=[p for p in range(4) if p!=user]
            self.assertEqual(events[0][0],"startEventRoll")
            self.assertEqual(events[1],("setFaceDiePlayers",user,*rivals))
            self.assertEqual(b.reg(3),rivals[face//2])
        b.roll_frames=1040
        b.roll_poll=0
        b.cpu.mem_write(r+0x30,bytes([2]))
        self.assertNotIn(("cancelRoll",),b.run("xRollSnailTarget",PLAYER,0))
        b.cpu_player=True
        b.roll_poll=0
        self.assertIn(("cancelRoll",),b.run("xRollSnailTarget",PLAYER,0))
        b.roll_frames=0
        b.word(r+0x1c,1)  # Stale die from a previous roll.
        b.run("xRollSnailTarget",PLAYER,0)
        self.assertEqual(b.reg(3),0xffffffff)
        b.word(r+0x54,3)
        self.assertEqual(b.run("xRollSnailTarget",PLAYER,0),[])
        self.assertEqual(b.reg(3),0xffffffff)

    def test_slime_across_cave_boundary(self):
        for inside in (0,1):
            b=self.board
            b.run("X_boardStart",0,1,0)
            b.rival=PLAYER+0x1000
            home,dest,camera=0x80731000,0x80732000,0x80741000
            b.locations={PLAYER:home,b.rival:dest}
            b.flags={home if inside else dest:0x20000}
            b.cpu.mem_write(GAME+0x37+(0 if inside else 16),bytes([60]))
            b.word(ISLAND+0x18,camera-16)
            b.word(ISLAND+0x1c,1)
            b.word(camera-16,camera)
            b.word(ISLAND+0xe0,PLAYER)
            b.word(ISLAND+0xe4,home)
            events=b.run("xSlimeCutscene",ISLAND,PLAYER,2)
            self.assertEqual([e for e in events if e[0]=="setCaveView"],
                             [("setCaveView",1-inside,1),("setCaveView",inside,1)])
            self.assertEqual(b.cavern,bool(inside))
            self.assertEqual(b.read(ISLAND+0xe0),PLAYER)
            self.assertEqual(b.read(ISLAND+0xe4),home)

    def test_slime_camera_returns_to_thrower(self):
        b = self.board
        b.rival = PLAYER + 0x1000
        home, dest, camera, scene = 0x80731000, 0x80732000, 0x80741000, 0x80742000
        b.locations = {PLAYER: home, b.rival: dest}
        b.word(ISLAND + 0x18, camera - 16)
        b.word(ISLAND + 0x1c, 1)
        b.word(camera - 16, camera)
        b.word(ISLAND + 0x9c, scene)
        b.word(ISLAND + 0xe0, PLAYER)
        b.word(ISLAND + 0xe4, home)
        self.assertEqual(b.run("xSlimeCutscene", ISLAND, PLAYER, 2), [
            ("pushPose", camera), ("fadeOutBlack",), ("moveCameraToSpace", ISLAND, dest),
            ("showSpaceAreas", scene, dest, 1), ("showSpaceBg", scene, dest, 1),
            ("fadeInBlack",), ("xSlimeGag", b.rival, camera, 0, dest),
            ("fadeOutBlack",), ("moveCameraToSpace", ISLAND, home),
            ("showSpaceAreas", scene, home, 1), ("showSpaceBg", scene, home, 1),
            ("popPose", camera), ("snapToGoal", camera), ("fadeInBlack",)])
        self.assertEqual(b.read(ISLAND + 0xe0), PLAYER)
        self.assertEqual(b.read(ISLAND + 0xe4), home)

    def test_back_to_start_space(self):
        b = self.board
        island_map = 0x80741000
        b.word(ISLAND + 0x9C, island_map)
        space = 0x80731000
        b.cpu.mem_write(space + 0x38, bytes([9]))  # mIdx: the Back to Start space
        b.word(b.names["gWpLandedSpace"], space)
        events = b.run("X_turnEnd", ISLAND, PLAYER)
        self.assertEqual(events, [
            ("setTurnHudVisible", 0), ("showMessage", "m001_911"), ("setPlayerNameArg", 0, 0), ("wait", "m001_911"),
            ("xCraneCarry", 1), ("waitFade",), ("setSpace", PLAYER, b.start_space),
            ("setPlayerSpaceIdx", ISLAND, 0), ("placeAllPlayers", b.player_manager),
            ("syncBody", PLAYER), ("moveCameraToSpace", ISLAND, b.start_space),
            ("showSpaceAreas", island_map, b.start_space, 1),
            ("showSpaceBg", island_map, b.start_space, 1),
            ("updateRanks", 0), ("fadeInBlack",), ("xCraneCarry", 0),
            ("showMessage", "m001_912"), ("setPlayerNameArg", 0, 0), ("wait", "m001_912"),
            ("addCrowd", 0, 64, 36, 12)])
        self.assertEqual(b.crane[0], "escape")
        self.assertIn((0, 1), b.crane[1:])
        self.assertGreater(b.crane[-2][0], 5)
        self.assertEqual(b.crane[-2][1], 0)
        self.assertIsNone(b.crane[-1])
        # A forced landing reaches it from any space, once.
        b.cpu.mem_write(space + 0x38, bytes([44]))
        b.word(PLAYER + 0x300, 5)
        b.word(GAME + 0x10, 3)
        b.word(b.names["gWpLandedSpace"], space)
        self.assertEqual(b.run("X_turnEnd", ISLAND, PLAYER)[1:4],
                         [("showMessage", "m001_911"), ("setPlayerNameArg", 0, 0), ("wait", "m001_911")])
        self.assertEqual(b.read(GAME + 0x10), 0)

        self.assertEqual(b.read(PLAYER + 0x300), 0)

    def test_dpad_overrides_stationary_pointer(self):
        b = self.board
        b.ir = True
        b.wallet(30)
        self.assertEqual(b.shop(0, (0, .45, 0), (LEFT, .45, 0), (A, .454, 0)), (20, 3, 0, 0))
        self.assertTrue(b.ir)

    def test_buy_cancel_blocked_and_disconnected(self):
        b = self.board
        b.wallet(15, (3, 0, 4))
        self.assertEqual(b.shop(RIGHT, B), (15, 3, 0, 4))
        self.assertEqual(b.shop(RIGHT, A), (0, 3, 2, 4))
        b.wallet(6)
        self.assertEqual(b.shop(A, B), (6, 0, 0, 0))
        self.assertEqual(b.shop(cpu=True), (6, 0, 0, 0))
        b.wallet(30, (2, 1, 4))
        self.assertEqual(b.shop(A, B), (30, 2, 1, 4))
        self.assertEqual(b.shop(cpu=True), (30, 2, 1, 4))
        b.wallet(8)
        self.assertEqual(b.shop(cpu=True), (0, 1, 0, 0))
        b.wallet(30)
        b.connected = False
        self.assertEqual(b.shop(*([A] * 140)), (30, 0, 0, 0))
        self.assertFalse(b.ir)
