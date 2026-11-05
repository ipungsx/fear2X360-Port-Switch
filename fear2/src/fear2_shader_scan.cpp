// fear2-nx - finds the game's shader containers in guest memory, for the shader library.
//
// Why: ds3-nx collects shaders by hooking the XDK's D3DDevice_Create{Vertex,Pixel}Shader, whose addresses it found by
// matching Dead Space 2's PDB-named code. F.E.A.R. 2 has no such reference yet, so run 1 dumped nothing and every draw
// was skipped ("VS not identified": a black screen with the game running and its sound playing). Jupiter EX loads its
// shader libraries (Game\ShaderLibraries\ inside the archives) into memory and creates the shaders from there, so the
// containers sit in guest memory, whole, as XenosRecomp reads them: flags 0x102A1100 (pixel) or 0x102A1101 (vertex: bit 0 set, as XenosRecomp reads it),
// virtualSize, physicalSize, then the constant table, definitions and microcode.
//
// While shaders are still being collected (fear2_shader_scan, on by default: run 6 had the menu's shaders only, and
// in the first level every wall and character was skipped, leaving its fire on black) a thread walks the committed, readable regions of
// the guest heaps a few seconds after start and then periodically, and writes every container it has not written yet
// to shaders_dump/{vs,ps}_<xxh3>.bin, the same names and hash the create hooks use, so tools/shaders.sh builds the
// library from them unchanged. Read-only: it never touches the game's state.

#include "fear2_shader_scan.h"

#include "fear2_shaders.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <xxhash.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <span>
#include <thread>
#include <unordered_set>

REXCVAR_DEFINE_BOOL(fear2_shader_scan, false, "FEAR2",  // off since 0.13: a scan takes 8-9 s of a core every 15 s
                    "Scan guest memory for shader containers even when the shader library is loaded (it always "
                    "scans without one), writing the ones the library lacks to shaders_dump/. On while the library "
                    "is incomplete: run 6 found gameplay shaders the first, menu-time scan never saw.");
REXCVAR_DEFINE_INT32(fear2_shader_scan_rounds, 120, "FEAR2",
                     "How many times the memory scan runs (every 15 s after the first, at 8 s): 120 is half an hour.")
    .range(0, 1000);

