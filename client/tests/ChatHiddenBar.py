#!/usr/bin/env python3
"""Con la ventana del chat apagada, el chat no toma el mouse en el mundo.

Compila el hit-test de verdad (ChatLB_hitTestInput) y recorre la pantalla entera, en
formato clásico y en los anchos:

- apagada (así empieza todo personaje), sólo responden los botones de abajo, y únicamente
  con el mouse cerca de ellos: en el resto de la pantalla el click camina y pega;
- encendida, la barra de desplazamiento responde donde se dibuja.
"""
import argparse
from pathlib import Path
import re
import tempfile

from SceneObjectPointer import ROOT, build_and_run, function

FIXTURE = r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
using DWORD=std::uint32_t; using BYTE=unsigned char;
#ifndef __fastcall
#define __fastcall
#endif
static void Require(bool ok, const char* what) { if (!ok) { std::fprintf(stderr, "FALLA: %s\n", what); std::exit(1); } }
struct ChatLBNode { ChatLBNode* next; };
struct ChatWidgetPointers { ChatLBNode *selected, *list2; };
static ChatWidgetPointers g_pointers;
static ChatWidgetPointers& ChatWidget_Pointers(DWORD*) { return g_pointers; }
static BYTE* ChatLBNode_Data(ChatLBNode* node) { return reinterpret_cast<BYTE*>(node); }
namespace EmoteMenu { static bool AnyOpen() { return false; } }
static int MouseX, MouseY, InputEnable, TabInputEnable, InputLength[2];
static char MouseRButton, InputText[2][256];
static DWORD g_bUseChatListBox;
'''

MAIN = r'''
int main() {
    // Seis líneas: el tamaño con que nace la ventana.
    DWORD self[64] = {}; self[13] = 270; self[14] = 90;
    long taken = 0, looked = 0;
    for (int shift : { 0, 32, 64, 107, 180 }) {
        g_bUseChatListBox = 0;
        self[11] = (DWORD)(int)Ui::ClassicChatX(shift); self[12] = (DWORD)(int)Ui::ClassicChatY;
        for (MouseY = 0; MouseY < 416; ++MouseY)
            for (MouseX = -shift; MouseX < 640 + shift; ++MouseX, ++looked)
                Require(!ChatLB_hitTestInput(self), "con el chat apagado algo toma el mouse arriba de la barra");
        // Los botones de abajo siguen respondiendo, con el mouse cerca.
        MouseX = (int)ChatButtonsX() + 4; MouseY = 440; ChatLB_hitTestInput(self);
        MouseY = (int)ChatButtonsY() + 4;
        Require(ChatLB_hitTestInput(self) != 0, "apagado, los botones del chat no responden");
        // Encendida: la barra del borde derecho, en las dos posiciones de la ventana.
        g_bUseChatListBox = 1;
        for (int left : { 186, 0 }) {
            self[11] = (DWORD)left; self[12] = 420; self[48] = 0;
            for (MouseY = 0; MouseY < 414; ++MouseY)
                for (MouseX = 0; MouseX < 640; ++MouseX) {
                    const bool bar = MouseX >= left + 240 && MouseX < left + 273 && MouseY >= 326;
                    Require((ChatLB_hitTestInput(self) != 0) == bar, "la barra del chat no responde donde se dibuja");
                    taken += bar;
                }
        }
    }
    std::printf("Chat: %ld puntos libres con la ventana apagada; la barra responde en %ld con la ventana encendida\n", looked, taken);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    chat = (ROOT / "src/ui/ChatListBox.cpp").read_text(encoding="utf-8")
    values = (ROOT / "src/globals.cpp").read_text(encoding="utf-8")
    panels = (ROOT / "src/ui/PanelAnchor.h").read_text(encoding="utf-8").replace("#pragma once", "")
    source = "\n".join([
        FIXTURE, *re.findall(r"^float +ChatListBox_TabButton\w+ *= *[\d.f]+;", values, re.M),
        panels,
        function(chat, "Chat_BBoxHit"), *re.findall(r"^#define FUN_0040c490.*$", chat, re.M),
        *re.findall(r"^static bool ChatTyping\(\).*$", chat, re.M),
        function(chat, "ChatButtonsX"), function(chat, "ChatButtonsY"),
        function(chat, "ChatLB_hitTestInput"), MAIN])
    with tempfile.TemporaryDirectory(prefix="mu-chat-bar-") as temp:
        print(build_and_run(Path(temp) / "current", source, args).splitlines()[-1])


if __name__ == "__main__":
    main()
