#!/usr/bin/env node
'use strict';
// Convierte los SVG de la interfaz al formato del cliente: <nombre>.ozt (TGA de
// 32 bits con 4 bytes de cabecera, como los demás de Content/ui/interface) y
// <nombre>-hd.ozt, del doble.  El juego no lee SVG; los de esta carpeta son el
// original de cada botón.
//
// Uso: svg2ozt.js <ancho>x<alto> <carpeta de salida> <archivo.svg>...
//   svg2ozt.js 48x48 ../../bin/Client/Content/ui/interface Level_plus*.svg
//   svg2ozt.js 64x48 ../../bin/Client/Content/ui/interface Level_wide*.svg
//
// Dibuja con Chromium (npm i playwright-core).  PLAYWRIGHT y CHROME permiten
// indicar otra carpeta del módulo y otro ejecutable.
const fs = require('fs');
const path = require('path');
const { chromium } = require(process.env.PLAYWRIGHT || 'playwright-core');

const FOOTER = Buffer.concat([Buffer.alloc(8), Buffer.from('TRUEVISION-XFILE.\0', 'latin1')]);

// rgba: filas de arriba hacia abajo.  El TGA va en BGRA y de abajo hacia arriba.
function ozt(rgba, width, height) {
  const header = Buffer.alloc(18);
  header[2] = 2;                       // color sin comprimir
  header.writeUInt16LE(width, 12);
  header.writeUInt16LE(height, 14);
  header[16] = 32;
  header[17] = 8;                      // 8 bits de alfa, origen abajo a la izquierda
  const pixels = Buffer.alloc(width * height * 4);
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const from = (y * width + x) * 4, to = ((height - 1 - y) * width + x) * 4;
      pixels[to] = rgba[from + 2];
      pixels[to + 1] = rgba[from + 1];
      pixels[to + 2] = rgba[from];
      pixels[to + 3] = rgba[from + 3];
    }
  return Buffer.concat([header.subarray(0, 4), header, pixels, FOOTER]);
}

async function main() {
  const [size, out, ...files] = process.argv.slice(2);
  const match = /^(\d+)x(\d+)$/.exec(size || '');
  if (!match || !out || !files.length) {
    console.error('Uso: svg2ozt.js <ancho>x<alto> <carpeta de salida> <archivo.svg>...');
    process.exit(2);
  }
  const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined, args: ['--no-sandbox'] });
  try {
    const page = await browser.newPage();
    for (const file of files) {
      const svg = fs.readFileSync(file, 'utf8');
      for (const [suffix, k] of [['', 1], ['-hd', 2]]) {
        const width = match[1] * k, height = match[2] * k;
        const pixels = await page.evaluate(async ([source, w, h]) => {
          const root = new DOMParser().parseFromString(source, 'image/svg+xml').documentElement;
          root.setAttribute('width', w);
          root.setAttribute('height', h);
          root.setAttribute('preserveAspectRatio', 'none');
          const image = new Image();
          image.src = 'data:image/svg+xml,' + encodeURIComponent(new XMLSerializer().serializeToString(root));
          await image.decode();
          const canvas = document.createElement('canvas');
          canvas.width = w;
          canvas.height = h;
          const context = canvas.getContext('2d');
          context.drawImage(image, 0, 0, w, h);
          return Array.from(context.getImageData(0, 0, w, h).data);
        }, [svg, width, height]);
        const target = path.join(out, path.basename(file, '.svg') + suffix + '.ozt');
        fs.writeFileSync(target, ozt(pixels, width, height));
        console.log(target + ' ' + width + 'x' + height);
      }
    }
  } finally {
    await browser.close();
  }
}

main().catch((error) => { console.error(String(error)); process.exit(1); });
