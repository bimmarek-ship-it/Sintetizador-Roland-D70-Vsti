#!/bin/sh
# Gera demos em WAV com o motor completo (sem JUCE). Uso:  D70_LIB=/caminho/d70_extract sh tests/build_demos.sh <pasta_saida>
# As variantes usam os mesmos parametros dos knobs do painel (time, decay, attack, release, cutoff em oitavas, reso).
set -e
cd "$(dirname "$0")"; SRC=../Source; OUT=${1:-demos}; mkdir -p "$OUT" /tmp/d70gen
sed -e 's|#include "PluginEditor.h"||' -e 's|return new D70Editor (\*this);|return nullptr;|' $SRC/PluginProcessor.cpp > /tmp/d70gen/processor_nogui.cpp
g++ -std=c++17 -O2 -w -I stub -I $SRC -DD70_DATA_PATH="\"$PWD/../Data/d70_syx_decoded.json\"" render_demo.cpp $SRC/D70Library.cpp /tmp/d70gen/processor_nogui.cpp -o /tmp/d70_demo
/tmp/d70_demo "$OUT" "" piano,rhodes,organ,pad,strings,brass,lead,bass,drums,layered
/tmp/d70_demo "$OUT" "_variante_decay_x2" piano,rhodes,organ "decay=2"
/tmp/d70_demo "$OUT" "_variante_decay_x4" piano,rhodes,organ "decay=4"
/tmp/d70_demo "$OUT" "_variante_release_x2" strings,pad,lead "release=2"
/tmp/d70_demo "$OUT" "_variante_mais_escuro" lead,strings "cutoff=-1"
/tmp/d70_demo "$OUT" "_variante_mais_brilhante" lead,strings "cutoff=1"
