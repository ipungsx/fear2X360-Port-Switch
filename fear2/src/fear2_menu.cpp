// fear2-nx - the port's settings menu: ZL + ZR + Minus opens it over the game (the presenter paints it, sdk-patches/0028:
// no ImGui, which would move presentation to the UI thread), and while it is open the game sees the controller idle.
// Up / Down choose the row, Left / Right change it (felt at once where it can be), A saves, B closes without saving
// (what was changed live goes back). The choices are kept in fear2_opciones.txt beside the NRO ("name=value" lines)
// and loaded at start (Cargar, from fear2_app.h before the audio and the renderer start).
//
// Rows (each a cvar, so fear2.toml can set them too; the file wins):
//   frame rate     fear2_fps_tope            the game's own 45 (autoexec.cfg MaxFPS), 40 or 30: even frame times
//   texture filter nfsmw_nativo_anisotropico trilinear as on the 360, or 2x-16x anisotropic (next start: samplers are
//                                            made once)
//   FPS counter    switch_contador_fps       on / off
//   handheld GPU   fear2_gpu_portatil_mhz    307 / 384 / 460 MHz through Horizon's profiles (no overclock)
//   audio buffer   audio_switch_tramas_en_cola  53 / 107 / 160 ms (next start): more absorbs a busy CPU, later sound
//   vibration      input_vibracion_fuerza    0-100 % of the game's (sdk-patches/0032)
// The overlay's font has upper-case letters, digits and . : / ( ) - + > ! , x: no < or %.

#include "fear2_menu.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/input/filtro_mando.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/ui/superposicion.h>

#if defined(__SWITCH__)
#include <switch.h>
#include <rex/ui/switch_apm.h>
#endif

REXCVAR_DECLARE(double, input_vibracion_fuerza);        // src/input/switch/switch_input_driver.cpp
REXCVAR_DECLARE(int32_t, nfsmw_nativo_anisotropico);    // src/x360/deko/texturas.cpp
REXCVAR_DECLARE(bool, nfsmw_nativo_mipmaps);            // src/x360/deko/texturas.cpp
REXCVAR_DECLARE(bool, nfsmw_nativo_z_temprana);         // src/x360/deko/dibujos.cpp
REXCVAR_DECLARE(bool, nfsmw_dk_compresion_color);       // src/x360/deko/destinos.cpp
REXCVAR_DECLARE(bool, nfsmw_dk_compresion_profundidad); // src/x360/deko/destinos.cpp
REXCVAR_DECLARE(bool, nfsmw_nativo_saltar_borrados_repetidos);  // src/x360/deko/destinos.cpp
REXCVAR_DECLARE(bool, nfsmw_nativo_rampa_gamma);        // src/x360/deko/destinos.cpp
REXCVAR_DECLARE(int32_t, nfsmw_nativo_leer_resueltas_texels);  // src/x360/deko/destinos.cpp
REXCVAR_DECLARE(bool, switch_contador_fps);             // src/ui/deko3d/presentador.cpp
REXCVAR_DECLARE(int32_t, audio_switch_tramas_en_cola);  // src/audio/switch/switch_audio_system.cpp
REXCVAR_DECLARE(uint32_t, user_language);               // src/kernel/xam/xam_user.cpp
REXCVAR_DECLARE(int32_t, fear2_fps_tope);               // fear2_gpu.cpp
REXCVAR_DECLARE(int32_t, fear2_gpu_portatil_mhz);       // fear2_app.h
REXCVAR_DECLARE(bool, fear2_single_tile);               // fear2_tiling.cpp
REXCVAR_DECLARE(bool, fear2_oclusion_real);             // fear2_gpu.cpp
REXCVAR_DECLARE(bool, fear2_gfx_sombras);               // fear2_gpu.cpp
REXCVAR_DECLARE(bool, fear2_gfx_posproceso);            // fear2_gpu.cpp
REXCVAR_DECLARE(bool, fear2_gfx_calcomanias);           // fear2_gpu.cpp
REXCVAR_DECLARE(bool, fear2_gfx_particulas);            // fear2_gpu.cpp

