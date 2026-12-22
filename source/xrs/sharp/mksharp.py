"""LPZ 2.0.0-mod5: lsfg/sharp_k.h - o kernel RCAS in-place do Lossless (build.sh primeiro). Mesmo caminho do xrs/meio/mkmeio.py.
usage: python3 -I mksharp.py"""
import os, re, struct
H = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(H, 'out')
DST = os.path.join(H, '..', '..', 'lsfg', 'sharp_k.h')
KS = [('sharp', 2, 8, 8)]   # nome, push (dwords), grupo local x, y
assert os.path.exists(os.path.join(OUT, 'sharp.bin')), 'rode build.sh'
def kinfo(sid):
    d = open(os.path.join(OUT, sid + '.cache'), 'rb').read(); txt = open(os.path.join(OUT, sid + '.txt')).read()
    assert 'Shader disassembly is not supported' not in txt
    code = open(os.path.join(OUT, sid + '.bin'), 'rb').read(); i = d.find(code[:32]); assert i > 0
    # RSRC1/RSRC2: Mesa antiga guarda em i-1320+0xcc; a 26.3 (este host) em 0x80. Acha o par pelo padrao.
    cand = [o for o in range(0, len(d) - 8, 4) if (struct.unpack_from('<I', d, o)[0] & 0x0fffff80) == 0x002c0000
            and 1 <= (struct.unpack_from('<I', d, o + 4)[0] >> 1) & 31 <= 16 and not (struct.unpack_from('<I', d, o + 4)[0] & 1)]
    assert len(cand) == 1, (sid, cand)
    r1, r2 = struct.unpack_from('<II', d, cand[0])
    dis = txt.split('disasm:', 1)[1]
    assert 'scratch_load' not in dis and 'scratch_store' not in dis, sid
    assert 'uses_wide_subgroup_intrinsics: true' not in txt and ('exec_lo' in dis or sid == 'sharp') and not re.search(r'_b64 exec|exec, |saveexec_b64', dis), (sid, 'wave64')
    lds = ((r2 >> 15) & 0x1ff) * 512; assert lds <= 32768, (sid, 'LDS', lds)
    assert ((r1 >> 29) & 1) and (r2 >> 1) & 31 <= 7, (sid, 'rsrc', hex(r1), hex(r2))
    # deslocamentos de VA (s_movk_i32 sN, 0x8000) = lista de hipatch do bloco
    idx = 0; hits = []; lastw = 0
    for line in dis.split('s_endpgm')[0].splitlines():
        mm = re.search(r';\s*([0-9a-f]{8}(?:\s+[0-9a-f]{8})*)\s*$', line)
        if not mm: continue
        lastw = len(mm.group(1).split())
        if re.search(r's_movk_i32 s\d+, 0x8000(?![0-9a-fx])', line):
            assert (int(mm.group(1).split()[0], 16) & 0xff80ffff) == 0xb0008000; hits.append(idx)
        idx += len(mm.group(1).split())
        if 's_endpgm' in line: break
    return code, r1, r2, hits

code = b''; rows = []; hip = []
for n, np_, lx, ly in KS:
    c, r1, r2, hits = kinfo(n)
    assert lx * ly <= 256, (n, 'threads')
    off = len(code); hip += [off // 4 + j for j in hits]
    code += c + b'\0' * (-len(c) % 256)
    rows.append('  {%#x, %#x, %#x, %d, %d, 1, %d, 0, 0}, /* %s (%d bytes) */' % (off, r1, r2, lx, ly, np_, n, len(c)))
s = ['/* Copyright (C) 2026 LPZ - SPDX-License-Identifier: GPL-3.0-or-later */',
     '/* (mod5) RCAS in-place do Lossless: xrs/sharp (build.sh + mksharp.py). Gerado - nao editar.',
     ' * Substitui o kernel do blur do pacote (LG50) em memoria; off = deslocamento dentro de SHARP_CODE. */',
     '#pragma once', '#include "lsfg_types.h"',
     'static const struct lp_kernel SHARP_KERNEL = ' + rows[0].split(', /*')[0].strip() + ';',
     'static const uint32_t SHARP_HIPATCH[%d] = {%s};' % (max(len(hip), 1), ','.join(map(str, hip)) or '0'),
     '#define SHARP_NHIPATCH %d' % len(hip),
     'static const unsigned char SHARP_CODE[%d] = {%s};' % (len(code), ','.join(map(str, code)))]
open(DST, 'w', newline='\n').write('\n'.join(s) + '\n')
print(os.path.basename(DST), len(code), 'bytes,', len(hip), 'hipatch')
for r in rows: print(r)
c, r1, r2, hits = kinfo('sharp'); print('sharp vgpr %d sgpr %d lds %d hits %d' % (((r1 & 63) + 1) * 8, (((r1 >> 6) & 15) + 1) * 8, ((r2 >> 15) & 0x1ff) * 512, len(hits)))
