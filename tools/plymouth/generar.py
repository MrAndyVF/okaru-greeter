#!/usr/bin/env python3
"""Genera los temas de Plymouth de OKARU en data/plymouth (las PNG se versionan; volver a correrlo solo al cambiarlos).

- okaru-bgrt: logo del firmware (ACPI BGRT) al centro, logo de OKARU abajo y el giro de OKARU.
- okaru: estándar para equipos sin BGRT: fondo negro, logo de OKARU al centro y el giro debajo.

El giro: 12 bloques cuadrados en anillo (el arte de bloques del logo) con una cola que se apaga, en el degradado
vertical del logo (#7095c8 → #c89570). Plymouth (two-step) lo avanza a 30 cuadros por segundo: 36 cuadros = 1,2 s.
Requiere python-pillow y rsvg-convert (librsvg).
"""
import math
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

RAIZ = Path(__file__).resolve().parents[2]
LOGO = RAIZ / "assets" / "okaru-logo.svg"
DESTINO = RAIZ / "data" / "plymouth"
ARRIBA = (0x70, 0x95, 0xC8)
ABAJO = (0xC8, 0x95, 0x70)


def degradado(t):
    return tuple(round(a + (b - a) * t) for a, b in zip(ARRIBA, ABAJO))


def logo(destino, escala):
    # Escala por múltiplos de 0,1: los bloques de 10 unidades del SVG caen en píxeles enteros (sin bordes difusos).
    subprocess.run(["rsvg-convert", "-z", str(escala), "-o", str(destino), str(LOGO)], check=True)


def giro(carpeta, bloque=8, radio=22, cuadros=36, bloques=12, cola=7):
    lado = 2 * (radio + bloque)
    for n in range(cuadros):
        img = Image.new("RGBA", (lado, lado), (0, 0, 0, 0))
        dib = ImageDraw.Draw(img)
        cabeza = n * bloques / cuadros
        for i in range(bloques):
            atras = (cabeza - i) % bloques  # cuántas posiciones detrás de la cabeza va este bloque
            intensidad = max(0.0, 1.0 - atras / cola)
            if intensidad <= 0.0:
                continue
            ang = 2 * math.pi * i / bloques - math.pi / 2
            cx = lado / 2 + radio * math.cos(ang)
            cy = lado / 2 + radio * math.sin(ang)
            x = round(cx - bloque / 2)
            y = round(cy - bloque / 2)
            color = degradado(y / (lado - bloque))
            alfa = round(255 * (0.15 + 0.85 * intensidad))
            dib.rectangle([x, y, x + bloque - 1, y + bloque - 1], fill=(*color, alfa))
        img.save(carpeta / f"throbber-{n + 1:04d}.png")


def dialogo(carpeta):
    # Campo de contraseña (p. ej. disco cifrado): rectángulo con borde del color primario, como en el greeter.
    entry = Image.new("RGBA", (320, 40), (0, 0, 0, 0))
    ImageDraw.Draw(entry).rectangle([0, 0, 319, 39], fill=(255, 255, 255, 20), outline=(*ARRIBA, 255), width=1)
    entry.save(carpeta / "entry.png")
    bullet = Image.new("RGBA", (8, 8), (230, 233, 240, 255))
    bullet.save(carpeta / "bullet.png")
    # Candado y bloq. mayús en arte de bloques de 4 px.
    lock = Image.new("RGBA", (16, 20), (0, 0, 0, 0))
    d = ImageDraw.Draw(lock)
    d.rectangle([4, 0, 11, 3], fill=(*ARRIBA, 255))
    d.rectangle([0, 4, 3, 7], fill=(*ARRIBA, 255))
    d.rectangle([12, 4, 15, 7], fill=(*ARRIBA, 255))
    d.rectangle([0, 8, 15, 19], fill=(*ARRIBA, 255))
    lock.save(carpeta / "lock.png")
    caps = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    d = ImageDraw.Draw(caps)
    d.rectangle([6, 0, 9, 3], fill=(*ABAJO, 255))
    d.rectangle([2, 4, 13, 7], fill=(*ABAJO, 255))
    d.rectangle([5, 8, 10, 11], fill=(*ABAJO, 255))
    d.rectangle([2, 13, 13, 15], fill=(*ABAJO, 255))
    caps.save(carpeta / "capslock.png")


TEMA = """[Plymouth Theme]
Name={nombre}
Description={descripcion}
ModuleName=two-step

[two-step]
Font=JetBrainsMono Nerd Font 12
TitleFont=JetBrainsMono Nerd Font 24
MonospaceFont=JetBrainsMono Nerd Font 12
ImageDir=/usr/share/plymouth/themes/{nombre}
DialogHorizontalAlignment=.5
DialogVerticalAlignment=.382
TitleHorizontalAlignment=.5
TitleVerticalAlignment=.382
HorizontalAlignment=.5
VerticalAlignment={giro_v}
WatermarkHorizontalAlignment=.5
WatermarkVerticalAlignment={marca_v}
Transition=none
TransitionDuration=0.0
BackgroundStartColor=0x000000
BackgroundEndColor=0x000000
ProgressBarBackgroundColor=0x1a1d24
ProgressBarForegroundColor=0x7095c8
DialogClearsFirmwareBackground={limpia}
MessageBelowAnimation=true

[boot-up]
UseEndAnimation=false
UseFirmwareBackground={firmware}

[shutdown]
UseEndAnimation=false
UseFirmwareBackground={firmware}

[reboot]
UseEndAnimation=false
UseFirmwareBackground={firmware}

[updates]
SuppressMessages=true
ProgressBarShowPercentComplete=true
UseProgressBar=true
Title=Instalando actualizaciones…
SubTitle=No apagues el equipo

[system-upgrade]
SuppressMessages=true
ProgressBarShowPercentComplete=true
UseProgressBar=true
Title=Actualizando el sistema…
SubTitle=No apagues el equipo

[firmware-upgrade]
SuppressMessages=true
ProgressBarShowPercentComplete=true
UseProgressBar=true
Title=Actualizando el firmware…
SubTitle=No apagues el equipo

[system-reset]
SuppressMessages=true
ProgressBarShowPercentComplete=true
UseProgressBar=true
Title=Restableciendo el sistema…
SubTitle=No apagues el equipo
"""


def tema(nombre, descripcion, escala_logo, giro_v, marca_v, firmware):
    carpeta = DESTINO / nombre
    shutil.rmtree(carpeta, ignore_errors=True)
    carpeta.mkdir(parents=True)
    logo(carpeta / "watermark.png", escala_logo)
    giro(carpeta)
    dialogo(carpeta)
    (carpeta / f"{nombre}.plymouth").write_text(
        TEMA.format(
            nombre=nombre,
            descripcion=descripcion,
            giro_v=giro_v,
            marca_v=marca_v,
            firmware="true" if firmware else "false",
            limpia="true" if firmware else "false",
        )
    )


def main():
    if shutil.which("rsvg-convert") is None:
        sys.exit("falta rsvg-convert (librsvg)")
    tema("okaru-bgrt", "OKARU: logo del firmware, logo de OKARU abajo y su giro", 0.4, ".75", ".92", True)
    tema("okaru", "OKARU: logo de OKARU al centro y su giro", 0.8, ".72", ".45", False)


if __name__ == "__main__":
    main()
