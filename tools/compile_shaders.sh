#!/usr/bin/env bash
set -euo pipefail

# Cross-compiles single-source GLSL ES 3.00 shaders in gpu/shaders/ to MSL
# using glslangValidator + spirv-cross (Step 07 CI shader pipeline).

SHADER_DIR="$(cd "$(dirname "$0")/../gpu/shaders" && pwd)"
OUT_DIR="${1:-${SHADER_DIR}/generated_msl}"
mkdir -p "${OUT_DIR}"

if ! command -v glslangValidator >/dev/null 2>&1 || ! command -v spirv-cross >/dev/null 2>&1; then
  echo "glslangValidator or spirv-cross not installed; skipping SPIR-V -> MSL generation."
  exit 0
fi

for glsl in "${SHADER_DIR}"/*.frag "${SHADER_DIR}"/*.vert; do
  [ -e "${glsl}" ] || continue
  base="$(basename "${glsl}")"
  spv="${OUT_DIR}/${base}.spv"
  msl="${OUT_DIR}/${base}.metal"
  glslangValidator -V "${glsl}" -o "${spv}"
  spirv-cross "${spv}" --msl --output "${msl}"
  echo "Generated ${msl}"
done
