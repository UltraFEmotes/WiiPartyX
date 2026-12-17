"""PPC roll integration using the local SDK's actual DiceNumber screens.

The panel animation callbacks and game renderer are stubs. DiceRoller (not
shipped in the SDK) and walking are still separate live acceptance checks.
"""
import itertools
import json
import math
import unittest
import zipfile

from test_board import Board, GAME, ISLAND, MOD, SDK, PLAYER


ROLLER, PANEL, VTABLE = 0x80742000, 0x80745000, 0x80748000
FIRST, EXTRA, FACE = 0x80740000, 0x80740010, 0x80740020


class DiceBoard(Board):
    modules = Board.modules + (SDK / "lib/rel/wp/common/Screen.o",)

    def __init__(self):
        super().__init__()
        self.word(PANEL, VTABLE)
        for offset, op in ((0x5c, "animationDone"), (0x2ec, "playAnimation"),
                           (0x328, "ordinaryDigits"), (0x32c, "pairDigits")):
            self.word(VTABLE + offset, self.stub(op))
        self.word(ISLAND+0x98, self.player_manager)
        self.word(self.player_manager+0x1bc, ROLLER)
        self.word(self.player_manager+0x1c0, 0x80752000)
        self.word(self.player_manager+0x1c4, 4)
        self.digits = []

    def on_call(self, cpu, pc, size, data):
        name = self.stubs.get(pc)
        if name == "animationDone":
            self.put(3, 1)
        elif name in ("ordinaryDigits", "pairDigits"):
            self.digits.append((self.reg(4), self.reg(5)))
        elif name == "playAnimation":
            self.events.append((name, self.reg(4)))
        elif name == "showNumber":
            self.events.append((name, self.reg(4)))
        else:
            super().on_call(cpu, pc, size, data)

    def panel(self, symbol, *args):
        self.names["panelCall"] = self.names[symbol]
        self.run("panelCall", PANEL, *args)
        return self.reg(3)

    def stage(self, state):
        self.cpu.mem_write(ROLLER+0x30, bytes([state]))
        return self.run("X_calc", ISLAND)

    def weather(self, mode):
        self.run("X_boardStart", 0x80750000, 0, 1)
        self.random_value = mode
        self.run("X_roundResults", 0x80750000)

    def move(self, item=0, player=0):
        self.cpu.mem_write(GAME+0x35+8*player, bytes([item]))
        self.cpu.mem_write(ROLLER+0x39, bytes([player]))
        self.cpu.mem_write(ROLLER+0x68, b"\1")
        self.cpu.mem_write(ROLLER+0x74, b"\1\0")
        self.run("X_moveDice", player, FIRST, EXTRA)


