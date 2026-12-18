#!/usr/bin/env bash
# Monta o núcleo privado (client/src/yt, submódulo revive360/tube360-core) a partir de um clone local enquanto o remoto não está
# acessível, ou a partir do remoto quando a conta tem acesso. A URL commitada em .gitmodules não é alterada: o desvio fica no
# .git/config deste clone.
#   tools/init-core.sh                                   # remoto (precisa de acesso ao repositório privado)
#   tools/init-core.sh ~/Documentos/VS/tube360-core      # clone local
set -euo pipefail
cd "$(cd -- "$(dirname -- "$0")/.." && pwd)"
if [[ $# -gt 0 ]]; then
    git config submodule.client/src/yt.url "$(cd "$1" && pwd)"
fi
git -c protocol.file.allow=always submodule update --init client/src/yt
git submodule status client/src/yt
