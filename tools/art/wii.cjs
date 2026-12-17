// Big-endian encoders for the subset of NW4R used by the Island Shop.
// The layout units here are (x right, y down) relative to the parent centre.
'use strict';
const { Resvg } = require('@resvg/resvg-js');
const path = require('node:path');
const assert = require('node:assert/strict');
const fonts = path.dirname(require.resolve('@expo-google-fonts/play/package.json'));
const fontFiles = ['400Regular', '700Bold'].map(w => path.join(fonts, w, 'Play_' + w + '.ttf'));

const join = (...parts) => Buffer.concat(parts.flat());
const zero = n => Buffer.alloc(n);
const align = (n, a) => Math.ceil(n / a) * a;
const pad = (b, a) => join(b, zero(align(b.length, a) - b.length));
const bytes = (...n) => Buffer.from(n);
const ascii = s => Buffer.from(s, 'ascii');
function name(s, n) {
  assert.ok(s.length < n, 'Name too long: ' + s);
  return join(ascii(s), zero(n - s.length));
}
function words(method, size) {
  return (...vals) => {
    const b = zero(size * vals.length);
    vals.forEach((v, i) => b[method](v, i * size));
    return b;
  };
}
const u16 = words('writeUInt16BE', 2);
const u32 = words('writeUInt32BE', 4);
const f32 = words('writeFloatBE', 4);

function raster(svg, w, h, zoom = 1) {
  const xml = '<svg xmlns="http://www.w3.org/2000/svg" width="' + w + '" height="' + h +
    '" viewBox="0 0 ' + w + ' ' + h + '">' + svg + '</svg>';
  return new Resvg(xml, {
    font: { loadSystemFonts: false, fontFiles, defaultFontFamily: 'Play' },
    fitTo: { mode: 'zoom', value: zoom },
  }).render();
}

// Resvg supplies premultiplied RGBA. GX expects straight colour in 4x4 tiles.
// RGB565 is opaque, RGB5A3 is compact, RGBA8 stores AR and GB in separate planes.
function tiled(img, fmt) {
  const { width: w, height: h, pixels } = img;
  assert.ok([4, 5, 6].includes(fmt));
  const out = zero(align(w, 4) * align(h, 4) * (fmt === 6 ? 4 : 2));
  let k = 0;
  const straight = (v, a) => a ? Math.min(255, Math.round(255 * v / a)) : 0;
  for (let y = 0; y < h; y += 4) {
    for (let x = 0; x < w; x += 4) {
      for (let p = 0; p < 16; p++) {
        const ix = Math.min(w - 1, x + p % 4), iy = Math.min(h - 1, y + (p >> 2));
        const i = 4 * (iy * w + ix), a = pixels[i+3];
        const r = straight(pixels[i], a), g = straight(pixels[i+1], a), b = straight(pixels[i+2], a);
        if (fmt === 6) {
          out[k] = a; out[k+1] = r; out[k+32] = g; out[k+33] = b;
        } else {
          const v = fmt === 4 ? (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) :
            a >= 244 ? 0x8000 | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3) :
            Math.round(a * 7 / 255) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4);
          out.writeUInt16BE(v, k);
        }
        k += 2;
      }
      if (fmt === 6) k += 32;
    }
  }
  return out;
}

function tpl(img, fmt) {
  const header = join(u32(0x0020af30, 1, 12, 20, 0), u16(img.height, img.width),
    u32(fmt, 64, 0, 0, 1, 1), f32(0), zero(4));
  return join(pad(header, 32), tiled(img, fmt));
}

