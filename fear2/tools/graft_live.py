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


# Input usages for a synthesized vertex shader's fetches, in order: each maps to its own location in the renderer
# (xenos.h UbicacionDeUso) and the translator gives none of them special handling. The renderer reads each fetch's
# format, stride and offset from the live microcode, so which usage a fetch gets only has to be the same on both sides.
SYNTH_USAGES = [(0, 0), (1, 0), (2, 0), (10, 0), (10, 1), (3, 0), (6, 0), (7, 0), (0, 1),
                (5, 4), (5, 5), (5, 6)]


def run_hlsl(container, ds_hlsl, common, work):
    """(translated, error text) for one container."""
    d_in = os.path.join(work, 'in')
    d_out = os.path.join(work, 'out')
    for d in (d_in, d_out):
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            os.remove(os.path.join(d, f))
    name = ('ps_' if (be32(container, 0) & 1) == 0 else 'vs_') + 'sintesis.bin'
    with open(os.path.join(d_in, name), 'wb') as f:
        f.write(container)
    try:
        r = subprocess.run([ds_hlsl, d_in, d_out, common, '--saltos-lineales'], capture_output=True, text=True,
                           timeout=30)
    except subprocess.TimeoutExpired:
        return False, 'timeout'
    ok = r.returncode == 0 and any(f.endswith('.hlsl') for f in os.listdir(d_out))
    return ok, r.stdout + r.stderr


def synth_vertex(code, ds_hlsl, common, work):
    """A vertex shader container for live microcode that no dumped table fits: an empty constant table (registers the
    table does not declare are read from the constant buffer by number), no definitions, one input per vertex fetch
    and one interpolator per export, found by asking the translator what it lacks. Enough for what such shaders are
    (F.E.A.R. 2's 258-word depth pass VS, run 12): the position is right and the exports go where the PS (if any)
    reads them by register. None if the translator does not accept it in 40 rounds."""
    import re
    elements, interps = [], []
    for _ in range(40):
        # An empty constant table as the XDK writes one ("vs_3_0", "2.0.7645"), taken from a real container.
        header_size, ct = 36, bytes.fromhex('000000300000001c00000023fffe03000000000000000000010000000000001c'
                                            '76735f335f3000322e302e373634352e3000abab')
        shader_off = header_size + len(ct)
        arr = [0x290] + [a | (u << 12) | (i << 16) for (a, (u, i)) in elements] + \
              [ui | (u << 4) | (reg << 8) for (reg, (u, ui)) in interps]
        shader = struct.pack('>6I', 0, len(code), 0x10001, 0, 0, (len(interps) << 5) | 1) + \
            struct.pack('>3I', 1, len(elements), 1) + b''.join(struct.pack('>I', x) for x in arr)
        virtual = shader_off + len(shader)
        header = struct.pack('>9I', 0x102A1101, virtual, len(code), 0, header_size, 0, shader_off, 0, 0)
        container = header + ct + shader + code
        ok, text = run_hlsl(container, ds_hlsl, common, work)
        if ok:
            return container
        m = re.search(r'FETCH de vertices sin elemento declarado @(\d+)', text)
        if m and len(elements) < len(SYNTH_USAGES):
            elements.append((int(m.group(1)), SYNTH_USAGES[len(elements)]))
            continue
        m = re.search(r'sin interpolador declarado @r(\d+)', text)
        if m and len(interps) < 16:
            interps.append((int(m.group(1)), (5, len(interps))))  # TEXCOORDn, in export order
            continue
        return None
    return None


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
    grafted = rejected = unmatched = already = synthesized = 0
    existing_code = {c for group in containers.values() for (_, _, c) in group}
    with tempfile.TemporaryDirectory() as work:
        for name, pixel, code in lives:
            if code in existing_code:
                already += 1
                continue
            group = containers.get((pixel, len(code)), [])
            # A vertex shader is synthesized rather than grafted: a borrowed table brings its definitions, literal
            # constants read from offsets into the physical part, i.e. out of this shader's code. Direct3D uploads the
            # real literals with the constants, which the synthesized shader reads by register. Grafted only when
            # synthesis fails.
            if not pixel:
                synth = synth_vertex(code, ds_hlsl, common, work)
                if synth is not None:
                    h = hashlib.blake2b(synth, digest_size=8).hexdigest()
                    with open(os.path.join(dump, 'vs_' + h + '.bin'), 'wb') as f:
                        f.write(synth)
                    existing_code.add(code)
                    synthesized += 1
                    continue
            if not group:
                synth = None if pixel else synth_vertex(code, ds_hlsl, common, work)
                if synth is None:
                    unmatched += 1
                    continue
                h = hashlib.blake2b(synth, digest_size=8).hexdigest()
                with open(os.path.join(dump, 'vs_' + h + '.bin'), 'wb') as f:
                    f.write(synth)
                existing_code.add(code)
                synthesized += 1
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
          f'{rejected} with no table the translator accepts, {synthesized} synthesized (no table of their size), '
          f'{unmatched} with neither')


if __name__ == '__main__':
    main()
