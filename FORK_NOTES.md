# Fork local — notas (mod5.4 → mod6.2)

Fork local de `Lilpez/LPZ-Framegen` (tag `v2.0`), branch `local`. Notas completas
por versão (com testes, hashes e passo a passo do console) ficam fora do repo em
`~/sysadmin/ps5-backups/lpz-mod5.N/FORK_NOTES.md`; aqui vai o resumo do que mudou.

## mod5.4 — nitidez RCAS no Lossless/MihawkGen, blur radius, draw distance 20%, guarda do tela_hdr

Commit `d84aeef`. RCAS (shader `source/xrs/sharp/sharp.comp`) no lugar do blur do
pacote Lossless (passes `-3/-2`), níveis 0..7, blur radius 1..5 px, LOD até 20%,
guarda do `/data/lpz/tela_hdr`.

## mod5.5 — frame gen Off aceita 60 FPS de outro patch + nitidez com frame gen Off

Commit `214d19f`.

- `source/mihawk/blob.c` (`mh_flip`): `int dup = 1;` → `int dup = s->fg_on;`.
  Com `fg_on == 0` não há mais o `setflip` extra do quadro real (2 flips por
  quadro a 60 FPS enchia a fila e o limitador segurava o jogo em ~30). Com
  `fg_on == 1` nada muda.
- `source/mihawk/lsfg_build.h` (`lp_build_stream`): a lista "só jogo" (mode 4,
  usada com `fg_on == 0`) passa a incluir o passe RCAS do quadro real
  (`p->mode == 2 && p->push[0] == SHARP_MARK && p->ref[4] == -2`); offsets
  `g_sh_off[14/15]` (`solo`). Listas normais (fg On) inalteradas.
- Blob recompilado com os 5 defines do repo (`-DLPZ_LATENCY_TEST
  -DLPZ_LATENCY_DIAG -DFOUR_BUF -DLPZ_NO_ROLLBACK_HOLD -DLPZ_TS_PRE`):
  6379 → 6395 B (limite 6400). `blob_off.h`: `BLOB_PAD_OFF 0xaf0`,
  `BLOB_RATE_OFF 0x18a0`. **Não regerar o blob com `source/mihawk/build.sh`**
  (sai sem os defines).
- Testado no console: 60 FPS com frame gen Off funcionou (LEE `60 FPS=1`).

## mod5.6 — `corte_topo` com limites no tune + sobrevive ao reset do tune.txt (debug do tearing do XRS Sync)

Commit `62294d9`.

Contexto: no XRS + frame gen On, o tearing é o "meio" do XRS Sync terminar
depois do vsync. O portão decide com margem `custo pós-portão + 0,7 ms` **com
teto de 2,5 ms**; no log do console o custo pós-portão era ~5,5–5,7 ms
(`depois do portao max 5.73 ms, margem 2.50 ms (teto 2,5)`,
`xrs sync: 35 de 486 meios terminaram depois do vsync (7.2%)`). O tune
`corte_topo` (RC21f, default 0) sobe a margem até 7 ms para o portão pular o
meio em vez de atrasar, mas revertia com >2% de pulos (constante no código) e a
linha do tune não sobrevivia ao reset do `tune.txt` em cada abertura do jogo.

- `source/mihawk/main.c` `corte_topo()`: três chaves novas do tune (vivas):
  `ct_pct` (% de pulos em 10 s antes de voltar para 2,5 ms; default 2; 100 =
  nunca volta), `ct_teto` (teto da margem em ms; default 7; 2,5..30),
  `ct_volta` (s; default 30).
- `source/mihawk/main.c` `main()`: antes de regravar o `tune.txt`
  (`LPZ_TUNE_TXT`), lê o arquivo antigo e mantém as linhas `corte_topo`,
  `ct_pct`, `ct_teto`, `ct_volta`.
- Log a cada 10 s: `t=… corte_topo=1: em 10 s, meios X, tardios Y%, pulos Z%`
  (`tardios` = meios que terminaram depois do vsync = tearing; `pulos` = meios
  pulados = quadro real repetido / judder).