// Single-image .brtex, one dictionary entry at each level. Offsets are relative
// to that dictionary, except for the name and data offsets inside TEX0.
function brtex(textureName, img) {
  const data = tiled(img, 4), texSize = data.length + 64;
  const folder = 'Textures(NW4R)';
  const label = s => pad(join(u32(s.length), ascii(s), zero(1)), 4);
  const folderAt = 128 + texSize + 4, nameAt = folderAt + label(folder).length;
  function dictionary(s, str, obj) {
    const topBit = (s.length - 1) * 8 + Math.floor(Math.log2(s.charCodeAt(s.length-1)));
    return join(u32(40, 1), u16(65535, 0, 1, 0), zero(8), u16(topBit, 0, 0, 1), u32(str, obj));
  }
  const root = join(ascii('root'), u32(88), dictionary(folder, folderAt - 24, 40),
    dictionary(textureName, nameAt - 64, 64), zero(24));
  const image = join(ascii('TEX0'), u32(texSize, 3, 0xffffff80, 64, nameAt - 128, 0),
    u16(img.width, img.height), u32(4, 1), zero(24), data);
  const b = pad(join(ascii('bres'), u16(0xfeff, 0), u32(0), u16(16, 2), root, image,
    label(folder), label(textureName)), 128);
  b.writeUInt32BE(b.length, 8);
  return b;
}

// U8 archive, with the "." root expected by LayoutBase's resource accessor.
function archive(tree) {
  const entries = [], names = [];
  let nameOff = 0;
  function add(key, node, parent) {
    const index = entries.length, dir = !Buffer.isBuffer(node);
    const e = { type: (dir ? 0x01000000 : 0) | nameOff, start: parent, data: dir ? null : node };
    entries.push(e);
    names.push(ascii(key + '\0'));
    nameOff += key.length + 1;
    if (dir) for (const [k, v] of Object.entries(node)) add(k, v, index);
    e.size = dir ? entries.length : node.length;
  }
  add('', { '.': tree }, 0);
  const size = entries.length * 12 + nameOff;
  let offset = align(32 + size, 32);
  const header = join(u32(0x55aa382d, 32, size, offset), zero(16));
  const buffers = [];
  for (const e of entries) {
    if (!e.data) continue;
    e.start = offset;
    const b = pad(e.data, 32);
    buffers.push(b);
    offset += b.length;
  }
  return join(pad(join(header, entries.map(e => u32(e.type, e.start, e.size)), names), 32), buffers);
}

function layout(root, textures) {
  const ids = Object.keys(textures), seen = new Set(), blocks = [];
  function block(kind, ...d) {
    const body = pad(join(...d), 4);
    blocks.push(join(ascii(kind), u32(8 + body.length), body));
  }
  block('lyt1', bytes(1, 0, 0, 0), f32(640, 480));
  let offset = ids.length * 8;
  const names = ids.map(k => ascii(k + '.tpl\0'));
  const table = names.map(b => {
    const row = u32(offset, 0);
    offset += b.length;
    return row;
  });
  block('txl1', u16(ids.length, 0), table, names);
  const materials = ids.map((key, i) => join(name('M_' + key, 20),
    zero(8), u16(...Array(8).fill(255)), Buffer.alloc(16, 255),
    u32(0x111), u16(i, 0), f32(0, 0, 0, 1, 1), bytes(1, 4, 30, 0)));
  block('mat1', u16(ids.length, 0), ids.map((_, i) => u32(12 + ids.length * 4 + i * 92)), materials);
  function emit({key, x = 0, y = 0, w = 0, h = 0, children, tex, uv = [0, 0, 1, 1], color = 0xffffffff, hidden}) {
    assert.ok(!seen.has(key), 'Duplicate pane: ' + key);
    seen.add(key);
    const common = join(bytes(hidden ? 2 : 3, 4, 255, 0), name(key,16), zero(8),
      f32(x, -y, 0, 0, 0, 0, 1, 1, w, h));
    if (children) {
      block('pan1', common);
      block('pas1');
      children.forEach(emit);
      block('pae1');
    } else {
      const [l,t,r,b] = uv;
      const mat = tex ? ids.indexOf(tex) : ids.indexOf('white');
      assert.ok(mat >= 0, 'Unknown texture: ' + tex);
      block('pic1', common, u32(color,color,color,color), u16(mat), bytes(1,0), f32(l,t,r,t,l,b,r,b));
    }
  }
  emit(root);
  block('grp1', name('RootGroup',16), u16(0,0));
  const body = join(blocks);
  return join(ascii('RLYT'), u16(0xfeff,10), u32(body.length + 16), u16(16, blocks.length), body);
}

module.exports = { raster, tpl, brtex, archive, layout };
