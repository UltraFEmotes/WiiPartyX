import json
import copy
import struct
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

from build_release import install, ISLAND_ID, verify_sources, MOD


class InstallTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.dest = self.root / "versions" / ISLAND_ID
        self.dest.mkdir(parents=True)
        self.pkg = self.root / "dev.wpver"
        self.file = self.dest / "mod.o"
        self.file.write_bytes(b"old")
        info = json.dumps(dict(id=ISLAND_ID, version="0.2.9"))
        (self.dest / "version.json").write_text(info)
        with zipfile.ZipFile(self.pkg,"w") as z:
            z.writestr("version.json",info)
            z.writestr("mod.o",b"new")
            z.writestr("disc/picture",b"art")

    def test_serialized_layout_uses_correct_axis_and_safe_regions(self):
        # Read actual U8 and NW4R offsets instead of the preview scene graph.
        with zipfile.ZipFile(MOD/"build/Wii-Party-X-0.2.9.wpver") as pkg:
            data=pkg.read("disc/layout/mod/wpx/market.arc")
        self.assertEqual(data[:4],bytes.fromhex("55aa382d"))
        count,=struct.unpack_from(">I",data,40)
        names=32+count*12
        files={}
        for i in range(count):
            tag,off,length=struct.unpack_from(">III",data,32+12*i)
            if tag>>24: continue
            name=data[names+tag:].split(b"\0",1)[0].decode()
            self.assertLessEqual(off+length,len(data))
            files[name]=data[off:off+length]
        layout=files["market.brlyt"]
        self.assertEqual(layout[:4],b"RLYT")
        pos=16
        panes={}
        while pos<len(layout):
            kind,size=struct.unpack_from(">4sI",layout,pos)
            self.assertGreaterEqual(size,8)
            if kind in (b"pan1",b"pic1"):
                key=layout[pos+12:pos+28].split(b"\0",1)[0].decode()
                self.assertNotIn(key,panes)
                panes[key]=struct.unpack_from(">10f",layout,pos+36)
            pos+=size
        self.assertEqual(pos,len(layout))
        for i in range(3):
            self.assertEqual(panes[f"bagSlot{i}"][:2],(130*i-130,26))
        self.assertEqual(panes["bagRingP"][:2],panes["bagSlot0"][:2])
        for i in range(4):
            x,y,*_,w,h=panes[f"bagHint{i}"]
            self.assertLess(y+h/2,26-59)
            self.assertGreater(y-h/2,-141+20)
            self.assertLess(abs(x)+w/2,260)
        self.assertEqual(panes["gateSafe"][-2:],(80,32))
        self.assertGreaterEqual(240+panes["Depth"][1]+panes["Gate"][1]-52,20)
        self.assertTrue(all(files[f"hint{i}.tpl"] for i in range(4)))

    def test_compiled_package_matches_source(self):
        with zipfile.ZipFile(MOD/"build/Wii-Party-X-0.2.9.wpver") as archive:
            verify_sources(archive,MOD)
            layout=archive.read("disc/layout/mod/wpx/market.arc")
            self.assertIn(b"bagHint3.tpl",layout)
            self.assertIn(b"gateZone.tpl",layout)
            self.assertNotIn(b"claw.tpl",layout)
            self.assertNotIn(b"slime.tpl",layout)

    def test_fog_face_is_mounted_and_has_six_sided_cube_texture(self):
        with zipfile.ZipFile(MOD/"build/Wii-Party-X-0.2.9.wpver") as archive:
            manifest=json.loads(archive.read("version.json"))
            path="/mr001/pictures/wpx_mist.brtex"
            mounts=[entry for p in manifest["patches"] if p["type"]=="files"
                    for entry in p["files"] if entry["disc"]==path]
            self.assertEqual(mounts,[{"disc":path,"file":"disc"+path}])
            tex=archive.read("disc"+path)
            self.assertEqual(tex[128:132],b"TEX0")
            self.assertEqual(struct.unpack_from(">HHI",tex,156),(128,128,4))

    def test_misdirected_unmounted_duplicate_and_unhooked_package_rejected(self):
        with zipfile.ZipFile(MOD/"build/Wii-Party-X-0.2.9.wpver") as archive:
            original=json.loads(archive.read("version.json"))
            for fault in ("misdirect","omit","duplicate","hook","object"):
                candidate=copy.deepcopy(original)
                files=next(p["files"] for p in candidate["patches"] if p["type"]=="files")
                code=next(p["modules"]["mr001"] for p in candidate["patches"] if p["type"]=="code")
                if fault=="misdirect":
                    files[0]["disc"]=files[1]["disc"]
                elif fault=="omit":
                    files.pop()
                elif fault=="duplicate":
                    files.append(files[0])
                elif fault=="hook":
                    del code["hooks"]["Dice_create"]
                else:
                    code["objects"].pop()
                with self.subTest(fault=fault), zipfile.ZipFile(self.pkg,"w") as bad:
                    for name in archive.namelist():
                        bad.writestr(name,json.dumps(candidate) if name=="version.json" else archive.read(name))
                    with self.assertRaises(ValueError):
                        verify_sources(bad,MOD)

    @patch("build_release.dolphin_running",return_value=False)
    def test_install_twice(self, running):
        install(self.pkg,self.root)
        install(self.pkg,self.root)
        self.assertEqual(self.file.read_bytes(),b"new")
        self.assertEqual((self.dest/"disc/picture").read_bytes(),b"art")

    @patch("build_release.dolphin_running",return_value=True)
    def test_active_game(self, running):
        with self.assertRaises(RuntimeError):
            install(self.pkg,self.root)
        self.assertEqual(self.file.read_bytes(),b"old")

    @patch("build_release.dolphin_running",return_value=False)
    def test_rollback(self, running):
        (self.dest/"disc").write_bytes(b"conflict")
        with self.assertRaises(OSError):
            install(self.pkg,self.root)
        self.assertEqual(self.file.read_bytes(),b"old")
