/* Copyright (C) 2026 LPZ — SPDX-License-Identifier: GPL-3.0-or-later */
/* (mod5) Nitidez no Lossless ("blur do pacote -> RCAS in-place"): os dois passes do blur do pacote (vg_blur, k=32;
 * "TTBBIT" em -3 e -2) trocam de kernel em memoria pelo RCAS in-place de lsfg/sharp_k.h (mesmo offset de codigo,
 * rsrc/npush/8x8; mesmo layout de tabela). O push[0]/push[1] dos passes viram SHARP_MARK (escala) e SHARP_RAD_MARK
 * (mod5.2: raio em px): lp_build_stream/lp_build_mid escrevem os valores atuais no lugar e anotam onde o push saiu
 * (g_sh_off/g_sh_mid) para o ajuste ao vivo em lp_sharp_apply. Vale no Lossless + Guard (LG50) e no Lossless no tempo do XRS Sync (sy_build_lsl usa os passes
 * do LG50). Nao muda passes, tabelas, imagens nem listas; se o pacote nao tiver os passes/kernel esperados, nao mexe. */
#pragma once
#include "../lsfg/sharp_k.h"
static int g_sh_ok; static char g_sh_why[96];
static int sh_graft(void) {
  struct lp_pipe *L = &LG50;
  g_sh_ok = 0;
  if (!L->npasses) { snprintf(g_sh_why, sizeof g_sh_why, "sem pacote"); return 0; }
  int pi[4], npi = 0, k = -1;
  for (uint32_t i = 0; i < L->npasses; i++) { const struct lp_pass *p = &L->passes[i];
    if (p->mode != 2 || p->nbind != 6 || memcmp(p->type, "TTBBIT", 6) || (p->ref[4] != -3 && p->ref[4] != -2)) continue;
    if (npi >= 4) { snprintf(g_sh_why, sizeof g_sh_why, "passes do blur demais"); return 0; }
    if (k < 0) k = p->k; else if (p->k != k) { snprintf(g_sh_why, sizeof g_sh_why, "blur em kernels diferentes"); return 0; }
    pi[npi++] = (int)i; }
  if (!npi) { snprintf(g_sh_why, sizeof g_sh_why, "passes do blur nao achados"); return 0; }
  const struct lp_kernel *ko = &L->kernels[k];
  if (ko->npush != 2 || ko->lx != 8 || ko->ly != 8 || ko->scratch || ko->psbc) { snprintf(g_sh_why, sizeof g_sh_why, "blur kernel mudou (npush/lx/ly)"); return 0; }
  uint32_t koff = ko->off, kend = L->code_len;
  for (uint32_t j = 0; j < L->nkernels; j++) if (L->kernels[j].off > koff && L->kernels[j].off < kend) kend = L->kernels[j].off;
  if (koff + sizeof SHARP_CODE > kend) { snprintf(g_sh_why, sizeof g_sh_why, "sem espaco no kernel (%u < %u)", (unsigned)(kend - koff), (unsigned)sizeof SHARP_CODE); return 0; }
  struct lp_kernel *K = malloc(L->nkernels * sizeof *K); struct lp_pass *P = malloc(L->npasses * sizeof *P);
  unsigned char *C = calloc(1, L->code_len); uint32_t *H = malloc((L->nhipatch + SHARP_NHIPATCH + 1) * 4);
  if (!K || !P || !C || !H) { free(K); free(P); free(C); free(H); snprintf(g_sh_why, sizeof g_sh_why, "sem memoria"); return 0; }
  memcpy(K, L->kernels, L->nkernels * sizeof *K); memcpy(P, L->passes, L->npasses * sizeof *P); memcpy(C, L->code, L->code_len);
  K[k] = SHARP_KERNEL; K[k].off = koff;
  memset(C + koff, 0, kend - koff); memcpy(C + koff, SHARP_CODE, sizeof SHARP_CODE);
  uint32_t nh = 0;
  for (uint32_t j = 0; j < L->nhipatch; j++) { uint32_t q = L->hipatch[j] * 4; if (q >= koff && q < kend) continue; H[nh++] = L->hipatch[j]; }
  for (int j = 0; j < SHARP_NHIPATCH; j++) H[nh++] = koff / 4 + SHARP_HIPATCH[j];
  for (int j = 0; j < npi; j++) { P[pi[j]].push[0] = SHARP_MARK; P[pi[j]].push[1] = SHARP_RAD_MARK; }
  /* os arrays antigos ficam alocados: o combo/lsv podem apontar para eles */
  L->kernels = K; L->passes = P; L->code = C; L->hipatch = H; L->nhipatch = nh;
  g_sh_ok = 1; snprintf(g_sh_why, sizeof g_sh_why, "ok: kernel 0x%x..0x%x (k%u, %u bytes), %d passes (-3/-2), hipatch %u", koff, kend, (unsigned)k, (unsigned)sizeof SHARP_CODE, npi, nh);
  return 1;
}
