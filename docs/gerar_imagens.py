#!/usr/bin/env python3
# Esp-32-S3-Teclado-Mouse — imagens do README
# Copyright (c) 2026 Alexandre Ferreira
# https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
# Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
"""Gera as imagens do README em inglês a partir das em português e exporta os PNGs.

Fonte: <nome>.pt.svg (editar estes). Gera <nome>.en.svg, <nome>.pt.png e <nome>.en.png.
Uso: python3 docs/gerar_imagens.py   (precisa do inkscape)
"""
import pathlib
import subprocess

PASTA = pathlib.Path(__file__).resolve().parent

# Textos trocados inteiros (o que está entre > e <). Mesmo texto, mesma tradução.
TEXTOS = {
    # celular-linux
    "O celular controlando um PC com Debian ou uma TV": "The phone controlling a Debian PC or a TV",
    "O teclado e o touchpad do celular vão, pelo Bluetooth e pela placa, para o computador ou a TV":
        "The phone's keyboard and touchpad go, over Bluetooth and through the board, to the computer or the TV",
    "Início": "Home", "ou uma TV": "or a TV", "ou outro celular": "or another phone", "ou": "or",
    "para o PC ou a TV, a placa é um teclado e um mouse comuns, sem driver":
        "to the PC or the TV, the board is an ordinary keyboard and mouse, no driver",
    "toque = clique · 2 dedos = rolar / botão direito": "tap = click · 2 fingers = scroll / right click",
    "português": "English",
    "Celular com o app": "Phone with the app",
    "o teclado do Android e o touchpad": "Android's own keyboard and the touchpad",
    "compras.txt": "shopping.txt",
    "compras.txt — Kate": "shopping.txt — Kate",
    "Arquivo": "File", "Editar": "Edit", "Exibir": "View", "Ferramentas": "Tools",
    "Lista de compras:": "Shopping list:",
    "- café, pão, açúcar": "- coffee, bread, sugar",
    "- maçã e limão": "- apples and lemons",
    "- iogurte": "- yogurt",
    "cabo USB": "USB cable",
    "para o PC, a placa é um teclado e um mouse comuns, sem driver":
        "to the PC, the board is an ordinary keyboard and mouse, no driver",
    "PC com Debian": "Debian PC",
    # linux-celular
    "O app do Debian controlando um celular": "The Debian app controlling a phone",
    "O mouse e o teclado do PC ficam presos na janela e vão, pelo Bluetooth e pela placa, para o celular":
        "The PC's mouse and keyboard are locked into the window and go, over Bluetooth and through the board, to the phone",
    "Conectado: ESP32-Teclado": "Connected: ESP32-Teclado",
    "Procurar placa": "Find board", "Conectar": "Connect", "Desconectar": "Disconnect",
    "Esquecer placa": "Forget board", "ⓘ Sobre": "ⓘ About",
    "MOUSE E TECLADO PRESOS": "MOUSE AND KEYBOARD LOCKED",
    "O mouse e o teclado deste PC controlam o aparelho da placa.":
        "This PC's mouse and keyboard control the board's device.",
    "Para soltar: aperte e solte Ctrl+Alt.": "To release: press and release Ctrl+Alt.",
    "Velocidade:": "Speed:", "Texto enviado": "Sent text", "Limpar": "Clear",
    "Oi! Chego às 18h.": "Hi! I'll be there at 6.",
    "Levo o pão de queijo ⏎": "I'll bring dessert ⏎",
    "Levo o pão de queijo": "I'll bring dessert",
    "Teclas especiais": "Special keys", "Navegação": "Navigation", "Atalhos": "Shortcuts",
    "Terminais": "Terminals", "Segurar:": "Hold:",
    "Digitar um texto": "Type a text", "Escreva aqui e clique em Digitar…": "Write here and click Type…",
    "Digitar": "Type", "Colar a área de transferência": "Paste the clipboard",
    "o cursor some e fica preso na janela (Wayland)": "the cursor hides and stays locked in the window (Wayland)",
    "placa": "board", "cabo USB-C (OTG)": "USB-C cable (OTG)",
    "para o celular, a placa é": "to the phone, the board is",
    "um teclado e um mouse": "a keyboard and a mouse",
    "Celular": "Phone", "ponteiro e texto vindos do PC": "pointer and text coming from the PC",
    "Mãe": "Mom", "Que horas você chega": "What time will you", "para o jantar?": "get here for dinner?",
    # botões (iguais nas duas imagens)
    "Esquerdo": "Left", "Meio": "Middle", "Direito": "Right",
}


def traduzir(svg: str) -> str:
    for pt, en in TEXTOS.items():
        svg = svg.replace(f">{pt}<", f">{en}<")
    return svg


def png(svg: pathlib.Path) -> None:
    subprocess.run(["inkscape", str(svg), "--export-type=png",
                    f"--export-filename={svg.with_suffix('.png')}"],
                   check=True, stderr=subprocess.DEVNULL)


for pt in sorted(PASTA.glob("*.pt.svg")):
    en = pt.with_name(pt.name.replace(".pt.svg", ".en.svg"))
    en.write_text(traduzir(pt.read_text(encoding="utf-8")), encoding="utf-8")
    png(pt)
    png(en)
    print(pt.name, "→", en.name, "+ PNGs")
