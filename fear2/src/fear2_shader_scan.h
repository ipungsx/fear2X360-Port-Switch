// fear2-nx - shader containers found in guest memory, written to shaders_dump/ (fear2_shader_scan.cpp).

#pragma once

namespace fear2::shader_scan {

// Starts the background scan (once). Without a shader library it always runs; with one, only with fear2_shader_scan.
void Start(bool library_loaded);

}  // namespace fear2::shader_scan