namespace fear2::shader_scan {
namespace {

std::atomic<bool> g_started{false};
std::unordered_set<uint64_t> g_seen;
std::filesystem::path g_dir;
uint32_t g_written = 0;

inline uint32_t Be32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}

// A container header at p, with `room` bytes readable from p. Returns its total size, or 0.
uint32_t ContainerSize(const uint8_t* p, size_t room) {
  if (room < 36) return 0;
  const uint32_t flags = Be32(p);
  if ((flags & 0xFFFFFFFEu) != 0x102A1100u) return 0;
  const uint32_t virtual_size = Be32(p + 4);
  const uint32_t physical_size = Be32(p + 8);
  const uint32_t constants = Be32(p + 16);
  const uint32_t definitions = Be32(p + 20);
  const uint32_t shader = Be32(p + 24);
  if (virtual_size < 36 || virtual_size > (1u << 20) || physical_size < 8 || physical_size > (1u << 20)) return 0;
  if ((physical_size & 3) || (virtual_size & 3)) return 0;
  if (shader < 36 || shader >= virtual_size || constants >= virtual_size || definitions >= virtual_size) return 0;
  const uint64_t size = uint64_t(virtual_size) + physical_size;
  return size <= room ? uint32_t(size) : 0;
}

void Write(const uint8_t* data, uint32_t size, bool pixel) {
  const uint64_t hash = XXH3_64bits(data, size);
  if (!g_seen.insert(hash).second) return;
  // Already in the library: nothing to collect.
  if (fear2::shaders::Global().PorContenedor(std::span<const uint8_t>(data, size))) return;
  char name[64];
  std::snprintf(name, sizeof(name), "%s_%016llx.bin", pixel ? "ps" : "vs", static_cast<unsigned long long>(hash));
  const auto path = g_dir / name;
  std::error_code ec;
  if (std::filesystem::exists(path, ec)) return;
  if (FILE* f = std::fopen(path.string().c_str(), "wb")) {
    std::fwrite(data, 1, size, f);
    std::fclose(f);
    ++g_written;
  }
}

// One pass over [low, high): every committed, readable region of every heap.
void ScanRange(rex::memory::Memory* memory, uint32_t low, uint64_t high, uint32_t& regions, uint64_t& bytes,
               uint32_t& found) {
  uint64_t address = low;
  while (address < high) {
    auto* heap = memory->LookupHeap(uint32_t(address));
    if (!heap) {
      address = (address + 0x10000) & ~uint64_t(0xFFFF);
      continue;
    }
    rex::memory::HeapAllocationInfo info{};
    const uint32_t page = heap->page_size();
    if (!heap->QueryRegionInfo(uint32_t(address), &info) || !info.region_size) {
      address = (address + page) & ~uint64_t(page - 1);
      continue;
    }
    const uint64_t end = uint64_t(info.base_address) + info.region_size;
    if ((info.state & rex::memory::kMemoryAllocationCommit) && (info.protect & rex::memory::kMemoryProtectRead)) {
      const uint8_t* host = memory->TranslateVirtual(info.base_address);
      const size_t length = info.region_size;
      ++regions;
      bytes += length;
      for (size_t i = 0; i + 36 <= length; i += 4) {
        // Quick reject on the first byte pair (0x10 0x2A) before the full check.
        if (host[i] != 0x10 || host[i + 1] != 0x2A) continue;
        const uint32_t size = ContainerSize(host + i, length - i);
        if (!size) continue;
        ++found;
        // Bit 0 clear is a pixel shader (XenosRecomp: isPixelShader = (flags & 1) == 0). Build 3 had it backwards.
        Write(host + i, size, (host[i + 3] & 1) == 0);
      }
    }
    address = end > address ? end : address + page;
  }
}

void Thread(bool library_loaded) {
  auto* memory = rex::system::kernel_memory();
  if (!memory) return;
  g_dir = rex::filesystem::GetExecutableFolder() / "shaders_dump";
  std::error_code ec;
  std::filesystem::create_directories(g_dir, ec);
  const int32_t rounds = REXCVAR_GET(fear2_shader_scan_rounds);
  std::this_thread::sleep_for(std::chrono::seconds(8));
  for (int32_t round = 1; round <= rounds; ++round) {
    const auto start = std::chrono::steady_clock::now();
    uint32_t regions = 0, found = 0;
    uint64_t bytes = 0;
    const uint32_t before = g_written;
    // Virtual heaps (0x00000000-0x7FFFFFFF), the executable's image (0x80000000-0x9FFFFFFF) and one view of physical
    // memory (0xA0000000-0xBFFFFFFF; 0xC0000000 and 0xE0000000 are the same pages again).
    ScanRange(memory, 0x00000000u, 0xC0000000ull, regions, bytes, found);
    const auto ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    REXLOG_INFO("[shaders] memory scan {}/{}: {} regions, {} MB in {} ms; {} containers seen, {} new written "
                "(shaders_dump/: {} in total){}",
                round, rounds, regions, bytes >> 20, ms, found, g_written - before, g_written,
                library_loaded ? " (library loaded: fear2_shader_scan)" : "");
    std::this_thread::sleep_for(std::chrono::seconds(15));
  }
}

}  // namespace

void Start(bool library_loaded) {
  if (library_loaded && !REXCVAR_GET(fear2_shader_scan)) return;
  if (g_started.exchange(true)) return;
  // Never detached: libnx has no pthread_detach (build 2 ended in std::terminate, "Function not implemented"). The
  // thread object is kept for the life of the process instead; the app leaves with _Exit, which never joins it.
  static std::thread* scanner = new std::thread(Thread, library_loaded);
  (void)scanner;
}

}  // namespace fear2::shader_scan