#ifndef FEAR2_VERSION
#define FEAR2_VERSION "?"
#endif

namespace fear2::menu {
namespace {

#if defined(__SWITCH__)
constexpr uint64_t kCombinacion = HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Minus;
constexpr uint64_t kArriba = HidNpadButton_Up | HidNpadButton_StickLUp;
constexpr uint64_t kAbajo = HidNpadButton_Down | HidNpadButton_StickLDown;
constexpr uint64_t kIzquierda = HidNpadButton_Left | HidNpadButton_StickLLeft;
constexpr uint64_t kDerecha = HidNpadButton_Right | HidNpadButton_StickLRight;
constexpr uint64_t kAceptar = HidNpadButton_A;
constexpr uint64_t kCerrar = HidNpadButton_B;
#else
constexpr uint64_t kCombinacion = 0, kArriba = 0, kAbajo = 0, kIzquierda = 0, kDerecha = 0, kAceptar = 0,
                   kCerrar = 0;
#endif

struct Opcion {
  const char* clave;   // in fear2_opciones.txt
  const char* titulo;  // on screen
  std::vector<int32_t> valores;
  std::vector<const char*> nombres;
  bool al_reiniciar;  // applies at the next start
  int32_t (*leer)();
  void (*aplicar)(int32_t);
};

void AplicarGpu(int32_t mhz) {
  REXCVAR_SET(fear2_gpu_portatil_mhz, mhz);
#if defined(__SWITCH__)
  RexSwitchApmPedirGpuMhz(mhz);
  RexSwitchApmAplicar();
#endif
}

constexpr size_t kFilas = 20;
constexpr size_t kVisibles = 10;

const std::array<Opcion, kFilas>& Opciones() {
  static const std::array<Opcion, kFilas> opciones = {{
      {"single_tile", "RENDER MODE", {1, 0}, {"1-TILE (FAST)", "2-TILE (360)"}, true,
       [] { return int32_t(REXCVAR_GET(fear2_single_tile)); },
       [](int32_t v) { REXCVAR_SET(fear2_single_tile, v != 0); }},
      {"fps", "FRAME RATE", {0, 40, 30, 25, 20}, {"45 FPS (GAME)", "40 FPS", "30 FPS", "25 FPS", "20 FPS"}, false,
       [] { return REXCVAR_GET(fear2_fps_tope); }, [](int32_t v) { REXCVAR_SET(fear2_fps_tope, v); }},
      {"gpu_mhz", "HANDHELD GPU", {307, 384, 460}, {"307 MHZ", "384 MHZ", "460 MHZ"}, false,
       [] {
         const int32_t v = REXCVAR_GET(fear2_gpu_portatil_mhz);
         return v > 0 ? v : 307;
       },
       &AplicarGpu},
      {"idioma", "LANGUAGE", {1, 2, 3, 4, 5, 6, 11, 12},
       {"ENGLISH", "JAPANESE", "GERMAN", "FRENCH", "SPANISH", "ITALIAN", "POLISH", "RUSSIAN"}, true,
       [] { return int32_t(REXCVAR_GET(user_language)); },
       [](int32_t v) { REXCVAR_SET(user_language, uint32_t(v)); }},
      {"sombras", "SHADOWS", {1, 0}, {"ON (360)", "OFF (FAST)"}, false,
       [] { return int32_t(REXCVAR_GET(fear2_gfx_sombras)); },
       [](int32_t v) { REXCVAR_SET(fear2_gfx_sombras, v != 0); }},
      {"posproceso", "POST-PROCESS", {1, 0}, {"ON (360)", "OFF (FAST)"}, false,
       [] { return int32_t(REXCVAR_GET(fear2_gfx_posproceso)); },
       [](int32_t v) { REXCVAR_SET(fear2_gfx_posproceso, v != 0); }},
      {"calcomanias", "DECALS", {1, 0}, {"ON (360)", "OFF (FAST)"}, false,
       [] { return int32_t(REXCVAR_GET(fear2_gfx_calcomanias)); },
       [](int32_t v) { REXCVAR_SET(fear2_gfx_calcomanias, v != 0); }},
      {"particulas", "PARTICLES", {1, 0}, {"ON (360)", "OFF (FAST)"}, false,
       [] { return int32_t(REXCVAR_GET(fear2_gfx_particulas)); },
       [](int32_t v) { REXCVAR_SET(fear2_gfx_particulas, v != 0); }},
      {"anisotropico", "TEXTURE FILTER", {0, 2, 4, 8, 16},
       {"TRILINEAR (360)", "ANISO 2x", "ANISO 4x", "ANISO 8x", "ANISO 16x"}, true,
       [] { return REXCVAR_GET(nfsmw_nativo_anisotropico); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_anisotropico, v); }},
      {"mipmaps", "MIPMAPS", {1, 0}, {"ON (360)", "OFF"}, true,
       [] { return int32_t(REXCVAR_GET(nfsmw_nativo_mipmaps)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_mipmaps, v != 0); }},
      {"z_temprana", "EARLY Z-TEST", {1, 0}, {"ON (FAST)", "OFF"}, false,
       [] { return int32_t(REXCVAR_GET(nfsmw_nativo_z_temprana)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_z_temprana, v != 0); }},
      {"oclusion", "OCCLUSION QUERY", {1, 0}, {"REAL (GPU)", "FAST (FIXED)"}, false,
       [] { return int32_t(REXCVAR_GET(fear2_oclusion_real)); },
       [](int32_t v) { REXCVAR_SET(fear2_oclusion_real, v != 0); }},
      {"readbacks", "GPU READBACKS", {0, 4096}, {"OFF (FAST)", "ON (360)"}, false,
       [] { return REXCVAR_GET(nfsmw_nativo_leer_resueltas_texels); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_leer_resueltas_texels, v); }},
      {"comp_color", "COLOR COMPRESS", {1, 0}, {"ON (FAST)", "OFF"}, true,
       [] { return int32_t(REXCVAR_GET(nfsmw_dk_compresion_color)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_dk_compresion_color, v != 0); }},
      {"comp_prof", "DEPTH COMPRESS", {1, 0}, {"ON (FAST)", "OFF"}, true,
       [] { return int32_t(REXCVAR_GET(nfsmw_dk_compresion_profundidad)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_dk_compresion_profundidad, v != 0); }},
      {"borrados_dup", "SKIP DUP CLEARS", {1, 0}, {"ON (FAST)", "OFF"}, false,
       [] { return int32_t(REXCVAR_GET(nfsmw_nativo_saltar_borrados_repetidos)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_saltar_borrados_repetidos, v != 0); }},
      {"gamma", "GAMMA RAMP", {1, 0}, {"ON (360)", "OFF"}, false,
       [] { return int32_t(REXCVAR_GET(nfsmw_nativo_rampa_gamma)); },
       [](int32_t v) { REXCVAR_SET(nfsmw_nativo_rampa_gamma, v != 0); }},
      {"contador_fps", "FPS COUNTER", {0, 1}, {"OFF", "ON"}, false,
       [] { return int32_t(REXCVAR_GET(switch_contador_fps)); },
       [](int32_t v) { REXCVAR_SET(switch_contador_fps, v != 0); }},
      {"audio_tramas", "AUDIO BUFFER", {10, 20, 30}, {"53 MS", "107 MS", "160 MS"}, true,
       [] { return REXCVAR_GET(audio_switch_tramas_en_cola); },
       [](int32_t v) { REXCVAR_SET(audio_switch_tramas_en_cola, v); }},
      {"vibracion", "VIBRATION", {0, 25, 50, 75, 100}, {"OFF", "25/100", "50/100", "75/100", "100/100"}, false,
       [] { return int32_t(REXCVAR_GET(input_vibracion_fuerza) * 100.0 + 0.5); },
       [](int32_t v) { REXCVAR_SET(input_vibracion_fuerza, double(v) / 100.0); }},
  }};
  return opciones;
}

