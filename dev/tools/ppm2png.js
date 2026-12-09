// Minimal PPM(P6) -> PNG converter (no deps) for eyeballing wasm renders.
const fs = require('fs');
const zlib = require('zlib');

const inFile = process.argv[2] || 'out.ppm';
const outFile = process.argv[3] || 'out.png';

const buf = fs.readFileSync(inFile);
// Parse header: P6\nW H\n255\n
let pos = 0, tokens = [];
while (tokens.length < 4) {
  while (buf[pos] === 0x23) { while (buf[pos] !== 0x0a) pos++; } // comment
  let s = pos;
  while (buf[pos] !== 0x0a && buf[pos] !== 0x20 && buf[pos] !== 0x09) pos++;
  tokens.push(buf.slice(s, pos).toString());
  while (buf[pos] === 0x0a || buf[pos] === 0x20 || buf[pos] === 0x09) pos++;
}
const W = +tokens[1], H = +tokens[2];
const pixels = buf.slice(pos, pos + W * H * 3);

const raw = Buffer.alloc((W * 3 + 1) * H);
for (let y = 0; y < H; y++) {
  raw[y * (W * 3 + 1)] = 0;
  pixels.copy(raw, y * (W * 3 + 1) + 1, y * W * 3, (y + 1) * W * 3);
}

function crc32(data) {
  let table = crc32.table || (crc32.table = (() => {
    const t = new Int32Array(256);
    for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c; }
    return t;
  })());
  let c = -1;
  for (let i = 0; i < data.length; i++) c = table[(c ^ data[i]) & 0xff] ^ (c >>> 8);
  return (c ^ -1) >>> 0;
}
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const t = Buffer.from(type, 'ascii');
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(Buffer.concat([t, data])));
  return Buffer.concat([len, t, data, crc]);
}
const ihdr = Buffer.alloc(13);
ihdr.writeUInt32BE(W, 0); ihdr.writeUInt32BE(H, 4);
ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
const png = Buffer.concat([
  Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
  chunk('IHDR', ihdr),
  chunk('IDAT', zlib.deflateSync(raw, { level: 9 })),
  chunk('IEND', Buffer.alloc(0)),
]);
fs.writeFileSync(outFile, png);
console.log(`wrote ${outFile} ${W}x${H}`);