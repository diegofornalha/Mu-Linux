#!/usr/bin/env python3
"""Lleva a x4 las imágenes HD (x2) de la interfaz con Real-ESRGAN (BSD-3).

    hd-interface.py <carpeta interface> <salida> <pesos x2> [<fondo.png>]

Parte de la versión -hd de hoy, no de la clásica: el dibujo queda igual y sólo
se afina (desde la clásica la red inventaba manchas). Lo que no tenía -hd se
amplía dos veces. El resultado conserva el color medio de cada píxel de la
imagen de partida, así que no cambian ni los tonos ni las uniones entre piezas.

Salida: <salida>/<nombre>-hd.ozj|ozt, listos para copiar, y <salida>/png/ para
mirarlos. Pesos: RealESRGAN_x2plus.pth (github.com/xinntao/Real-ESRGAN).
"""
import io, os, struct, sys, time
import numpy as np
import torch
import torch.nn.functional as F
from PIL import Image
from spandrel import ModelLoader

PAD = 16
# Sin -hd a propósito: en la primera la red dibuja una raya que no existe, y la
# segunda es un degradado de 4 px.
SKIP = ('text_button', 'win_titlebar')
# Con transparencia: la decoración de los costados, los cursores y el marco del
# mapa. Las de las letras (Font*) y las placas Level_* quedan como están.
ALPHA = ('wdecorold', 'menu04', 'minimap', 'nis_rsframe', 'cursor', 'cursorattack', 'cursordontmove', 'cursoreye',
         'cursorget', 'cursorleanagainst', 'cursorpush', 'cursorrepair', 'cursorsitdown', 'cursortalk')


def network(model, x):
    """x: 1xCxHxW en 0..1 -> el doble de grande, sin marco inventado en el borde."""
    h, w = x.shape[2:]
    pads = [min(PAD, w - 1), min(PAD, w - 1), min(PAD, h - 1), min(PAD, h - 1)]
    big = F.pad(x, pads, mode='reflect')
    extra = [(-big.shape[3]) % 4, (-big.shape[2]) % 4]
    big = F.pad(big, [0, extra[0], 0, extra[1]], mode='replicate')
    with torch.inference_mode():
        # Por franjas: una imagen grande entera no entra en la memoria.
        rows, step, lap = [], 512, 32
        for y in range(0, big.shape[2], step):
            top, bottom = max(0, y - lap), min(big.shape[2], y + step + lap)
            part = model(big[:, :, top:bottom])
            rows.append(part[:, :, (y - top) * 2:(min(y + step, big.shape[2]) - top) * 2])
        y = torch.cat(rows, 2)
    y = y[:, :, pads[2] * 2:(pads[2] + h) * 2, pads[0] * 2:(pads[0] + w) * 2]
    for _ in range(2):
        y = y + F.interpolate(x - F.avg_pool2d(y, 2), scale_factor=2, mode='bicubic', align_corners=False)
    return y.clamp(0, 1)


def tensor(a): return torch.from_numpy(a.astype(np.float32) / 255).permute(2, 0, 1)[None]
def array(t): return (t[0].permute(1, 2, 0).numpy() * 255 + .5).astype(np.uint8)


def grow_color(rgb, alpha, steps=12):
    """Extiende el color de lo visible hacia lo transparente (que suele ser negro)."""
    known = (alpha > 0).float(); color = rgb * known
    kernel = torch.ones(1, 1, 3, 3)
    for _ in range(steps):
        count = F.conv2d(known, kernel, padding=1)
        total = F.conv2d(color.transpose(0, 1), kernel, padding=1).transpose(0, 1)
        fill = (known == 0) & (count > 0)
        color = torch.where(fill, total / count.clamp(min=1), color)
        known = torch.where(fill, torch.ones_like(known), known)
    return torch.where(known > 0, color, rgb)


def write_ozj(path, image):
    out = io.BytesIO(); image.save(out, 'JPEG', quality=95, subsampling=0, optimize=True)
    data = out.getvalue()
    open(path, 'wb').write(data[:24] + data)


def main():
    src, out, weights, *extra = sys.argv[1:]
    torch.set_num_threads(os.cpu_count())
    model = ModelLoader().load_from_file(weights).model.eval()
    os.makedirs(f'{out}/png', exist_ok=True)
    files = {f.lower(): f for f in os.listdir(src)}
    start = time.time()
    for low, name in sorted(files.items()):
        base, ext = os.path.splitext(low)
        if base.endswith('-hd') or base in SKIP or ext not in ('.ozj', '.ozt'): continue
        hd = files.get(base + '-hd' + ext)
        data = open(os.path.join(src, hd or name), 'rb').read()
        # El nombre que ya está en uso, con sus mayúsculas.
        target = hd or os.path.splitext(name)[0] + '-hd' + os.path.splitext(name)[1]
        if ext == '.ozj':
            image = Image.open(io.BytesIO(data[24:])).convert('RGB')
            if min(image.size) < 4: continue          # líneas de 1 px: no hay qué afinar
            x = tensor(np.asarray(image))
            for _ in range(1 if hd else 2): x = network(model, x)
            result = Image.fromarray(array(x))
            write_ozj(f'{out}/{target}', result)
        elif base in ALPHA:
            w, h = struct.unpack('<HH', data[16:20])
            raw = np.frombuffer(data, np.uint8, w * h * 4, 22).reshape(h, w, 4)[::-1, :, [2, 1, 0, 3]]
            full = tensor(raw); rgb, alpha = full[:, :3], full[:, 3:]
            rgb = grow_color(rgb, alpha)
            for _ in range(1 if hd else 2):
                rgb = network(model, rgb)
                alpha = network(model, alpha.repeat(1, 3, 1, 1)).mean(1, keepdim=True)
            result = Image.fromarray(array(torch.cat([rgb, alpha], 1)), 'RGBA')
            rows = np.asarray(result)[::-1, :, [2, 1, 0, 3]]
            open(f'{out}/{target}', 'wb').write(data[:16] + struct.pack('<HH', *result.size) + data[20:22] + rows.tobytes())
        else:
            continue
        result.save(f'{out}/png/{base}.png')
        print(target, image.size if ext == '.ozj' else (w, h), '->', result.size, flush=True)
    for path in extra:
        x = network(model, tensor(np.asarray(Image.open(path).convert('RGB'))))
        Image.fromarray(array(x)).save(f'{out}/png/{os.path.splitext(os.path.basename(path))[0]}-x2.png')
        print(path, tuple(x.shape[2:]), flush=True)
    print('%.0f s' % (time.time() - start))


main()