// The index of the value closest to v.
size_t Indice(const Opcion& o, int32_t v) {
  size_t mejor = 0;
  for (size_t i = 1; i < o.valores.size(); ++i) {
    if (std::abs(o.valores[i] - v) < std::abs(o.valores[mejor] - v)) mejor = i;
  }
  return mejor;
}

struct Estado {
  std::mutex candado;
  bool abierto = false;
  size_t fila = 0;
  std::array<size_t, kFilas> eleccion{};  // index into each option's values
  std::array<size_t, kFilas> al_abrir{};  // when the menu opened (B puts the live ones back)
  std::string aviso;
  std::array<uint64_t, 8> antes{};  // buttons held at each slot's previous poll
};
Estado& ElEstado() {
  static Estado e;
  return e;
}

std::filesystem::path Fichero() { return rex::filesystem::GetExecutableFolder() / "fear2_opciones.txt"; }

bool Guardar(const Estado& e) {
  FILE* f = std::fopen(Fichero().string().c_str(), "w");
  if (!f) return false;
  bool ok = true;
  for (size_t i = 0; i < kFilas; ++i) {
    ok &= std::fprintf(f, "%s=%d\n", Opciones()[i].clave, int(Opciones()[i].valores[e.eleccion[i]])) > 0;
  }
  return std::fclose(f) == 0 && ok;
}

