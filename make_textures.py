# Genera texturas PNG procedurales (sin dependencias): pasto, tierra y troncos.
import zlib, struct, random

def write_png(path, w, h, pixels):
    raw = b''.join(b'\x00' + bytes(pixels[y*w*3:(y+1)*w*3]) for y in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    open(path, 'wb').write(png)

def make(path, w, h, fn):
    px = bytearray(w*h*3)
    for y in range(h):
        for x in range(w):
            r, g, b = fn(x, y)
            i = (y*w + x)*3
            px[i], px[i+1], px[i+2] = max(0,min(255,int(r))), max(0,min(255,int(g))), max(0,min(255,int(b)))
    write_png(path, w, h, px)

random.seed(7)
noise = [[random.random() for _ in range(64)] for _ in range(64)]

def grass(x, y):
    n = noise[y % 64][x % 64]
    j = random.randint(-12, 12)
    blade = 1.0 if (x * 7 + y * 3) % 11 == 0 else 0.0
    return 40 + n*25 + j*0.3, 95 + n*60 + blade*40, 35 + n*20

def dirt(x, y):
    n = noise[(y+17) % 64][(x+5) % 64]
    v = random.randint(-10, 10)
    return 96 + n*40 + v, 70 + n*30 + v, 42 + n*18

def logs(x, y):
    # tablones verticales con vetas
    plank = (x // 16) % 2
    grain = noise[y % 64][(x*3) % 64]
    seam = 1.0 if x % 16 == 0 else 0.0
    base = 120 + plank*18 + grain*30
    if seam: base -= 60
    return base, base*0.68, base*0.4

make('textures/grass.png', 64, 64, grass)
make('textures/dirt.png', 64, 64, dirt)
make('textures/logs.png', 64, 64, logs)
print('texturas listas')
