/* Copyright (C) 2026 LPZ — SPDX-License-Identifier: GPL-3.0-or-later */
/* (mod5.8) Nitidez (RCAS) no XRS puro (XRS Sync, 4K, pipe EXB): dois passes in-place com o mesmo
 * kernel RCAS do Lossless (sharp_k.h) e o kernel com a trava do portao do XRS (sharp_xrs_k.h):
 *  - real (-2): mode 4, entra na lista "so jogo" antes dos overlays (a lista que o XRS anexa ao
 *    quadro real no ex_order); o fallback vg_sync_rsv copia o real ja nitido para o -3;
 *  - gerado (-4): mode 10, na lista do meio, logo depois do rg_sol (ultimo escritor do gerado)
 *    e antes dos overlays; o kernel testa ui.w[408]/ui.w[407] como o vg_sync_mbl/lens (portao
 *    fechado = nao escreve).
 * So EXB (XRS puro); combo/EXL e EXI nao sao tocados. O kernel e o push de 8 B (escala, raio)
 * usam SHARP_MARK/SHARP_RAD_MARK: o lp_build_stream (solo, g_sh_off[14/15]) e o lp_build_mid
 * (g_sh_mid[k]) gravam os offsets e o Sharpness/Blur radius valem ao vivo. */
#pragma once
#include "../lsfg/sharp_k.h"
#include "../lsfg/sharp_xrs_k.h"
#define SX_CODE_OFF 0x1e0000u                 /* livre entre o bloco XC4 (fim 0x1d6900) e as imagens (0x200000) */
#define SX_REAL_OFF (SX_CODE_OFF)             /* kernel sem trava (quadro real) */
#define SX_MID_OFF  (SX_CODE_OFF + 0x400u)    /* kernel com a trava do portao (quadro gerado) */
static char g_sx_why[160];
static int sx_fail(const char *w) { g_sx_ok = 0; g_sx_kr = g_sx_km = -1; g_sx_up = 0; snprintf(g_sx_why, sizeof g_sx_why, "%s", w); return 0; }
static int sx_build(void) {
  g_sx_ok = 0; g_sx_kr = g_sx_km = -1; g_sx_up = 0;
  if (g_ex_src != &EX) return sx_fail("so em 4K (saida menor: XRS sem nitidez)");
  if (!g_ic_ok || !g_bc_ok || !g_lt_ok || !g_fn_ok) return sx_fail("pipe do XRS (icones/bancada/Lite/leve2) nao montado");
  if (EXB.npasses + 2 > 256 || EXB.nkernels + 2 > sizeof g_bck / sizeof *g_bck || EXB.nkernels + 1 > 255) return sx_fail("sem espaco no pipe do XRS");
  if (SX_REAL_OFF + sizeof SHARP_CODE > EXB.off_images || SX_MID_OFF + sizeof SHARP_XRS_CODE > EXB.off_images ||
      SX_CODE_OFF < XC4_OFF + XC4_LEN || EXB.off_tables + 2ULL * LP_NVAR * (EXB.npasses + 2) * EXB.table_sz > XC4_OFF) return sx_fail("bloco de codigo sem espaco");
  int imid = -1, ireal = -1;
  for (uint32_t i = 0; i < EXB.npasses; i++) { const struct lp_pass *p = &EXB.passes[i];
    if (p->mode == 10 && p->k == 56 && p->nbind == 8 && p->type[6] == 'I' && p->ref[6] == -4) imid = (int)i;   /* rg_sol */
    if (ireal < 0 && p->mode == 4 && p->type[0] == 'I' && p->ref[0] == -2) ireal = (int)i; }
  if (imid < 0 || ireal < 0 || ireal <= imid) { snprintf(g_sx_why, sizeof g_sx_why, "ancoras nao achadas (rg_sol %d, overlay real %d)", imid, ireal); g_sx_ok = 0; return 0; }
  const int kr = (int)EXB.nkernels, km = kr + 1;
  g_bck[kr] = SHARP_KERNEL; g_bck[kr].off = SX_REAL_OFF;
  g_bck[km] = SHARP_XRS_KERNEL; g_bck[km].off = SX_MID_OFF;
  struct lp_pass pr; memset(&pr, 0, sizeof pr); pr.k = (uint8_t)kr; pr.mode = 4; pr.nbind = 6; pr.gx = (uint16_t)((g_out_w + 7) / 8); pr.gy = (uint16_t)((g_out_h + 7) / 8);
  memcpy(pr.type, "TTBBIT", 6); static const int16_t RR[6] = {-20, -21, -11, -11, -2, -21}; memcpy(pr.ref, RR, sizeof RR);
  pr.push[0] = SHARP_MARK; pr.push[1] = SHARP_RAD_MARK;
  struct lp_pass pm = pr; pm.k = (uint8_t)km; pm.mode = 10; pm.ref[4] = -4;
  struct lp_pass np[256]; uint32_t n = 0;
  for (uint32_t i = 0; i < EXB.npasses; i++) {
    if ((int)i == ireal) np[n++] = pr;
    np[n++] = EXB.passes[i];
    if ((int)i == imid) np[n++] = pm; }
  if (n > 256) return sx_fail("passes demais");
  memcpy(g_bcp, np, n * sizeof np[0]); EXB.passes = g_bcp; EXB.npasses = n; EXB.nkernels = (uint32_t)(km + 1);
  g_sx_kr = kr; g_sx_km = km; g_sx_ok = 1;
  snprintf(g_sx_why, sizeof g_sx_why, "ok: real k%d (passe %d), gerado k%d (passe %d), %u passes; codigo em %#x e %#x", kr, ireal + 1, km, imid + 1, n, SX_REAL_OFF, SX_MID_OFF);
  return 1;
}
static int sx_upload(pid_t pid, FILE *f) {
  if (!g_sx_ok) return 1;
  static unsigned char c[sizeof SHARP_CODE], rb[sizeof SHARP_CODE];
  uint32_t hi = (uint32_t)(g_va >> 32);
  memcpy(c, SHARP_CODE, sizeof SHARP_CODE);
  for (unsigned j = 0; j < SHARP_NHIPATCH; j++) { uint32_t *w = (uint32_t *)c + SHARP_HIPATCH[j]; *w = (*w & 0xffff0000u) | (hi & 0xffffu); }
  if (upload(pid, g_va + SX_REAL_OFF, c, sizeof SHARP_CODE, f, "nitidez XRS real") != 0 || kernel_proc_copyout(pid, g_va + SX_REAL_OFF, rb, sizeof SHARP_CODE) || memcmp(rb, c, sizeof SHARP_CODE)) { fprintf(f, "nitidez no XRS: kernel real falhou\n"); return 1; }
  static unsigned char c2[sizeof SHARP_XRS_CODE], rb2[sizeof SHARP_XRS_CODE];
  memcpy(c2, SHARP_XRS_CODE, sizeof SHARP_XRS_CODE);
  for (unsigned j = 0; j < SHARP_XRS_NHIPATCH; j++) { uint32_t *w = (uint32_t *)c2 + SHARP_XRS_HIPATCH[j]; *w = (*w & 0xffff0000u) | (hi & 0xffffu); }
  if (upload(pid, g_va + SX_MID_OFF, c2, sizeof SHARP_XRS_CODE, f, "nitidez XRS gerado") != 0 || kernel_proc_copyout(pid, g_va + SX_MID_OFF, rb2, sizeof SHARP_XRS_CODE) || memcmp(rb2, c2, sizeof SHARP_XRS_CODE)) { fprintf(f, "nitidez no XRS: kernel gerado falhou\n"); return 1; }
  return 0;
}
