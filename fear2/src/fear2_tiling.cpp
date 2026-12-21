// fear2-nx - single-tile 1x rendering mode hook for sub_8210C578 (FillPresentParameters).
// F.E.A.R. 2 defaults to FSAA = 2 (D3DMULTISAMPLE_2_SAMPLES), which exceeds Xbox 360's 10 MB EDRAM at 1280x720
// (1440 tiles > 1024) and forces 2-tile predicated tiling (sub_82109D80 / sub_8210CB58). Because deko3d already
// renders multisampled draws at 1x, forcing FSAAOverride = 0 (D3DMULTISAMPLE_NONE) yields 720 EDRAM tiles (<= 1024),
// switching the engine natively to 1-tile 1280x720 rendering and cutting main-scene draws, clears, and resolves in
// half with identical visual output.

#include "fear2_pch.h"

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>

REXCVAR_DEFINE_BOOL(fear2_single_tile, true, "FEAR2",
                    "Force single-tile 1x rendering (FSAAOverride = 0) at 1280x720 instead of 2-tile 2xMSAA tiling.");

namespace {
constexpr uint32_t kFsaaOverrideFloatAddr = 0x829D624C + 4;
constexpr uint32_t kFsaaOverrideIntAddr = 0x829D624C + 20;
}  // namespace

REX_EXTERN(__imp__fear2_FillPresentParameters);
REX_EXTERN(fear2_FillPresentParameters) {
  if (REXCVAR_GET(fear2_single_tile)) {
    rex::memory::store_and_swap<uint32_t>(REX_RAW_ADDR(kFsaaOverrideFloatAddr), 0);
    rex::memory::store_and_swap<int32_t>(REX_RAW_ADDR(kFsaaOverrideIntAddr), 0);
    REXLOG_INFO("fear2: single-tile 1x mode active (FSAAOverride=0 -> 1280x720, 1 tile)");
  }
  __imp__fear2_FillPresentParameters(ctx, base);
}