class DiceTests(unittest.TestCase):
    def test_abort_fog_and_no_stale_pair(self):
        b=DiceBoard()
        b.weather(4)
        b.move(0)
        b.word(ROLLER+0x48,PANEL)
        b.stage(11)
        self.assertEqual(b.cpu.mem_read(ROLLER+0x68,1),b"\0")
        b.stage(15)
        b.run("X_moveRolled",1)
        self.assertEqual(b.cpu.mem_read(ROLLER+0x68,1),b"\0")
        self.assertEqual(b.run("X_turnEnd",ISLAND,PLAYER),[])
        self.assertEqual(b.cpu.mem_read(ROLLER+0x68,1),b"\1")
        self.assertEqual(b.cpu.mem_read(ROLLER+0x30,1),b"\x0e")
        b.cpu.mem_write(GAME+0x5b,b"\1")
        b.move(1)
        b.run("X_turnEnd",ISLAND,PLAYER)
        b.word(FACE,5)
        b.run("X_diceFace",0,FACE)
        self.assertEqual(b.read(FACE),5)
        self.assertEqual(b.cpu.mem_read(GAME+0x35,1),b"\0")

    def test_store_reacquire_then_final_ranking_quiescence(self):
        b=DiceBoard()
        b.weather(4)
        b.stage(0)
        self.assertEqual(b.read(GAME+12),1)
        b.cpu.mem_write(GAME+0x50,b"\2\3\0\0")
        b.cpu.mem_write(GAME+0x5a,b"\7\1")
        b.run("X_boardStore",0x80750000)
        b.stage(0)
        self.assertEqual((b.read(GAME),b.read(GAME+12)),(0,1))
        self.assertEqual(b.cpu.mem_read(GAME+0x50,1),b"\0")
        self.assertEqual(b.cpu.mem_read(GAME+0x5a,2),b"\7\0")
        addr=0x80757000
        b.save_address=addr
        b.cpu.mem_write(addr,bytes(b.cpu.mem_read(GAME,0x5c)))
        b.cpu.mem_write(addr+0x50,b"\1\3\0\7") # stale command from previous release
        b.cpu.mem_write(0x80750000+0x1f4,b"\1")
        b.run("X_boardStart",0x80750000,0,1)
        b.stage(0)
        self.assertEqual((b.read(addr),b.read(addr+8),b.read(addr+12)),(0x57505844,2,2))
        self.assertEqual(b.read(GAME+12),1)
        self.assertEqual(b.cpu.mem_read(addr+0x50,1),b"\0")
        self.assertEqual(b.cpu.mem_read(addr+0x54,1),b"\5")
        base=b.player_manager+0x1d0
        for i in range(4):
            b.word(base+4*i,i)
        b.cpu.mem_write(addr+0x50,b"\2\3\0\0")
        b.cpu.mem_write(ISLAND+0x122,b"\1")
        for _ in range(2): b.stage(0)
        self.assertEqual([b.read(base+4*i) for i in range(4)],list(range(4)))
        self.assertEqual((b.read(addr),b.read(addr+12)),(0,2))
        self.assertEqual(b.cpu.mem_read(addr+0x50,1),b"\0")

    def test_play_next_only_reorders_future_slots(self):
        b=DiceBoard()
        b.weather(0)
        pm=b.player_manager
        order=[1,0,3,2]
        for slot in (-1,0,1,2,3,4):
            for p in range(4):
                b.word(ISLAND+0xec,slot)
                b.word(pm+0x1cc,slot)
                for i,v in enumerate(order): b.word(pm+0x1d0+4*i,v)
                b.cpu.mem_write(GAME+0x50,bytes([2,p,0,0]))
                b.stage(0)
                expected=order.copy()
                if 0<=slot<3 and order.index(p)>slot:
                    expected[slot+1],expected[order.index(p)]=p,expected[slot+1]
                self.assertEqual([b.read(pm+0x1d0+4*i) for i in range(4)],expected)
                self.assertEqual(b.cpu.mem_read(GAME+0x50,1),b"\0")

    def test_sdk_pair_animation_and_next_hud(self):
        b = DiceBoard()
        for mode, initial, bonus, flag in itertools.product((0, 3, 4), (4, 6), (4,), (0, 1)):
            with self.subTest(weather=mode, initial=initial, doubles_flag=flag):
                b.weather(mode)
                b.cpu.mem_write(GAME+0x5b, b"\1")
                b.move(1)
                b.word(ROLLER+0x4c, PANEL)
                b.cpu.mem_write(ROLLER+0x38, b"\2")
                for idx in (0, 1):
                    b.word(FACE, 5)
                    b.run("X_diceFace", idx, FACE)
                    self.assertEqual(b.read(FACE), 4)  # physical one
                b.stage(5)
                self.assertEqual(b.cpu.mem_read(ROLLER+0x74, 1), b"\1")
                b.digits.clear()
                b.panel("setDiceValues__11DiceNumber2Fll", 1, 1)
                for _ in range(2):
                    b.panel("calc__11DiceNumber2Fv")
                self.assertEqual((b.read(PANEL+0x19c), b.read(PANEL+0x1a0)), (3, 2))
                b.run("X_doublesKind", 0, FIRST)
                b.run("X_diceFace", 0, FACE)
                self.assertEqual(b.read(FACE), 3)  # physical four
                b.cpu.mem_write(ROLLER+0x75, bytes([flag]))
                b.cpu.mem_write(ROLLER+0x35, bytes([bonus, 0, 0, 1]))
                b.word(ROLLER+0x6c, initial)
                for state in (10, 1, 2, 3, 4, 5, 11, 11):
                    b.stage(state)
                self.assertEqual(b.cpu.mem_read(ROLLER+0x68, 1), b"\1")
                face = b.cpu.mem_read(ROLLER+0x35, 1)[0]
                self.assertEqual(face, bonus)
                b.panel("addDieValue__11DiceNumber2Fl", face)
                for state in (12, 13, 14):
                    b.panel("calc__11DiceNumber2Fv")
                    b.stage(state)
                expected = 8 if mode == 3 else 6
                self.assertEqual((b.read(PANEL+0x19c), b.read(PANEL+0x1a0)), (7, expected))
                self.assertEqual(b.read(ROLLER+0x6c), expected)
                self.assertIn((0xffffffff, expected), b.digits)
                self.assertEqual(b.run("X_moveRolled", 0), [])
                b.panel("close__11DiceNumber2Fv")
                b.panel("calc__11DiceNumber2Fv")
                self.assertEqual(b.panel("isIdle__11DiceNumber2Fv"), 1)
                self.assertEqual(b.read(PANEL+0x19c), 0)
                # No QA face, doubles or hidden display leaks to the next roll.
                b.move(0, 1)
                b.word(FACE, 5)
                b.run("X_diceFace", 0, FACE)
                self.assertEqual(b.read(FACE), 5)
                b.word(ROLLER+0x48, PANEL)
                b.word(ROLLER+0x6c, 3)
                self.assertNotIn(("showNumber", 3), b.stage(11))
                self.assertEqual(b.cpu.mem_read(ROLLER+0x68, 1)[0], int(mode != 4))
                b.stage(15 if mode == 4 else 14)
                events = b.run("X_moveRolled", 1)
                self.assertEqual(events, [("showNumber", 3)] if mode == 4 else [])
                self.assertEqual(b.cpu.mem_read(ROLLER+0x68, 1)[0], 1)

    def test_cpu_movement_no_human_throw_hook(self):
        b = DiceBoard()
        b.cpu_player = True
        b.weather(0)
        for item, values in ((0,(5,)), (0,(2,3)), (1,(1,4)), (2,(1,1,4)), (3,(6,3))):
            with self.subTest(item=item, values=values):
                b.move(item)
                b.cpu.mem_write(ROLLER+0x35, bytes(values).ljust(3,b"\0")+bytes([len(values)]))
                for state in range(1,6):
                    b.stage(state)
                    self.assertEqual(b.cpu.mem_read(ROLLER+0x74,1)[0], int(item<2))
                b.word(ROLLER+0x6c, sum(values))
                b.stage(11)
                fields = b.cpu.mem_read(ROLLER+0x35, 3)
                total = math.prod(values) if item==3 else sum(values)
                b.digits.clear()
                self.assertEqual(b.panel("setDiceValues__10DiceNumberFlll", *fields), total)
                for _ in range(3):
                    b.panel("calc__10DiceNumberFv")
                self.assertEqual(b.read(PANEL+0x19c),5)
                self.assertIn((0,total),b.digits)
                self.assertEqual(b.read(PANEL+0x1a0), total)
                self.assertEqual(b.read(ROLLER+0x6c), total)
                b.run("X_moveRolled", 0)
                b.panel("close__10DiceNumberFv")
                b.panel("calc__10DiceNumberFv")
                self.assertEqual(b.panel("isIdle__10DiceNumberFv"),1)


