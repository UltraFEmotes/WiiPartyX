"""Execute the pickup animation and inspect the arguments it sends to NW4R."""
import math
import struct
import unittest
from test_board import Board, ISLAND, PLAYER, ppc


class Reward(Board):
    modules = Board.modules + ("x_reward.o",)
    instruction_limit = 1300000

    def on_call(self, cpu, pc, size, data):
        op=self.stubs.get(pc)
        if not op:
            return
        if op=="cos":
            reg=ppc.UC_PPC_REG_FPR1
            v,=struct.unpack(">d",struct.pack(">Q",cpu.reg_read(reg)))
            cpu.reg_write(reg,struct.unpack(">Q",struct.pack(">d",math.cos(v)))[0])
        elif op in ("playSe","close","sleepV","setSoundPitch"):
            self.events.append(op)
        elif op=="show":
            self.events.append(("balance",self.reg(4)))
        elif op=="region":
            values=[struct.unpack(">d",struct.pack(">Q",cpu.reg_read(ppc.UC_PPC_REG_FPR1+i)))[0] for i in range(4)]
            self.events.append((self.reg(3),*values))
        else:
            super().on_call(cpu,pc,size,data)


class RewardTests(unittest.TestCase):
    def test_coin_sheet_credit_cap_and_cleanup(self):
        b=Reward()
        for credit,total,cpu in [(20,991,0),(1,999,1),(0,999,0)]:
            events=b.run("xShowTokens",ISLAND,PLAYER,0,credit,total,1,cpu)
            self.assertEqual(events[-1],"close")
            self.assertEqual(events.count("playSe"),int(credit>0))
            balance=[e[1] for e in events if e[0]=="balance"]
            self.assertEqual(balance,sorted(balance))
            self.assertEqual(balance[0],total-credit)
            self.assertEqual(balance[-1],total)
            frames=[e[1:] for e in events if e[0]==b.panes["spin",0xffffffff]]
            for x,y,r,t in frames:
                self.assertTrue(0<=x<r<=1 and 0<=y<t<=1)
                self.assertEqual((r-x,t-y),(.25,.25))
            self.assertEqual(len(set(frames)),16 if credit else 0)
