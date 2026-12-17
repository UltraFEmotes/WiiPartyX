"""Packed menu data and compiled board/menu/UI hooks. No Dolphin or disc input.

The SDK layout loader, animation clock and camera are simulated. Pane writes,
UV choices, frame timing and the code behind confirmations come from PPC.
"""
import math
import struct
import unittest
from art.packed import market, mounted
from test_board import Board, A, B, RIGHT, GAME, MOD, ISLAND, PLAYER, ppc

LAYOUT, VT, LIST = 0x80780000,0x80781000,0x80782000
PACKAGE = MOD / "build/Wii-Party-X-0.2.9.wpver"


class LayoutBoard(Board):
    modules = Board.modules + ("x_ui.o", "x_reward.o")
    instruction_limit = 2100000

    def __init__(self, package=PACKAGE, wide=True):
        super().__init__()
        self.resources = mounted(package)
        self.items,self.images = market(self.resources)
        self.ptr = {key:0x80710000+i*512 for i,key in enumerate(self.items)}
        self.names_by_ptr = {v:k for k,v in self.ptr.items()}
        self.uv = {}
        self.loaded, self.visible, self.sound = 0,False,[]
        self.frames = 0
        self.record = {}
        self.capture = set()
        self.wide = wide
        self.cpu.mem_write(self.names["sIsWideScreen__7NdVideo"],bytes([wide]))
        self.word(LAYOUT,VT)
        self.word(VT+0x9c,self.stub("layoutVisibility"))
        self.word(VT+0xd0,self.stub("layoutPane"))
        self.registry=self.names["sLayouts__10LayoutBase"]
        self.word(self.registry,LIST)
        self.word(self.registry+4,0)
        self.word(LIST,LAYOUT)
        self.project=None

    def camera(self, project):
        self.word(ISLAND+0x18,0x80791000)
        self.word(ISLAND+0x1c,1)
        self.word(0x80791000,0x80792000)
        self.word(PLAYER+0x5c,0x80793000)
        self.word(0x8079300c,self.stub("getPos"))
        self.project=project

    def snapshot(self):
        frame={}
        for key,addr in self.ptr.items():
            tr=struct.unpack(">10f",self.cpu.mem_read(addr+0x2c,40))
            alpha,_,_,flags=self.cpu.mem_read(addr+0xb8,4)
            frame[key]=(tr,alpha,flags&1,self.uv.get(key))
        return frame

    def on_call(self,cpu,pc,size,data):
        if pc not in self.stubs: return
        op=self.stubs[pc]
        symbol=self.full[pc]
        a,b,c=self.reg(3),self.reg(4),self.reg(5)
        if op=="exists":
            self.put(3,int(self.string(a) in self.resources))
        elif symbol=="__nw__FUl":
            self.put(3,LAYOUT)
        elif symbol.startswith("__ct__6Layout"):
            assert a==LAYOUT and self.string(b)=="/layout/mod/wpx/market.arc"
            assert self.string(c)=="market.brlyt"
            self.loaded+=1
            self.word(self.registry+4,1)
            for key,pane in self.items.items():
                addr=self.ptr[key]
                cpu.mem_write(addr+0x2c,struct.pack(">10f",*pane.transform))
                cpu.mem_write(addr+0xb8,bytes([pane.alpha,255,4,pane.flags]))
                if pane.uv: self.uv[key]=pane.uv
        elif op=="OSReport":
            pass
        elif op=="sprintf":
            assert self.string(b)=="%s%d"
            label=(self.string(c)+str(self.reg(6))).encode()
            cpu.mem_write(a,label+b"\0")
            self.put(3,len(label))
        elif op=="layoutVisibility":
            assert a==LAYOUT and b in (0,1)
            self.visible=bool(b)
        elif op=="layoutPane":
            assert a==LAYOUT
            self.put(3,self.ptr.get(self.string(b),0))
        elif op=="SetTexCoord":
            assert b==0
            self.uv[self.names_by_ptr[a]]=struct.unpack(">8f",cpu.mem_read(c,32))
        elif op=="sleepV":
            if self.frames in self.capture:
                assert self.visible
                self.record[self.frames]=self.snapshot()
            self.frames+=1
        elif op=="cos":
            reg=ppc.UC_PPC_REG_FPR1
            v,=struct.unpack(">d",struct.pack(">Q",cpu.reg_read(reg)))
            cpu.reg_write(reg,struct.unpack(">Q",struct.pack(">d",math.cos(v)))[0])
        elif op=="playSe":
            self.sound.append(b)
            self.put(3,1)
        elif op=="setSoundPitch":
            pass
        elif op=="getScnMdl":
            self.put(3,0x80787000)
        elif op=="isVisible":
            self.put(3,1)
        elif op=="getPos":
            cpu.mem_write(b,struct.pack(">fff",0,0,0))
        elif op=="getViewIndex":
            self.put(3,0)
        elif op=="getMotion":
            self.put(3,15)
        elif op=="worldToScreen":
            x,y=self.project(self.frames)
            cpu.mem_write(a,struct.pack(">fff",x,y,1))
        else:
            super().on_call(cpu,pc,size,data)


