# Terror PS2

Juego de terror en primera persona para PS2 (ps2sdk + gsKit).

## Compilar
    make

## Probar
Con ps2link / ps2client, copiá `terror.elf` y la carpeta `textures/` al host y ejecutá el ELF.

## Controles
- Stick izquierdo: moverse
- Stick derecho: mirar
- X: saltar
- L1: prender / apagar la linterna

## Archivos
- main.c: render, cámara, entrada, loop
- physics.c / physics.h: gravedad, colisiones, terreno, persecución del bicho
- make_textures.py: genera las PNG de pasto, tierra y troncos
