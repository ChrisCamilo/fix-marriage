#!/usr/bin/env bash
# monta_jm.sh -- reconstroi o JM (decodificador de referencia do H.264) do zero.
#
# Baixa a fonte oficial (vcgit.hhi.fraunhofer.de/jvet/JM) no commit fixo
# 8b34eee (master de 2026-04-13, JM 19.1 + opcao de traco no CMake; e o que
# foi usado em 2026-09 e gravou os tracos de data/f11), aplica o
# tools/jm_mbinfo.patch, compila SO o ldecod em dois builds e guarda no destino
# SO o necessario:
#
#   ldecod.exe        RelWithDebInfo, sem traco: JM_MBINFO=<arquivo> por MB
#   ldecod_traco.exe  Release, ENABLE_TRACING=ON (TRACE=1): o trace_dec.txt
#   decoder.cfg       o cfg/decoder.cfg do JM
#   PROCEDENCIA.txt   commit, patch, ajustes e SHA-256 de cada arquivo
#
# A fonte e os builds ficam numa pasta de trabalho temporaria, apagada no fim.
# Tres ajustes so de compilacao, nenhum muda a decodificacao:
#   - sem warnings-as-errors (o gcc 16 acusa avisos no codigo do JM);
#   - o typedef intptr_t do win32.h so para MSVC (no MinGW ele conflita);
#   - -lws2_32: o JM usa ntohl/ntohs (so conversao de ordem de bytes).
# Os executaveis dependem so de DLLs do Windows (CRT e KERNEL32, WS2_32).
#
#   bash tools/monta_jm.sh [destino=~/tools/jm]
#
# Baixar a fonte passa pelo usuario (AGENTS.md). Destino fora do %TEMP%: o
# scratchpad ja apagou um JM. Os scripts acham o destino pelo tools/anchor/jm.py
# (variavel JM_DIR, padrao ~/tools/jm). Controle depois de montar: o GOP 0
# (0-12) decodifica sem erro e o traco das POCs de data/f11 bate MB a MB
# (docs/BIBLIOTECAS.md).
set -euo pipefail
export PATH=/c/msys64/ucrt64/bin:$PATH
REPO="$(cd "$(dirname "$0")/.." && pwd)"
DEST="${1:-$HOME/tools/jm}"
COMMIT=8b34eee1576952dc2a04cd2fdb52febfde4030b2
URL=https://vcgit.hhi.fraunhofer.de/jvet/JM.git
W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT

git -C "$W" init -q src
# por SHA quando o servidor aceita; senao o master inteiro, e o checkout do SHA
git -C "$W/src" fetch -q --depth 1 "$URL" "$COMMIT" 2>/dev/null || git -C "$W/src" fetch -q "$URL" master
git -C "$W/src" checkout -q "$COMMIT"
cd "$W/src"
test "$(git rev-parse HEAD:source/app/ldecod/image.c)" = 404e268c8e0dabc7cca507fa506fd16a46c14f80
git apply "$REPO/tools/jm_mbinfo.patch"
sed -i 's/bb_enable_warnings( gcc warnings-as-errors -Wno-sign-compare)/bb_enable_warnings( gcc -Wno-sign-compare)/' CMakeLists.txt
sed -i 's/^#if (_MSC_VER < 1400)$/#if defined(_MSC_VER) \&\& (_MSC_VER < 1400)/' source/lib/lcommon/win32.h
test "$(git diff --name-only | sort | tr '\n' ' ')" = "CMakeLists.txt source/app/ldecod/image.c source/lib/lcommon/win32.h "

for cfg in "rapido RelWithDebInfo OFF" "traco Release ON"; do
  set -- $cfg
  cmake -S . -B "../b_$1" -G Ninja -DCMAKE_BUILD_TYPE=$2 -DENABLE_TRACING=$3 \
        -DCMAKE_C_STANDARD_LIBRARIES="-lws2_32" > "../cmake_$1.log"
  cmake --build "../b_$1" --target ldecod > "../build_$1.log"
done

B=bin/ninja/gcc-mingw-16.1/x86_64
mkdir -p "$DEST"
cp "$B/relwithdebinfo/ldecod.exe" "$DEST/ldecod.exe"
cp "$B/release/ldecod.exe" "$DEST/ldecod_traco.exe"
cp cfg/decoder.cfg "$DEST/decoder.cfg"
{
  echo "JM montado por tools/monta_jm.sh em $(date +%Y-%m-%d)"
  echo "fonte: $URL @ $COMMIT"
  echo "patch: tools/jm_mbinfo.patch $(sha256sum "$REPO/tools/jm_mbinfo.patch" | cut -d' ' -f1)"
  echo "ajustes de compilacao: sem -Werror; intptr_t so para MSVC; -lws2_32"
  echo "gcc: $(gcc --version | head -1)"
  echo
  (cd "$DEST" && sha256sum ldecod.exe ldecod_traco.exe decoder.cfg)
} > "$DEST/PROCEDENCIA.txt"
ls -la "$DEST"
