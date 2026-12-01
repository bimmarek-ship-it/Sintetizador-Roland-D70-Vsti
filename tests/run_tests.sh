#!/bin/sh
# Testes sem JUCE: usam um stub minimo (tests/stub). Precisa de g++ (Linux, macOS, WSL ou MSYS2).
#   sh tests/run_tests.sh                                  -> testes do nucleo de DSP
#   D70_LIB=/caminho/d70_extract sh tests/run_tests.sh      -> tambem roda o teste de integracao com a biblioteca real
set -e
cd "$(dirname "$0")"
SRC=../Source
fail=0
for t in voice_test rhythm_test ctrl_test dlm_test fx_test; do
    g++ -std=c++17 -O2 -Wall -Wextra -I stub -I $SRC $t.cpp -o /tmp/d70_$t
    echo "== $t"
    /tmp/d70_$t || fail=1
done
if [ -n "$D70_LIB" ]; then
    mkdir -p /tmp/d70gen
    # o processador sem o editor (a interface nao e testada aqui)
    sed -e 's|#include "PluginEditor.h"||' -e 's|return new D70Editor (\*this);|return nullptr;|' $SRC/PluginProcessor.cpp > /tmp/d70gen/processor_nogui.cpp
    g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -I stub -I $SRC -DD70_DATA_PATH="\"$PWD/../Data/d70_syx_decoded.json\"" \
        integration_test.cpp $SRC/D70Library.cpp /tmp/d70gen/processor_nogui.cpp -o /tmp/d70_integration
    echo "== integration_test"
    /tmp/d70_integration || fail=1
else
    echo "(D70_LIB nao definido: teste de integracao pulado)"
fi
[ $fail -eq 0 ] && echo "TODOS OS TESTES PASSARAM" || { echo "HOUVE FALHAS"; exit 1; }
