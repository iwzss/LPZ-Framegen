# LPZ 2.0.0-mod5: RCAS in-place do Lossless (no lugar do blur do pacote). SPIR-V + codigo PS5 (RADV navi21 wave32).
# uso: bash build.sh   depois: python3 -I mksharp.py -> ../../lsfg/sharp_k.h
set -e; cd "$(dirname "$0")"; mkdir -p out spv
SH="${LPZ_SHADERS:-$(pwd)/../../shaders}"   # radvc.py, disasm2bin.py
export RADV_PERFTEST=cswave32 RADV_FORCE_FAMILY=navi21 VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/radeon_icd.json
glslangValidator -V --target-env vulkan1.1 -S comp sharp.comp -o spv/sharp.spv > spv/sharp.log 2>&1 || { cat spv/sharp.log; exit 1; }
RADV_DEBUG=shaders MESA_SHADER_CACHE_DISABLE=true python3 $SH/radvc.py spv/sharp.spv 2,2,7,7,3,2 8 "" > out/sharp.txt 2>&1
python3 $SH/disasm2bin.py out/sharp.txt out/sharp.bin > /dev/null
RADVC_CACHE=out/sharp.cache python3 $SH/radvc.py spv/sharp.spv 2,2,7,7,3,2 8 "" > /dev/null 2>&1
printf "%-8s %6s bytes  scratch=%s\n" sharp $(stat -c %s out/sharp.bin) $(grep -c 'scratch_' out/sharp.txt || true)