void Pintar(const Estado& e) {
  std::vector<std::string> lineas;
  lineas.push_back(fmt::format("F.E.A.R. 2 NX V{} - SETTINGS ({}/{})", FEAR2_VERSION, e.fila + 1, kFilas));
  lineas.push_back("");
  bool reiniciar = false;
  for (size_t i = 0; i < kFilas; ++i) {
    reiniciar |= Opciones()[i].al_reiniciar && e.eleccion[i] != e.al_abrir[i];
  }
  const size_t inicio = e.fila >= kVisibles ? e.fila - kVisibles + 1 : 0;
  const size_t fin = std::min(kFilas, inicio + kVisibles);
  for (size_t i = inicio; i < fin; ++i) {
    const Opcion& o = Opciones()[i];
    std::string titulo = o.titulo;
    titulo.resize(16, ' ');
    std::string linea = std::string(e.fila == i ? "> " : "  ") + titulo + "- " + o.nombres[e.eleccion[i]] + " +";
    if (o.al_reiniciar) linea += " (NEXT)";
    lineas.push_back(std::move(linea));
  }
  lineas.push_back("");
  lineas.push_back("UP/DOWN: ROW  LEFT/RIGHT: CHANGE  A: SAVE  B: CANCEL");
  lineas.push_back(!e.aviso.empty() ? e.aviso : reiniciar ? "RESTART GAME AFTER SAVING FOR (NEXT) ROWS" : "");
  rex::ui::FijarSuperposicion(std::move(lineas));
}