class FaceBoard(Board):
    """Feed TextureLoader only the files mounted by this package's patches."""
    def __init__(self):
        super().__init__()
        with zipfile.ZipFile(MOD/"build/Wii-Party-X-0.2.9.wpver") as z:
            m=json.loads(z.read("version.json"))
            self.mounted = {e["disc"]:z.read(e["file"]) for p in m["patches"]
                            if p["type"]=="files" for e in p["files"]}
        self.loaded = {}
        self.bindings = []
        self.kinds = []

    def on_call(self, cpu, pc, size, data):
        name = self.stubs.get(pc)
        if name=="load":
            path=self.string(self.reg(3))
            if path not in self.mounted:
                self.put(3,0)
                return
            tex=0x80760000+len(self.loaded)*32
            self.loaded[tex]=path
            self.word(tex,0x80761000)
            self.put(3,tex)
        elif name=="release":
            del self.loaded[self.reg(3)]
        elif self.full.get(pc)=="__nw__FUl":
            self.put(3,0x80765000)
        elif self.full.get(pc)=="__ct__4DiceFiPCci":
            self.kinds.append(self.reg(6))
        elif name=="getScnMdl":
            self.put(3,0x80766000)
        elif name=="setMatTexture":
            self.bindings.append((self.string(self.reg(4)),self.loaded[self.reg(6)]))
            self.put(3,1)
        else:
            super().on_call(cpu,pc,size,data)


class FaceTests(unittest.TestCase):
    def test_rank_faces_lucky_rival_and_release(self):
        b=FaceBoard()
        b.run("X_boardStart",0x80750000,0,1)
        b.run("X_spacesBuilt",b.space_manager)
        b.random_value=4
        b.run("X_roundResults",0x80750000)
        b.run("X_moveDice",0,FIRST,EXTRA)
        for rank in range(4):
            b.word(FACE,0)
            b.run("X_diceCreate",0,0,rank,0,FACE)
            self.assertTrue(b.read(FACE))
            self.assertEqual(b.kinds[-1],rank)
            self.assertEqual(len(set(b.bindings[-6:])),6)
            self.assertTrue(all(p.endswith("/wpx_mist.brtex") for _,p in b.bindings[-6:]))
        b.word(FACE,0)
        b.run("X_diceCreate",0,0,6,0,FACE)  # DIE_PLAYER
        self.assertEqual(b.read(FACE),0)
        b.run("X_moveRolled",0)
        b.run("X_boardStart",0,0,1)
        b.cpu.mem_write(GAME+0x35,b"\3")
        b.run("X_moveDice",0,FIRST,EXTRA)
        b.run("X_diceCreate",0,0,0,0,FACE)
        self.assertTrue(b.read(FACE))
        self.assertEqual([p.split("/")[-1] for _,p in b.bindings[-6:]],
                         [f"wpx_times{i}.brtex" for i in range(1,7)])
        b.word(FACE,0)
        b.run("X_diceCreate",0,1,0,1,FACE)
        self.assertEqual(b.read(FACE),0)
        b.run("X_spacesDestroyed",b.space_manager)
        self.assertFalse(b.loaded)
