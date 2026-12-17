"""Exercise the compiled cave renderer and check the shared mesh off-screen."""
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

from test_board import Board, ISLAND, PLAYER, uc, ppc


class Cave(Board):
    modules = Board.modules + ("x_claw.o",)
    instruction_limit = 4000000
    model = 0x80750000
    fifo = 0xcc008000

    def __init__(self):
        super().__init__()
        self.visible = False
        self.stock = set()
        self.allocated = False
        self.stream = bytearray()
        self.cpu.mem_map(self.fifo, 4096)
        self.cpu.hook_add(uc.UC_HOOK_MEM_WRITE, self.on_vertex, begin=self.fifo, end=self.fifo+3)
        self.word(ISLAND+0x18, 0x80730000)
        self.word(ISLAND+0x1c, 1)
        self.word(0x80730000, 0x80731000)
        self.word(0x80731000, 0x80732000)
        self.word(0x8073200c, self.stub("eye"))
        self.word(PLAYER+0x5c, 0x80733000)
        self.word(0x8073300c, self.stub("getPos"))
        self.names["drawCave"] = next(v for k,v in self.names.items()
                                      if k.startswith("geometry__") and "DeepCave" in k)

    def on_vertex(self, cpu, access, address, size, value, data):
        self.stream.extend((value & ((1 << (size*8))-1)).to_bytes(size, "big"))

    def on_call(self, cpu, pc, size, data):
        if pc not in self.stubs:
            return
        name = self.full[pc]
        op = self.stubs[pc]
        if name.startswith("__nw__"):
            assert not self.allocated and self.reg(3) < 4096
            self.allocated = True
            self.put(3, self.model)
        elif name.startswith("__dl__"):
            assert self.allocated and self.reg(3) == self.model
            self.allocated = False
        elif name.startswith(("__ct__10DrawObject", "__dt__Q22cs5Model")):
            pass
        elif op in ("setLayerMask","setCulling","setPos","setScale","setRotY","GXSetZMode","GXSetBlendMode"):
            pass
        elif op in ("getFovy","setFovy","moveLookAt","setLookAt","setPosition","setUp"):
            self.events.append((op,))
        elif op=="open" and getattr(self,"layout_missing",False):
            self.put(3,0)
        elif op=="getNearFar":
            cpu.mem_write(self.reg(4),struct.pack(">f",10))
            cpu.mem_write(self.reg(5),struct.pack(">f",12000))
        elif op=="getScnRoot":
            self.put(3,0x80780000)
        elif op=="GetFog":
            assert self.reg(3)==0x80780000 and self.reg(4)==0
            self.put(3,0x80790000)
        elif op == "setVisible":
            if self.reg(3) == self.model:
                self.visible = bool(self.reg(4))
            elif self.reg(4):
                self.stock.add(self.reg(3))
            else:
                self.stock.discard(self.reg(3))
        elif op == "isVisible":
            self.put(3,int(self.reg(3) in self.stock))
        elif op == "getLayerMask":
            self.put(3, 1)
        elif op in ("eye", "getLookAt", "getPos"):
            pos = (-1232,1050,-22) if op == "eye" else (-801,809,-599)
            cpu.mem_write(self.reg(4),struct.pack(">fff",*pos))
            self.put(3,self.reg(4))
        elif name=="__cvt_fp2unsigned":
            n, = struct.unpack(">d",struct.pack(">Q",cpu.reg_read(ppc.UC_PPC_REG_FPR1)))
            self.put(3,int(n))
        elif op in ("cos", "sqrt", "sin","atan2"):
            n, = struct.unpack(">d",struct.pack(">Q",cpu.reg_read(ppc.UC_PPC_REG_FPR1)))
            m, = struct.unpack(">d",struct.pack(">Q",cpu.reg_read(ppc.UC_PPC_REG_FPR2)))
            value = math.atan2(n,m) if op=="atan2" else getattr(math,op)(n)
            cpu.reg_write(ppc.UC_PPC_REG_FPR1,struct.unpack(">Q",struct.pack(">d",value))[0])
        elif op == "sleepV":
            self.events.append(("frame",))
        elif op == "GXBegin":
            self.events.append(self.reg(5))
        else:
            super().on_call(cpu,pc,size,data)


