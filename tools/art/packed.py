"""Read the shipped U8/BRLYT/TPL subset for QA. No SVG or preview inputs."""
from dataclasses import dataclass
import json
import struct
import zipfile


def mounted(package):
    with zipfile.ZipFile(package) as z:
        patches = json.loads(z.read("version.json"))["patches"]
        return {e["disc"]: z.read(e["file"]) for p in patches if p["type"] == "files"
                for e in p["files"]}


def unpack(fmt, data, offset):
    return struct.unpack_from(">" + fmt, data, offset)


def word(data, off):
    return unpack("I", data, off)[0]


def label(data, off):
    return data[off:data.index(b"\0", off)].decode("ascii")


def archive(data):
    magic, first, length, payload = unpack("IIII", data, 0)
    assert magic == 0x55AA382D and first + length <= payload <= len(data)
    count = word(data, first + 8)
    base = first + count * 12
    files, parents = {}, []
    for i in range(count):
        while parents and parents[-1][0] <= i:
            parents.pop()
        kind, start, size = unpack("III", data, first + i * 12)
        key = label(data, base + (kind & 0xFFFFFF))
        path = "/".join(p[1] for p in parents if p[1] not in (".",""))
        if kind >> 24 == 1:
            assert i < size <= count
            parents.append((size, key))
        else:
            name = path + "/" + key
            assert name not in files and payload <= start <= start+size <= len(data)
            files[name] = data[start:start+size]
    return files


@dataclass
class Pane:
    parent: str
    flags: int
    alpha: int
    transform: tuple
    texture: str = ""
    color: tuple = ()
    uv: tuple = ()


def panes(data):
    assert data[:4] == b"RLYT" and word(data, 8) == len(data)
    pos, count = unpack("HH", data, 12)
    parents, elements = [None], {}
    for _ in range(count):
        tag = data[pos:pos+4]
        length = word(data, pos+4)
        assert length >= 8 and pos + length <= len(data)
        if tag == b"txl1":
            tex = [label(data,pos+12+word(data,pos+12+i*8))
                   for i in range(unpack("H",data,pos+8)[0])]
        elif tag == b"mat1":
            materials = []
            for i in range(unpack("H",data,pos+8)[0]):
                m = pos + word(data,pos+12+i*4)
                assert word(data,m+60) == 0x111
                materials.append(tex[unpack("H",data,m+64)[0]])
        elif tag == b"pas1":
            parents.append(key)
        elif tag == b"pae1":
            parents.pop()
        elif tag in (b"pic1", b"pan1"):
            key = label(data,pos+12)
            assert data[pos+9] == 4 and key not in elements
            p = Pane(parents[-1],data[pos+8],data[pos+10],unpack("10f",data,pos+36))
            if tag == b"pic1":
                p.texture = materials[unpack("H",data,pos+92)[0]]
                p.color = unpack("4B",data,pos+76)
                assert all(unpack("4B",data,pos+n)==p.color for n in (80,84,88))
                p.uv = unpack("8f",data,pos+96)
            elements[key] = p
        pos += length
    assert not parents[-1] and pos == len(data)
    return elements


def texture(data):
    """Return the dimensions and tiled bytes for a single image."""
    if data[:4] == b"bres":
        tex = data.index(b"TEX0")
        width, height, fmt = unpack("HHI",data,tex+28)
        start = tex+word(data,tex+16)
    else:
        assert word(data,0)==0x20af30 and word(data,4)==1
        height, width, fmt, start = unpack("HHII",data,word(data,word(data,8)))
    assert fmt in (4,5,6) and width>0 and height>0
    size = ((width+3)//4)*((height+3)//4)*(64 if fmt==6 else 32)
    assert start%32 == 0 and start+size <= len(data)
    return width,height,fmt,data[start:start+size]


def market(files):
    content = archive(files["/layout/mod/wpx/market.arc"])
    items = panes(content["blyt/market.brlyt"])
    images = {name.removeprefix("timg/"):texture(data) for name,data in content.items() if name.endswith(".tpl")}
    assert all(not p.texture or p.texture in images for p in items.values())
    return items, images
