import fs from 'node:fs';
import { deflateSync } from 'node:zlib';

const sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256];
const accent = [255, 100, 45, 255];
const background = [12, 12, 13, 255];
const outline = [119, 48, 25, 255];
const transparent = [0, 0, 0, 0];

// Angular K and a terminal prompt, drawn on a 32-unit grid.
const shapes = [
  [[8,7],[12,7],[12,16],[20,7],[25,7],[16,17],[25,25],[19,25],[12,19],[12,25],[8,25]],
  [[23,27],[27,27],[27,28.5],[23,28.5]],
];

function polygon(x, y, points) {
  let inside = false;
  for (let i = 0, j = points.length - 1; i < points.length; j = i++) {
    const [ax, ay] = points[i];
    const [bx, by] = points[j];
    if ((ay > y) !== (by > y) && x < ax + (bx - ax) * (y - ay) / (by - ay)) inside = !inside;
  }
  return inside;
}

function colorAt(x, y) {
  const corner = Math.min(x, 32 - x) + Math.min(y, 32 - y);
  const edge = Math.min(x, y, 32 - x, 32 - y);
  if (edge < 1 || corner < 5.5) return transparent;
  if (edge < 2.1 || corner < 7) return outline;
  if (shapes.some(shape => polygon(x, y, shape))) return accent;
  return background;
}

function crc32(bytes) {
  let crc = -1;
  for (const byte of bytes) {
    crc ^= byte;
    for (let i = 0; i < 8; ++i) crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
  }
  return (crc ^ -1) >>> 0;
}

function pngChunk(name, payload) {
  const content = Buffer.concat([Buffer.from(name), payload]);
  const size = Buffer.alloc(4);
  const crc = Buffer.alloc(4);
  size.writeUInt32BE(payload.length);
  crc.writeUInt32BE(crc32(content));
  return Buffer.concat([size, content, crc]);
}

function png(size) {
  const header = Buffer.alloc(13);
  header.writeUInt32BE(size, 0);
  header.writeUInt32BE(size, 4);
  header[8] = 8;
  header[9] = 6;
  const stride = size * 4 + 1;
  const pixels = Buffer.alloc(stride * size);
  const samples = 4;
  for (let row = 0; row < size; ++row) {
    for (let column = 0; column < size; ++column) {
      const sum = [0, 0, 0, 0];
      for (let sy = 0; sy < samples; ++sy) {
        for (let sx = 0; sx < samples; ++sx) {
          const x = (column + (sx + .5) / samples) * 32 / size;
          const y = (row + (sy + .5) / samples) * 32 / size;
          const sample = colorAt(x, y);
          sum[3] += sample[3];
          for (let i = 0; i < 3; ++i) sum[i] += sample[i] * sample[3];
        }
      }
      const offset = row * stride + column * 4 + 1;
      if (!sum[3]) continue;
      for (let i = 0; i < 3; ++i) pixels[offset + i] = Math.round(sum[i] / sum[3]);
      pixels[offset + 3] = Math.round(sum[3] / (samples * samples));
    }
  }
  return Buffer.concat([
    Buffer.from([137,80,78,71,13,10,26,10]), pngChunk('IHDR',header),
    pngChunk('IDAT', deflateSync(pixels)), pngChunk('IEND',Buffer.alloc(0)),
  ]);
}

const directory = Buffer.alloc(sizes.length * 16 + 6);
directory.writeUInt16LE(1, 2);
directory.writeUInt16LE(sizes.length, 4);
let payloadOffset = directory.length;
const images = sizes.map((size, index) => {
  const image = png(size);
  const entry = 6 + index * 16;
  directory[entry] = directory[entry + 1] = size === 256 ? 0 : size;
  directory.writeUInt16LE(1, entry + 4);
  directory.writeUInt16LE(32, entry + 6);
  directory.writeUInt32LE(image.length, entry + 8);
  directory.writeUInt32LE(payloadOffset, entry + 12);
  payloadOffset += image.length;
  return image;
});
fs.writeFileSync(new URL('Assets/app.ico',import.meta.url), Buffer.concat([directory,...images]));
