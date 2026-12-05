// Generates a 256x256 PPM asset (spectrum gradient + prism triangle) for the
// image pipeline example. Zero dependencies.
const fs = require('fs');

const W = 256, H = 256;
const buf = Buffer.alloc(W * H * 3);

function mix(a, b, t) {
  return [
    Math.round(a[0] + (b[0] - a[0]) * t),
    Math.round(a[1] + (b[1] - a[1]) * t),
    Math.round(a[2] + (b[2] - a[2]) * t),
  ];
}

const cyan = [110, 231, 249], violet = [167, 139, 250], amber = [251, 191, 36];

for (let y = 0; y < H; y++) {
  for (let x = 0; x < W; x++) {
    const t = (x / (W - 1)) * 0.65 + (y / (H - 1)) * 0.35;
    const c = t < 0.55 ? mix(cyan, violet, t / 0.55) : mix(violet, amber, (t - 0.55) / 0.45);
    const i = (y * W + x) * 3;
    buf[i] = c[0]; buf[i + 1] = c[1]; buf[i + 2] = c[2];
  }
}

// Dark prism triangle
function inTriangle(px, py, ax, ay, bx, by, cx, cy) {
  const d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
  const d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
  const d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
  return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}

for (let y = 0; y < H; y++) {
  for (let x = 0; x < W; x++) {
    if (inTriangle(x, y, 128, 46, 206, 186, 50, 186)) {
      const i = (y * W + x) * 3;
      buf[i] = 8; buf[i + 1] = 10; buf[i + 2] = 16;
    }
  }
}

const header = Buffer.from(`P6\n${W} ${H}\n255\n`, 'ascii');
fs.writeFileSync('tools/prism.ppm', Buffer.concat([header, buf]));
console.log('wrote tools/prism.ppm');