class CavernTests(unittest.TestCase):
    def test_fog_leaves_shared_dice_camera_fog_untouched(self):
        b=Cave()
        b.word(0x80790014,0x84bcedff)
        before=bytes(b.cpu.mem_read(0x80790000,24))
        b.run("xWeatherStart",ISLAND,PLAYER,4)
        self.assertEqual(b.cpu.mem_read(0x80790000,24),before)
        b.run("xWeatherReturn",ISLAND)
        b.run("xWeatherAnimate",ISLAND)
        self.assertTrue(b.visible)
        self.assertEqual(b.cpu.mem_read(0x80790000,24),before)

    def test_weather_transition_restores_camera_and_keeps_effects(self):
        b=Cave()
        b.word(ISLAND+0xe0,PLAYER)
        b.word(ISLAND+0xe4,b.start_space)
        scene,models,sky=0x80738000,0x80739000,0x80741000
        b.word(ISLAND+0x9c,scene)
        b.word(scene,models)
        b.word(scene+4,18)
        b.word(models+16*4,sky)
        b.stock.add(sky)
        amb=0x80787000
        b.word(0x80780000+0x2878,0x00010001)
        b.word(0x80780000+0x2880,amb)
        b.word(amb,0x808080ff)
        events=b.run("xWeatherStart",ISLAND,PLAYER,1)
        self.assertLess(b.read(amb),0x808080ff)
        self.assertEqual(b.read(0x80790014),0x91b5cfff)
        dim=b.read(amb)
        self.assertIn(("moveLookAt",),events)
        self.assertIn(("pushPose",0x80731000),events)
        self.assertFalse(any(e[0]=="setTurnHudVisible" for e in events))
        self.assertGreater(events.count(("frame",)),150)
        self.assertEqual(b.read(ISLAND+0xe0),0)
        self.assertEqual(b.read(ISLAND+0xe4),0)
        events=b.run("xWeatherReturn",ISLAND)
        self.assertIn(("popPose",0x80731000),events)
        self.assertIn(("snapToGoal",0x80731000),events)
        self.assertFalse(any(e[0]=="setTurnHudVisible" for e in events))
        self.assertTrue(b.allocated and b.visible)
        self.assertNotIn(sky,b.stock)
        self.assertEqual(b.read(ISLAND+0xe0),PLAYER)
        b.names["drawSky"]=next(v for k,v in b.names.items()
                                if k.startswith("geometry__") and "Forecast" in k)
        batches=b.run("drawSky",b.model)
        self.assertGreater(sum(batches),1000)
        self.assertEqual(len(b.stream),sum(batches)*16)
        first=bytes(b.stream)
        b.stream.clear()
        b.run("xWeatherAnimate",ISLAND)
        self.assertEqual(b.read(amb),dim)
        self.assertEqual(b.read(0x80790014),0)
        b.run("drawSky",b.model)
        self.assertNotEqual(first,b.stream)
        b.run("X_caveView",scene,1,0)
        b.run("xWeatherAnimate",ISLAND)
        self.assertFalse(b.visible)
        self.assertEqual(b.read(amb),0x808080ff)
        self.assertEqual(b.read(0x80790014),0)
        self.assertIn(sky,b.stock)
        b.run("X_caveView",scene,0,0)
        b.run("xWeatherAnimate",ISLAND)
        self.assertTrue(b.visible)
        self.assertEqual(b.read(ISLAND+0xe4),b.start_space)
        b.run("xCavernDestroy")
        self.assertFalse(b.allocated)

    def test_wii_vertices_and_lifetime(self):
        b = Cave()
        b.run("xCavernShow",ISLAND,PLAYER,100)
        self.assertTrue(b.visible)
        batches = b.run("drawCave",b.model)
        self.assertGreater(sum(batches),0)
        self.assertEqual(len(b.stream),sum(batches)*16)
        centers = 0
        for x,y,z,color in struct.iter_unpack(">fffI",b.stream):
            self.assertTrue(math.isfinite(x+y+z))
            centers += (x,y,z)==(0,0,0)
            self.assertEqual(color & 255,255)
        self.assertEqual(centers,4)
        first = bytes(b.stream)
        b.stream.clear()
        b.run("xCavernTick",ISLAND)
        self.assertEqual(b.run("drawCave",b.model),batches)
        self.assertNotEqual(first,b.stream)
        b.run("xCavernMeter",100)
        b.run("xCavernMeter",78)
        b.run("xCavernMeter",255)
        b.run("xCavernHide")
        self.assertFalse(b.visible)
        b.run("xCavernShow",ISLAND,PLAYER,100)
        self.assertTrue(b.visible)
        b.run("xCavernDestroy")
        self.assertFalse(b.allocated)

    def test_backup_gate_draws_when_layout_missing(self):
        b=Cave()
        b.layout_missing=True
        b.run("xCavernShow",ISLAND,PLAYER,90)
        b.run("xCavernMeter",90)
        first=b.run("drawCave",b.model)
        b.run("xGateHud",1)
        active=b.run("drawCave",b.model)
        self.assertEqual(active,[16]+first)
        b.run("xGateHud",0)
        self.assertEqual(b.run("drawCave",b.model),first)

    def test_cave_and_eruption_do_not_take_camera(self):
        for cave in (False,True):
            b=Cave()
            scene,models,eruption=0x80738000,0x80739000,0x80741000
            b.word(ISLAND+0x9c,scene)
            b.word(scene,models)
            b.word(scene+4,18)
            b.word(models+17*4,eruption)
            if cave:
                b.run("X_caveView",scene,1,0)
            else:
                b.stock.add(eruption)
            b.word(ISLAND+0xe0,PLAYER)
            events=b.run("xWeatherStart",ISLAND,PLAYER,3)
            self.assertNotIn(("moveLookAt",),events)
            self.assertFalse(b.visible)
            self.assertEqual(b.read(ISLAND+0xe0),PLAYER)
            b.stock.clear()
            b.run("X_caveView",scene,0,0)
            b.run("xWeatherAnimate",ISLAND)
            self.assertTrue(b.visible)
            self.assertEqual(b.run("xWeatherReturn",ISLAND),[])

    def test_stock_scene_restored(self):
        b = Cave()
        scene,models,tiles,players = 0x80738000,0x80739000,0x8073a000,0x8073b000
        b.word(ISLAND+0x9c,scene)
        b.word(scene,models)
        b.word(scene+4,15)
        b.word(models+8,0x80741000)
        b.word(models+0x38,0x80742000)  # initially invisible exit light
        b.word(ISLAND+0xa0,tiles)
        b.word(tiles+0x20,0x80743000)
        b.word(ISLAND+0x98,b.player_manager)
        b.word(b.player_manager+0x1c0,players)
        b.word(b.player_manager+0x1c4,4)
        for i in range(4):
            b.word(players+i*4, PLAYER+i*0x1000)
        initial = {0x80741000,0x80743000,PLAYER+0x5c,PLAYER+0x105c}
        b.stock = initial.copy()
        b.run("xCavernShow",ISLAND,PLAYER,87)
        self.assertEqual(b.stock,{PLAYER+0x5c})
        b.stock.add(0x80743000)
        b.run("xCavernTick",ISLAND)
        self.assertEqual(b.stock,{PLAYER+0x5c})
        b.run("X_caveView",scene,0,0)
        self.assertEqual(b.stock,initial)
        self.assertFalse(b.visible)

    def test_camera_sweep(self):
        compiler = shutil.which("clang++") or shutil.which("g++")
        if not compiler:
            compiler = Path(os.environ.get("ProgramFiles",""))/"LLVM/bin/clang++.exe"
            if not compiler.is_file():
                self.skipTest("Requires a C++17 compiler")
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp)/"check.exe"
            src = Path(__file__).parent/"art/cavern.cpp"
            subprocess.run([compiler,"-std=c++17","-O2","-DCAVERN_TEST",src,"-o",exe],check=True,cwd=tmp)
            subprocess.run([exe,"--check"],check=True,cwd=tmp)
