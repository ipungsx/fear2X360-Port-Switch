// fear2-nx - the port's options menu (ZL + ZR + Minus): see fear2_menu.cpp.

#pragma once

namespace rex {
class Runtime;
}

namespace fear2::menu {

// Loads fear2_opciones.txt into the cvars; call at start, before the audio and the renderer read them.
void Cargar();

// Takes the controller filter and shows the menu when asked; call once the runtime exists.
void Instalar(rex::Runtime& runtime);

}  // namespace fear2::menu