- Teste no console (XRS + frame gen On, tune `corte_topo 1` + `ct_pct 100`):
  **tearing diminuiu mas não acabou**; ajustes no `tune.txt` (`ct_pct`,
  `ct_teto`, `ct_volta`) ainda em teste. Para voltar ao comportamento do
  mod5.5: `corte_topo 0` (ou `ct_pct 2`) — tudo ao vivo, sem reiniciar.

## mod5.7 — frame gen Off mantém 30 FPS, salvo 60 FPS do Leonida EE

Commit `e01208e`.

- `source/mihawk/main.c` (`ov_update`): o piso de 32,5 ms (`min_ticks`) agora
  também fica armado com frame gen Off; a condição virou
  `s->fg_on ? gen_frames avançando : PASSO_AT != PASSO_MED`. Lê o timer do
  jogo em `0x400000+0xabab4a0` (`PASSO_AT`, `passo.h`): se estiver em
  `0x39aec33e` (`PASSO_MED`, 1/3000 s que o `60 FPS=1` do Leonida EE escreve
  junto com a remoção do cap), o piso fica em 0 e o LPZ aceita o 60 FPS; senão
  o piso segura o jogo em 30 FPS. Com frame gen On nada muda (o piso continua
  segurando o jogo em 30 e a geração dá os 60).
- O aviso "60 FPS game patch is on" ficou restrito a `s.fg_on` (com frame gen
  Off o LPZ segura 30 de propósito e não deve mandar desligar o patch).
- Blob intocado (6395 B; `BLOB_PAD_OFF 0xaf0`, `BLOB_RATE_OFF 0x18a0`). Motivo:
  a condição dentro do `blob.c` custaria +48 B (6395 → 6443, limite 6400).
- Testado no console: LEE `60 FPS=0` + frame gen Off → 30 FPS; LEE `60 FPS=1`
  + frame gen Off → 60 FPS com o timer 1/3000 do LEE.

## mod6.2 — XRS puro sem XRS Sync (gerador na lista normal)

Commit `9270a03`.

- `source/mihawk/lsfg_build.h`: `lp_xns()` passa a ser sempre verdadeiro para o
  `EXB` (XRS puro). `lp_build_stream` (não-solo) inclui os passes `mode 10` do
  XRS filtrados por `lp_xrs10_in` (fora: `vg_sync_gate`, overlays/menu `mode 10`,
  fluxo `EX_SK`, e no `lite` o mesmo `lt_keep` do meio) e os passes `mode 4`
  (quadro real, nitidez e UI). Os passes `mode 10` usam as tabelas normais
  (`g_ex4 = 0`: `-3` e `-4` apontam para o 3º buffer); o sharp do quadro gerado
  grava em `g_sh_off[0..5]` e o do real em `g_sh_off[8..13]` (e `14/15` no
  `solo`), então `lp_sharp_apply` continua valendo ao vivo. `lp_mid_in` e a
  lista do meio ficam sem uso no XRS.
- `source/mihawk/main.c`: `ex_mode(10)` = 0 (sem `ex_order`, sem 4º buffer);
  `sync_tick` não publica `dbl_words` no XRS e força `w407 = 4` + `w408 = 1`;
  `lsfg_upload` grava `w407/w408` antes do `pipe_publish`; o estado `veil`
  fica 0 no XRS (o `g_veil` local segue cuidando do indicador de carga), então
  o blob gera durante a tela de carga e o `vg_ext` roda a varredura da cópia
  dos vetores — sem isso o véu esperava 96 s e a geração começava com vetores
  com lixo, travando o jogo. Sem mudança no blob (continua 6395 B).
- Testado no console: tearing abaixo de 30 sumiu, geração continua como no
  Lossless Scaling com XRS Sync desligado; `extrapolacao: desligada`. Build
  final `2.0.0-mod6.3` (`sha256 d22927cbbd90e8acf47d41805e9ea51bb94cd091aec50e52b28a49ea12c51a25`)
  embute o caminho como padrão (sem marker de teste);
  `/data/lpz/xrs_sem_sync` deixou de ser lido.