class LayoutTests(unittest.TestCase):
    def test_receipt_and_credit_remain_inside_safe_area_during_cheer(self):
        for wide in (True,False):
            for amount in (0,1,20):
                b=LayoutBoard(wide=wide)
                b.camera(lambda frame:(.93 if wide else -.93, -.51 if frame<48 else -.4))
                b.capture={24,47,49,72,85}
                b.run("xShowTokens",ISLAND,PLAYER,3,amount,999,1,0)
                self.assertFalse(b.visible)
                self.assertEqual(len(b.sound),int(amount>0))
                for n,s in b.record.items():
                    x,y,_,_,_,_,sx,_,_,_=s["Reward"][0]
                    dx,dy=s["receipt"][0][:2]
                    self.assertAlmostEqual(x+sx*dx,0,places=3)
                    self.assertAlmostEqual(y+dy,151,places=3)
                    self.assertEqual(s["max"][2],int(amount==0))
                    if n>=47:
                        ax,ay=s["gain"][0][:2]
                        self.assertLessEqual(abs(x+ax*sx),213.001)
                        self.assertLessEqual(abs(y+ay),158)
                        self.assertGreaterEqual(dy-ay,81)
                        self.assertFalse(s["spin"][2])
                self.assertTrue(all(b.record[85]["totalN"+str(i)][2] for i in range(3)))

    def test_missing_layout_and_recreated_scene(self):
        b=LayoutBoard()
        b.wallet(30)
        resource=b.resources.pop("/layout/mod/wpx/market.arc")
        self.assertEqual(b.shop(A),(30,0,0,0))
        self.assertEqual(b.loaded,0)
        b.resources["/layout/mod/wpx/market.arc"]=resource
        self.assertEqual(b.shop(B),(30,0,0,0))
        self.assertFalse(b.visible)
        b.word(b.registry+4,0)
        b.wallet(30,(1,2,3))
        b.inputs=[(B,0,0)]
        b.run("xVisitBag",0,GAME+0x30)
        self.assertEqual(b.loaded,2)
        self.assertFalse(b.visible)
        self.assertEqual(b.sound,[])

    def test_silent_directions_cancel_and_cpu_visits(self):
        b=LayoutBoard()
        for keys in ((RIGHT,RIGHT,B),(1,B),(4,B),(8,B)):
            b.wallet(10)
            self.assertEqual(b.shop(*keys),(10,0,0,0))
            self.assertFalse(b.visible)
        b.random_value=2
        b.wallet(10)
        self.assertEqual(b.shop(cpu=True),(2,1,0,0))
        b.random_value=1
        b.wallet(10)
        self.assertEqual(b.shop(cpu=True),(0,3,0,0))
        self.assertEqual(b.sound,[])

    def test_shop_then_bag_uses_same_layout_silently(self):
        for wide in (False, True):
            b=LayoutBoard(wide=wide)
            b.wallet(999,(1,0,2))
            self.assertEqual(b.shop(RIGHT,RIGHT,RIGHT,A),(987,1,4,2))
            self.assertEqual(b.loaded,1)
            self.assertFalse(b.visible)
            self.assertLess(b.snapshot()["shade"][1],80)
            b.inputs=[(RIGHT,0,0),(A,0,0)]
            b.run("xVisitBag",0,GAME+0x30)
            self.assertEqual(b.reg(3),1)
            self.assertFalse(b.visible)
            self.assertEqual(b.loaded,1)
            self.assertEqual(b.snapshot()["shade"][1:3],(255,1))
            self.assertEqual(b.sound,[])
