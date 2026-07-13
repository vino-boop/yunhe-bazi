import { Resvg } from '@resvg/resvg-js';
import { readFileSync, writeFileSync } from 'fs';

const svg = readFileSync('../public/logo.svg');

const W = 48, H = 54;
const resvg = new Resvg(svg, {
    fitTo: { mode: 'width', value: W },
    background: 'rgba(0,0,0,0)',
});
const img = resvg.render();
const png = img.asPng();
const rgba = img.pixels;  // Uint8Array, RGBA, W*H*4 bytes

// Generate 1-bit mask (1 = logo shape, 0 = background)
// MSB = leftmost pixel, rows are byte-aligned (W=64 → 8 bytes/row, no padding)
const rowBytes = Math.ceil(W / 8);
const numBytes = rowBytes * H;
const mask = new Uint8Array(numBytes);

for (let row = 0; row < H; row++) {
    for (let col = 0; col < W; col++) {
        const a = rgba[(row * W + col) * 4 + 3];
        if (a > 128) {
            mask[row * rowBytes + (col >> 3)] |= (0x80 >> (col & 7));
        }
    }
}

// Write C header — colors applied at runtime via drawBitmap(x,y,mask,w,h,C_GOLD,C_BG)
const lines = [
    '#pragma once',
    '#include <stdint.h>',
    `static const int LOGO_W = ${W};`,
    `static const int LOGO_H = ${H};`,
    `static const uint8_t LOGO_MASK[${numBytes}] = {`,
];
for (let row = 0; row < H; row++) {
    const vals = [];
    for (let b = 0; b < rowBytes; b++) {
        vals.push(`0x${mask[row * rowBytes + b].toString(16).padStart(2, '0')}`);
    }
    lines.push('    ' + vals.join(',') + (row < H - 1 ? ',' : ''));
}
lines.push('};');

writeFileSync('../src/logo_data.h', lines.join('\n'));
console.log(`Done: ${W}x${H} = ${numBytes} bytes → src/logo_data.h`);

writeFileSync('logo_preview.png', Buffer.from(png));
console.log('Preview: tools/logo_preview.png');