## mod5.8 — nitidez RCAS no XRS puro (quadro real e gerado)

Commit `6ee380b`.

- `source/xrs/sharp/sharp_xrs.comp` (+ `build_xrs.sh`, `mksharp_xrs.py`,
  `source/lsfg/sharp_xrs_k.h`): cópia do `sharp.comp` com a trava do portão do
  XRS Sync (`if (ui.w[408] == 0u || ui.w[407] != 4u) return;`) para o passe do
  quadro gerado. Kernel 1024 B, mesmo layout/rsrc do RCAS do Lossless.
- `source/mihawk/sharp_xrs.h` (`sx_build`/`sx_upload`): no pipe `EXB` (XRS puro,
  4K) adiciona dois kernels (o RCAS sem trava e o com trava, em `0x1e0000` e
  `0x1e0400`) e dois passes `TTBBIT` com `SHARP_MARK`/`SHARP_RAD_MARK`:
  - real: `mode 4`, `ref[4] = -2`, inserido antes do primeiro overlay real (a
    lista “só jogo” que o XRS anexa ao quadro real no `ex_order`; o fallback
    `vg_sync_rsv` copia o real já nítido para `-3`);
  - gerado: `mode 10`, `ref[4] = -4`, inserido depois do `rg_sol` e antes dos
    overlays; o kernel testa o portão e não escreve quando o meio é pulado.
- `lsfg_build.h`: filtros de `lp_mid_in`/`lp_build_stream` pulam os passes
  quando o bloco não foi carregado; `dep_need` recebe `0x10` (só o binding 4
  escreve); `lp_sharp_apply` ao vivo usa `g_sh_off[14/15]` (real, listas só
  jogo) e `g_sh_mid[k]` (gerado), sem UI nova. `lite.h`: os kernels novos ficam
  nas listas com o XRS Lite e são pulados no log de nomes. `icons.h`: `g_bck`
  ganha 2 slots. `main.c`: `sx_build()` após cada `fn_build()`, `sx_upload()`
  antes de montar as listas no `lsfg_upload`; se o upload falha, XRS roda sem
  nitidez.
- Só `EXB`/XRS puro; combo `EXL` (Lossless/MihawkGen no XRS Sync) e `EXI` não
  foram tocados. O `sx_upload` confere leitura dos dois blocos; log:
  `nitidez no XRS (RCAS, 4K, XRS puro): ok: real k113 ..., gerado k114 ...` e
  `nitidez no XRS (RCAS): ok: ...`.
- Testado no console pelo usuário: nitidez funcionando no XRS.

## Build / instalação (PS5 192.168.100.111, fw 13.60)

`build_host.sh` em `~/sysadmin/ps5-backups/lpz-mod5.N/build/` (SDK em
`~/.hermes/cache/scratch/lpz-diag/sdk`). Slot `local/lpz_framegen_mod5_1`, com
`lpz_framegen.mod5.1..5.5.elf.bak` ao lado; `meta.json` atualizado por versão.

| versão | `lpz_framegen.elf` (sha256) | commit |
|---|---|---|
| mod5.4 | `7bb6b7bb4d5e43d257831d1c857cf3db9f198db2a2ba0f27ac48b731ed82e3ee` | `d84aeef` |
| mod5.5 | `ca9dba46f6c637bd6d4bc668411d4431e9a6035913458b5b0e4b3395012d5557` | `214d19f` |
| mod5.6 | `0eb298841b14ae904a5d8d1eb0dfa73b0d095a8c1e2814778909664794e0bd29` | `62294d9` |
| mod5.7 | `ce23c5d2aca2c4d96820e51338b6726875e479ae72a040baac26c3ca289a152b` | `e01208e` |
| mod5.8 | `a48d0e75cccbd23595082e9cbe9988249b191e2ef75359dafb51c27ebf3267bb` | `6ee380b` |
