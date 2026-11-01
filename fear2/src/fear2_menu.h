// fear2-nx - the port's options menu (ZL + ZR + Minus): see fear2_menu.cpp.

#pragma once

namespace rex {
class Runtime;
}

namespace fear2::menu {

// Takes the controller filter and shows the menu when asked; call once the runtime exists.
void Instalar(rex::Runtime& runtime);

}  // namespace fear2::menu
