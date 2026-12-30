# LPZ 2.0.0-mod5.8: RCAS do XRS (XRS Sync) - SPIR-V + codigo PS5 (RADV navi21 wave32).
# uso: bash build_xrs.sh   depois: python3 -I mksharp_xrs.py -> ../../lsfg/sharp_xrs_k.h
set -e; cd "$(dirname "$0")"; mkdir -p out spv
SH="${LPZ_SHADERS:-$(pwd)/../../shaders}"   # radvc.py, disasm2bin.py
export RADV_PERFTEST=cswave32 RADV_FORCE_FAMILY=navi21 VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/radeon_icd.json
glslangValidator -V --target-env vulkan1.1 -S comp sharp_xrs.comp -o spv/sharp_xrs.spv > spv/sharp_xrs.log 2>&1 || { cat spv/sharp_xrs.log; exit 1; }
RADV_DEBUG=shaders MESA_SHADER_CACHE_DISABLE=true python3 $SH/radvc.py spv/sharp_xrs.spv 2,2,7,7,3,2 8 "" > out/sharp_xrs.txt 2>&1
python3 $SH/disasm2bin.py out/sharp_xrs.txt out/sharp_xrs.bin > /dev/null
RADVC_CACHE=out/sharp_xrs.cache python3 $SH/radvc.py spv/sharp_xrs.spv 2,2,7,7,3,2 8 "" > /dev/null 2>&1
printf "%-8s %6s bytes  scratch=%s\n" sharp_xrs $(stat -c %s out/sharp_xrs.bin) $(grep -c 'scratch_' out/sharp_xrs.txt || true)
