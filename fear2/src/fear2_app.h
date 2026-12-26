// fear2-nx - F.E.A.R. 2: Project Origin (Xbox 360) on the Nintendo Switch. Adapted from ds3-nx's ds3_app.h (GPL-3.0).
//
// Where the game is, next to the NRO (sdmc:/switch/fear2-nx/ on the console):
//   game/     the game folder as it is on the disc: default.xex, default.archcfg, autoexec.cfg, Layer01.Arch01,
//             Layer02.Arch01, LayerA.Arch01, LayerL.Arch01, Game/ (videos), LowViolence/ (game:, and game_data_root)
// tools/stage_sd.py checks that layout and copies your folder there.
//
// default.xex is the game itself (Loki_Xenon_F.exe, image 0x82000000): one executable, no launcher, no disc swap. The
// archives are named in default.archcfg as d:\... paths, which the VFS answers from game:.

#pragma once

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/system.h>
#include <rex/ui/overlay/achievement_notification.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

#include "fear2_cpu.h"
#include "fear2_gpu.h"
#include "fear2_menu.h"
#include "fear2_resolution.h"
#include "fear2_shader_scan.h"
#include "fear2_shaders.h"

#if defined(__SWITCH__)
// The SDK's debug shortcuts (ZL + ZR held). On while the port is brought up; fear2.toml can turn them off.
REXCVAR_DECLARE(bool, switch_atajos_depuracion);
REXCVAR_DEFINE_BOOL(fear2_atajos_depuracion, true, "FEAR2",
                    "Debug shortcuts with ZL+ZR (capture, frame dump, draw-skipping modes, stack sampler with R). "
                    "false = only the FPS counter");
#include <rex/ui/switch_apm.h>
#endif

// Handheld GPU clock through Horizon's own performance profiles (no overclock); 0 = leave the stock 307.2 MHz.
REXCVAR_DEFINE_INT32(fear2_gpu_portatil_mhz, 460, "FEAR2",
                     "Handheld GPU through Horizon's performance profiles: 460 or 384 MHz; 0 = untouched (307.2 MHz)")
    .range(0, 460);

REXCVAR_DEFINE_STRING(fear2_game, "", "FEAR2", "Game folder. Empty: game/ beside the executable.");

class Fear2App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Fear2App>(new Fear2App(ctx, "fear2", PPCImageConfig));
  }

 protected:
  // No Xenos emulation: fear2_gpu.cpp reads the game's command ring and draws with the deko3d renderer.
  void OnPreSetup(rex::RuntimeConfig& config) override {
    if (!config.graphics) config.graphics = fear2::gpu::CreateGraphicsSystem();
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
    if (!paths.game_data_root.empty()) return;
    if (const std::string flag = REXCVAR_GET(fear2_game); !flag.empty()) {
      paths.game_data_root = flag;
      return;
    }
    const auto folder = rex::filesystem::GetExecutableFolder();
    if (folder.empty()) return;
    paths.game_data_root = folder / "game";
  }

  void OnPostInitLogging() override {
    DefaultFlag("input_vibracion", "true");
    DefaultFlag("input_vibracion_fuerza", "0.5");
    // 20 game audio frames queued before audout (107 ms) instead of 10: in the first level the CPU is near its limit
    // and the game's audio thread was late 150-450 times per 10 s ("solicitudes sin datos"): choppy sound (run 10).
    DefaultFlag("audio_switch_tramas_en_cola", "20");
    // 64 MB geometry cache (covers static + manual vertex buffers across frames), earlier partial submits (80 draws
    // -> less GPU idle gap between works), and no unused GPU->CPU readbacks. Keep geometria_confianza at default 1:
    // F.E.A.R. 2 double-buffers dynamic post-process/HUD vertex buffers across even/odd frames, so trust=2 can pin a
    // stale buffer on one frame parity until evicted.
    DefaultFlag("nfsmw_dk_geometria_mb", "64");
    DefaultFlag("nfsmw_dk_envio_parcial", "80");
    DefaultFlag("nfsmw_nativo_leer_resueltas_texels", "0");
    fear2::menu::Cargar();  // the settings menu's choices (fear2_opciones.txt) over the defaults
#if defined(__SWITCH__)
    REXCVAR_SET(switch_atajos_depuracion, REXCVAR_GET(fear2_atajos_depuracion));
#endif
    fear2::cpu::InformarSistema();
  }

  void OnLoadXexImage(std::string& xex_image) override {
    std::error_code ec;
    for (const char* name : {"default.xex", "default.archcfg", "Layer01.Arch01", "Layer02.Arch01", "LayerA.Arch01",
                             "LayerL.Arch01"}) {
      if (!std::filesystem::is_regular_file(game_data_root() / name, ec)) {
        Fail(fmt::format("F.E.A.R. 2: {} is missing from {}. Copy your game folder there (INSTALL.md).", name,
                         game_data_root().string()));
      }
    }
    REXLOG_INFO("fear2: game at {}; loading {}", game_data_root().string(), xex_image);
  }

  void OnPreLaunchModule() override {
    fear2::cpu::Configurar();
    fear2::menu::Instalar(*runtime());
    // No create hooks yet: the containers are collected from guest memory (fear2_shader_scan.cpp).
    fear2::shader_scan::Start(fear2::shaders::Global().cargada());
#if defined(__SWITCH__)
    const uint32_t cpu_mhz = fear2::resolucion::CpuMhz();
    if (const int32_t mhz = REXCVAR_GET(fear2_gpu_portatil_mhz); mhz > 0 && cpu_mhz <= 1020) {
      RexSwitchApmPedirGpuMhz(mhz);
      RexSwitchApmAplicar();
    } else if (mhz > 0) {
      REXLOG_INFO("fear2: CPU at {} MHz (overclocked): the handheld GPU profile is not requested", cpu_mhz);
    }
#endif
  }

  // No achievement toast: its ImGui dialog moves presentation to the UI thread (ds3-nx run 17: black screen).
  std::unique_ptr<rex::ui::AchievementNotificationDialog> CreateAchievementNotificationDialog() override {
    REXLOG_INFO("fear2: achievement toast off (it would move presentation to the UI thread)");
    return nullptr;
  }

 private:
  static void DefaultFlag(const char* name, const char* value) {
    if (!rex::cvar::GetFlagInfo(name) || rex::cvar::GetFlagSource(name) != rex::cvar::Source::kDefault) return;
    rex::cvar::SetFlagByName(name, value);
  }

  [[noreturn]] static void Fail(const std::string& msg) {
    REXLOG_ERROR("{}", msg);
    rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, msg);
    rex::FlushLogging();
    std::_Exit(1);
  }
};