bool Filtro(size_t ranura, uint64_t botones) {
  Estado& e = ElEstado();
  std::lock_guard<std::mutex> cerrojo(e.candado);
  const size_t i = ranura < e.antes.size() ? ranura : e.antes.size() - 1;
  const uint64_t nuevos = botones & ~e.antes[i];
  e.antes[i] = botones;
  const auto& opciones = Opciones();
  if (!e.abierto) {
    if ((botones & kCombinacion) != kCombinacion || !(nuevos & kCombinacion)) return false;
    e.abierto = true;
    e.fila = 0;
    for (size_t k = 0; k < kFilas; ++k) e.eleccion[k] = Indice(opciones[k], opciones[k].leer());
    e.al_abrir = e.eleccion;
    e.aviso.clear();
    REXLOG_INFO("fear2: menu de opciones abierto");
    Pintar(e);
    return true;
  }
  if (nuevos & kCerrar) {
    // Cancel: the live rows go back to what they were.
    for (size_t k = 0; k < kFilas; ++k) {
      if (!opciones[k].al_reiniciar && e.eleccion[k] != e.al_abrir[k]) {
        opciones[k].aplicar(opciones[k].valores[e.al_abrir[k]]);
      }
    }
    e.abierto = false;
    rex::ui::FijarSuperposicion({});
    REXLOG_INFO("fear2: menu de opciones cerrado");
    return true;
  }
  if (nuevos & kArriba) {
    e.fila = (e.fila + kFilas - 1) % kFilas;
    e.aviso.clear();
    Pintar(e);
  } else if (nuevos & kAbajo) {
    e.fila = (e.fila + 1) % kFilas;
    e.aviso.clear();
    Pintar(e);
  } else if (nuevos & (kIzquierda | kDerecha)) {
    const Opcion& o = opciones[e.fila];
    size_t& v = e.eleccion[e.fila];
    if ((nuevos & kDerecha) && v + 1 < o.valores.size()) ++v;
    if ((nuevos & kIzquierda) && v > 0) --v;
    if (!o.al_reiniciar) o.aplicar(o.valores[v]);
    e.aviso.clear();
    Pintar(e);
  } else if (nuevos & kAceptar) {
    for (size_t k = 0; k < kFilas; ++k) {
      if (!opciones[k].al_reiniciar) opciones[k].aplicar(opciones[k].valores[e.eleccion[k]]);
    }
    const bool ok = Guardar(e);
    bool reiniciar = false;
    for (size_t k = 0; k < kFilas; ++k) reiniciar |= opciones[k].al_reiniciar && e.eleccion[k] != e.al_abrir[k];
    e.aviso = !ok ? "COULD NOT SAVE (SD CARD?)" : reiniciar ? "SAVED. RESTART THE GAME FOR (NEXT START) ROWS" : "SAVED";
    e.al_abrir = e.eleccion;
    REXLOG_INFO("fear2: opciones guardadas ({})", ok ? "ok" : "FALLO");
    Pintar(e);
  }
  return true;  // the game does not see the controller while the menu is open
}

}  // namespace

void Cargar() {
  FILE* f = std::fopen(Fichero().string().c_str(), "r");
  if (!f) {
    // The vibration of builds before 0.12 (fear2_vibracion.txt, percent).
    if (FILE* v = std::fopen((rex::filesystem::GetExecutableFolder() / "fear2_vibracion.txt").string().c_str(), "r")) {
      unsigned p = 0;
      if (std::fscanf(v, "%u", &p) == 1 && p <= 100) REXCVAR_SET(input_vibracion_fuerza, double(p) / 100.0);
      std::fclose(v);
    }
    return;
  }
  char linea[128];
  std::string leidas;
  while (std::fgets(linea, sizeof(linea), f)) {
    char clave[64];
    int valor = 0;
    if (std::sscanf(linea, "%63[^=]=%d", clave, &valor) != 2) continue;
    for (const Opcion& o : Opciones()) {
      if (std::strcmp(o.clave, clave) != 0) continue;
      const int32_t elegido = o.valores[Indice(o, valor)];
      // The GPU clock only as the cvar here: fear2_app.h asks Horizon for it once the module is about to run.
      if (o.aplicar == &AplicarGpu) {
        REXCVAR_SET(fear2_gpu_portatil_mhz, elegido);
      } else {
        o.aplicar(elegido);
      }
      leidas += fmt::format(" {}={}", o.clave, elegido);
    }
  }
  std::fclose(f);
  REXLOG_INFO("fear2: opciones de fear2_opciones.txt:{}", leidas);
}

void Instalar(rex::Runtime& runtime) {
  (void)runtime;
  rex::input::FijarFiltroMando(&Filtro);
  REXLOG_INFO("fear2: menu de opciones con ZL + ZR + Menos");
}

}  // namespace fear2::menu
