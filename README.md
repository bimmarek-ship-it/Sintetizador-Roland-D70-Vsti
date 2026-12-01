# D-70 Clone — sintetizador VST3 / Standalone (Windows)

Clone do Roland D-70 (síntese Super LA): 64 performances de fábrica, 128 patches, 128 tones, rhythm part,
chorus e reverb. Os parâmetros foram decodificados do dump SysEx de fábrica e os sons vêm dos samples de ROM
extraídos dos seus arquivos SF2. Feito com JUCE 8 (C++17).

![painel](docs/panel_preview.png)
*Pré-visualização desenhada com as mesmas coordenadas do código (não é uma captura de tela do JUCE).*

## Status honesto
- **A parte JUCE (interface, processador, CMake) ainda não foi compilada**: foi escrita sem acesso ao JUCE.
  Espere pequenos ajustes no primeiro build; se algo falhar, envie a mensagem de erro para correção.
- O que **foi** testado (veja `tests/`): o motor de voz, os efeitos e a lógica do plugin inteiro rodando de forma headless
  contra um stub do JUCE, com a biblioteca real (489 WAVs + dados do dump). Isso cobre afinação ponta a ponta,
  roteamento por canal MIDI, rhythm e mute, controladores, efeitos, estresse e desempenho. Não cobre a API real do JUCE
  nem a interface gráfica.
- **Ninguém ouviu o resultado ainda.** Tempos de envelope, cutoff e efeitos são aproximações (ver "Calibração").

Se o build falhar, veja `docs/PRIMEIRO_BUILD.md` (erros prováveis e correções).

## 1. Obter o plugin compilado
**A) Sem instalar nada (recomendado):** crie um repositório no GitHub, envie esta pasta (`git push`), abra a aba
*Actions → Build Windows → Run workflow*. Ao terminar, baixe o artefato `D70Clone-Windows` (contém o VST3 e o Standalone).

