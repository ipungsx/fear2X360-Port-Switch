#!/usr/bin/env python3
# fear2-nx - joins live shader microcode to the constant tables the memory scan found, for the shader library.
#
#   graft_live.py <shaders_dump folder> <ds_hlsl> <shader_common.h>
#
# Why: the memory scan (fear2_shader_scan.cpp) finds many shader containers whose header and constant tables are
# intact but whose microcode was already overwritten (the game frees its file buffer once a shader is created). The
# GPU still loads the real code, and the NRO writes what it cannot identify to shaders_dump/live_{vs,ps}_<hash>.bin
# ("LIVE", word count, words big-endian; fear2_shaders.cpp EscribirViva). Here each live microcode is put after the
# virtual part of every container of the same stage and microcode size; the translator (ds_hlsl) is the judge: it
# rejects a vertex shader whose fetches have no declared element at their address or whose exports have no declared
# interpolator. Among the grafts it accepts, the one whose element count equals the code's vertex fetches is taken,
# then the one whose own (stale) microcode shares the most words with the live code. The grafted container is written
# as {vs,ps}_<xxh3-like hash>.bin beside the others, so tools/shaders.sh builds it into the library unchanged.
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
from collections import defaultdict


def be32(b, o):
    return struct.unpack_from('>I', b, o)[0]


def vertex_fetches(code):
    """Vertex fetch instructions in the microcode (3 words each): opcode 0 and the must-be-one bit 19 of word 0.
    Approximate: the instruction stream is not walked from the control flow, so ALU words can look like fetches;
    used only to rank grafts."""
    n = 0
    for i in range(0, len(code) - 11, 12):
        w0 = be32(code, i)
        if (w0 & 0x1F) == 0 and (w0 >> 19) & 1:
            n += 1
    return n


def translates(container, ds_hlsl, common, work):
    d_in = os.path.join(work, 'in')
    d_out = os.path.join(work, 'out')
    for d in (d_in, d_out):
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            os.remove(os.path.join(d, f))
    name = ('ps_' if (be32(container, 0) & 1) == 0 else 'vs_') + 'injerto.bin'
    with open(os.path.join(d_in, name), 'wb') as f:
        f.write(container)
    try:
        r = subprocess.run([ds_hlsl, d_in, d_out, common, '--saltos-lineales'], capture_output=True, text=True,
                           timeout=30)
    except subprocess.TimeoutExpired:
        return False
    return r.returncode == 0 and any(f.endswith('.hlsl') for f in os.listdir(d_out))


def main():
    if len(sys.argv) != 4:
        sys.exit('graft_live.py <shaders_dump folder> <ds_hlsl> <shader_common.h>')
    dump, ds_hlsl, common = sys.argv[1:]
    containers = defaultdict(list)  # (pixel, physical size) -> [(name, bytes)]
    lives = []
    for name in sorted(os.listdir(dump)):
        path = os.path.join(dump, name)
        data = open(path, 'rb').read()
        if name.startswith('live_') and data[:4] == b'LIVE':
            n = be32(data, 4)
            if len(data) == 8 + 4 * n:
                lives.append((name, name.startswith('live_ps'), data[8:]))
        elif name.endswith('.bin') and len(data) >= 36 and (be32(data, 0) & 0xFFFFFFFE) == 0x102A1100:
            virtual, physical = be32(data, 4), be32(data, 8)
            if virtual + physical <= len(data):
                containers[((be32(data, 0) & 1) == 0, physical)].append((name, data[:virtual], data[virtual:virtual + physical]))
    grafted = rejected = unmatched = already = 0
    existing_code = {c for group in containers.values() for (_, _, c) in group}
    with tempfile.TemporaryDirectory() as work:
        for name, pixel, code in lives:
            if code in existing_code:
                already += 1
                continue
            group = containers.get((pixel, len(code)), [])
            if not group:
                unmatched += 1
                continue
            fetches = 0 if pixel else vertex_fetches(code)
            best = None
            seen_virtual = set()
            for cname, virtual, stale in group:
                if virtual in seen_virtual:
                    continue
                seen_virtual.add(virtual)
                candidate = virtual + code
                if not translates(candidate, ds_hlsl, common, work):
                    continue
                elements = 0
                if not pixel:
                    # The vertex element count from the stale microcode's fetches (same layout as the real one).
                    elements = vertex_fetches(stale)
                shared = sum(stale[i:i + 4] == code[i:i + 4] for i in range(0, len(code), 4))
                score = (elements == fetches, shared)
                if best is None or score > best[0]:
                    best = (score, candidate, cname)
            if best is None:
                rejected += 1
                continue
            out = best[1]
            h = hashlib.blake2b(out, digest_size=8).hexdigest()
            with open(os.path.join(dump, ('ps_' if pixel else 'vs_') + h + '.bin'), 'wb') as f:
                f.write(out)
            existing_code.add(code)
            grafted += 1
    print(f'graft_live: {len(lives)} live microcodes: {grafted} grafted, {already} already in a container, '
          f'{rejected} with no table the translator accepts, {unmatched} with no table of their size')


if __name__ == '__main__':
    main()
