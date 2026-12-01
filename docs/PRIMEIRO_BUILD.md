# Primeiro build: problemas provaveis e como resolver

A parte JUCE deste projeto (interface, processador, CMake) foi escrita sem acesso ao JUCE e **nunca foi compilada com ele**. O que foi testado
contra um stub esta descrito no README. Esta lista antecipa onde um build real tende a reclamar. Se algo falhar, copie a mensagem inteira de erro
(a primeira linha com `error`, com arquivo e linha) e envie para correcao.

## Antes de compilar
| Problema | Solucao |
|---|---|
| `cmake` ou `git` nao encontrados | Instale o CMake 3.22+ e o Git e abra um terminal novo (ou use o workflow do GitHub, que nao precisa de nada local). |
| O download do JUCE falha (rede, proxy) | Baixe o JUCE 8.0.4 em https://github.com/juce-framework/JUCE/releases e rode `cmake -B build -DD70_JUCE_DIR=C:/caminho/JUCE`. |
| `Visual Studio 17 2022` nao existe | Use o gerador da sua versao: `Visual Studio 16 2019`. Ou deixe o CMake escolher: `cmake -B build -A x64`. |
| Falta o compilador C++ | No instalador do Visual Studio, marque "Desenvolvimento para desktop com C++". |

## Erros de compilacao: onde olhar
Os pontos abaixo sao os usos de API do JUCE de que tenho menos certeza. A correcao costuma ser pequena.

| Mensagem tipica | Arquivo | Correcao |
|---|---|---|
| `AudioParameterFloatAttributes` nao existe / `withStringFromValueFunction` | `PluginProcessor.cpp` (`createParameterLayout`) | Use o construtor simples: `AudioParameterFloat (ParameterID{"id",1}, "Nome", range, padrao)` (remova o ultimo argumento). Os knobs passam a mostrar o numero cru. |
| `ThreadPool`: nenhum construtor corresponde | `PluginProcessor.cpp` (construtor, `loader (1)`) | Troque por `loader (juce::ThreadPoolOptions{}.withNumberOfThreads (1))` (JUCE 8) ou use um `std::thread` no `loadLibraryAsync`. |
| `FontOptions` / `Font` | `D70Look.h` | Ja ha um desvio por `JUCE_MAJOR_VERSION`. Se ainda falhar, use `juce::Font (altura)` em `monoFont` e `sansFont`. |
| `MidiKeyboardComponent` incompleto | `PluginEditor.h` | Confirme `#include <juce_audio_utils/juce_audio_utils.h>` e que o CMake liga `juce::juce_audio_utils` (ja liga). |
| `setSkewForCentre` / `NormalisableRange` | `PluginProcessor.cpp` | Remova `setSkewForCentre (1.0f)`: os knobs ATTACK/DECAY/RELEASE/TIME ficam lineares. |
| Aviso `C4819` ou caracteres estranhos | qualquer | O CMake ja passa `/utf-8`; os fontes sao ASCII. |
| `BinaryData.h` nao encontrado | `D70Library.cpp` | O alvo `D70Data` (juce_add_binary_data) precisa estar em `target_link_libraries` (ja esta). Reconfigure do zero: apague a pasta `build`. |

## O plugin compilou, e agora?
| Sintoma | Causa provavel | O que fazer |
|---|---|---|
| Nao aparece na DAW | Pasta errada ou cache da DAW | Rode `install_plugin.bat` como administrador e peca um novo scan de plugins. |
| Abre, mas o LCD diz "No library" | Samples nao encontrados | Clique em LOAD LIBRARY e escolha a pasta `d70_extract` (com `d70_map.json`), ou rode `install_library.bat`. |
| Sem som | Canal MIDI ou biblioteca | Use o teclado da tela (KBD CH = 1). Confira o status sob o LCD. Parte 1 escuta o canal 1; rhythm o canal 10. |
| Som uma oitava fora | Key shift de fabrica | Normal em alguns patches (veja o README). Use OCTAVE. |
| Standalone sem audio | Dispositivo de audio | No Standalone, abra as opcoes (menu/icone de engrenagem) e escolha a saida de audio. |
| Travamento ao carregar | ~80 MB de samples, carga em segundo plano | Aguarde alguns segundos; se travar de verdade, anote o passo e envie. |

## Como enviar um relato util
1. Mensagem de erro completa (compilacao) ou o que voce fez e o que aconteceu (execucao).
2. Qual performance e quais knobs estavam em uso.
3. DAW e versao (ou "Standalone").