**B) No seu PC:** instale Visual Studio 2022 (carga "Desenvolvimento para desktop com C++"), CMake 3.22+ e Git, e dê duplo
clique em `build_windows.bat`. Se você já tem o JUCE baixado: `cmake -B build -DD70_JUCE_DIR=C:/caminho/JUCE`. Saída em `build\D70Clone_artefacts\Release\`. Depois, como administrador, `install_plugin.bat`
copia o VST3 para `C:\Program Files\Common Files\VST3`.

## 2. Instalar os samples
O plugin **não embute os samples** (os parâmetros de tones/patches sim). Use a pasta `d70_extract`
(com `d70_map.json` e a pasta `wavs`):
- `install_library.bat "C:\caminho\d70_extract"` copia para `%APPDATA%\D70Clone\library` (carrega sozinho), ou
- clique em **LOAD LIBRARY** no painel e escolha a pasta (o caminho fica salvo no projeto da DAW).
- A pasta com waves e o map.jason encontra-se neste link https://www.mediafire.com/file/bqfje1a61zx9353/d70_extract.rar/file
  
## 3. Como usar
Lista das performances, partes e canais: `docs/PERFORMANCES.md`.

- **Standalone** (`D-70 Clone.exe`): toca com o teclado da tela, mouse ou um teclado MIDI (menu de áudio/MIDI do app).
- **VST3:** carregue como instrumento e envie MIDI.
- **Canais MIDI (como no hardware):** parte 1 = canal 1, parte 2 = canal 2, ... parte 5 = canal 5; **rhythm = canal 10**.
  Canal sem parte toca a parte do teclado. Use uma trilha por canal para tocar as partes de uma performance.
- **Painel:** LCD (clique ou use a roda do mouse para trocar a performance; PREV/NEXT/PERFORMANCES também),
  MASTER, REVERB e CHORUS (nível de retorno), TUNE, **TIME** (escala todos os tempos de envelope), CUTOFF, RESO, ATTACK,
  **DECAY** (só os decays) e RELEASE (somam-se aos tones),
  **OCTAVE** (−2 a +2; transpõe as partes melodicas, não o rhythm), medidor, rodas de pitch e modulação,
  teclado de 5 oitavas com seletor de canal (KBD CH) e PANIC.
- **Controladores MIDI:** pitch bend (faixa e destino por parte), mod wheel (CC1), aftertouch de canal, CC4 e CC11 (pedais C1/EXP),
  CC7 (volume), CC64 (sustain), CC120/121/123, Program Change (= performance N+1).
- **Sobre a oitava:** os patches de fábrica trazem key shift de ±12 em várias seções (por exemplo, `GrandPf Sw` toca uma oitava
  abaixo). O plugin segue o dump à risca. Se algum som parecer uma oitava fora do que você espera, use **OCTAVE**.

## Calibração
Nível de saída: `kOutputGain` (ganho interno) e um limitador suave (`softLimit`, transparente até 0,8) em `D70Calibration.h`.
O manual do D-70 dá os parâmetros mas **não as curvas**. Tudo que é aproximação está em `Source/D70Calibration.h`:
tempos de envelope, cutoff (Hz), profundidade do LFO e dos controladores, tabelas de key follow, curvas de velocity,
tempo de portamento e os mapas dos efeitos (RT60 de cada sala, tempo/profundidade do chorus). Ajuste de ouvido contra um D-70.
Para os tempos, use direto os knobs **TIME** e **DECAY** do painel (o piano, por exemplo, tem um piso de nível que vem do loop do próprio sample, então DECAY muda o começo da nota mais que o sustain longo).

## O que o motor faz
Performances com 5 partes + rhythm; patches com 4 seções, key mode (layer, split, zone), velocity switch e mix, sensibilidade de
velocity do patch, modo solo (retoma a nota anterior ao soltar) e portamento (normal/auto); por tone: tempo de envelope por velocity e por velocity de soltura, pitch com envelope, filtro TVF (LPF/BPF/HPF/bypass) com envelope de 5 estágios, TVA com
envelope de 5 estágios, LFO (5 formas, delay, rise, offset), DLM (aproximação: loop de uma seção da onda, modos A/B);
rhythm com 76 teclas (source key, TVF/TVA, pan, mute, no sustain); chorus (5 tipos) e reverb/delay (8 tipos, com gate real) com roteamento
por seção; 64 vozes com interpolação cúbica (Hermite, ~60 dB de relação sinal/erro contra ~43 dB da linear nas notas transpostas); as 64
performances aparecem como programas na lista de presets da DAW; Standalone e VST3.

## Não implementado / simplificado
Funções dos pedais de chave (switches) e destino do hold (os valores são iguais em todas as performances de fábrica),
analog feel (usado em 3 de 320 partes), DLM exato (o manual não detalha os modos A/B), rhythm shift (todas as performances de
fábrica usam 0; a direção é suposição), edição de parâmetros pela interface (ela toca e ajusta o timbre, mas não edita
tones/patches). As curvas de velocity-para-tempo, os tempos e o cutoff são aproximações
(`Source/D70Calibration.h`). Tentei calibrar os tempos de envelope com os envelopes do `D70_Tones.sf2`, mas eles são
quantizados e aproximados por ouvido (correlação fraca com os parâmetros do dump), então não servem de referência.

## Demos de audio (sem compilar o JUCE)
`D70_LIB=/caminho/d70_extract sh tests/build_demos.sh pasta_saida` renderiza frases musicais (piano, rhodes, organ, pad, strings no canal 3,
brass no canal 5, lead solo, baixo, bateria no canal 10 e uma performance completa) tocando o plugin inteiro de forma headless, mais
variantes obtidas pelos mesmos parametros dos knobs (DECAY x2 e x4, RELEASE x2, CUTOFF -1 e +1 oitava). Serve para ouvir o resultado e decidir
os valores padrao de `D70Calibration.h` (`D70_TIME_SCALE` e `D70_CUTOFF_BIAS` tambem podem ser definidos na compilacao).

## Testes
`sh tests/run_tests.sh` (precisa de g++) roda os testes do núcleo. Com `D70_LIB=/caminho/d70_extract` roda também o teste de
integração com a biblioteca real. Veja os comentários no topo de cada arquivo em `tests/`.

## Estrutura
`Source/` código (`D70Voice.h` voz, `D70Effects.h` efeitos, `D70Calibration.h` curvas, `D70Library.*` dados, `PluginProcessor.*`,
`PluginEditor.*` e `D70Look.h` interface) · `Data/d70_syx_decoded.json` tones, patches, performances e rhythm decodificados
(embutido no plugin; se existir um arquivo com o mesmo nome na pasta da biblioteca, ele tem prioridade) · `tests/` · scripts `.bat`
· `.github/workflows/` build no GitHub.

*Os samples e dados de fábrica são da Roland; use apenas para fins pessoais. O plugin não distribui os samples.*
