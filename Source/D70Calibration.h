#pragma once
#include <algorithm>
#include <cmath>

// Tudo que NAO esta no manual do D-70 (curvas de tempo, cutoff, profundidades, tabelas de key follow...)
// fica aqui, num lugar so, para ser ajustado de ouvido. Os valores sao APROXIMACOES.
// Pontos neutros usados vem dos padroes observados no dump de fabrica (ex.: pitch key follow 12 = +100%).
namespace d70::cal
{
// Valores padrao ajustaveis na compilacao (ex.: -DD70_TIME_SCALE=2.0), usados para gerar demos alternativas.
#ifndef D70_TIME_SCALE
#define D70_TIME_SCALE 1.0
#endif
#ifndef D70_CUTOFF_BIAS
#define D70_CUTOFF_BIAS 0.0
#endif
inline constexpr double kTimeScale     = D70_TIME_SCALE;   // multiplica TODOS os tempos de envelope
inline constexpr double kCutoffBiasOct = D70_CUTOFF_BIAS;  // oitavas somadas ao cutoff de todos os tones (brilho geral)
inline constexpr double kCutoffOctaves = 10.0;  // cutoff 0..127 cobre 20 Hz ... ~20 kHz
inline constexpr double kTvfEnvOct     = 5.0;   // oitavas de abertura com env depth +63 e envelope em 1.0
inline constexpr double kLfoPitchSemis = 4.0;   // vibrato maximo (semitons) com depth +63
inline constexpr double kLfoTvfOct     = 3.0;   // oitavas de modulacao do filtro com depth +63
inline constexpr double kLfoTvaFrac    = 0.5;   // tremolo maximo (fracao da amplitude) com depth +63

// 0..127 -> segundos (exponencial; 0 = instantaneo)
inline double timeSeconds (int v)
{
    v = std::clamp (v, 0, 127);
    return std::min (0.0526 * (std::pow (2.0, v / 10.8) - 1.0), 90.0) * kTimeScale;
}

// Limitador suave de saida: transparente ate 0,8 e comprime o resto sem estourar (teto 1,0).
inline float softLimit (float x)
{
    const float a = std::abs (x);
    if (a <= 0.8f) return x;
    const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f);
    return x < 0.0f ? -y : y;
}
inline constexpr float kOutputGain = 0.5f;   // ganho interno antes do master (picos tipicos de acorde forte em ~ -6 dBFS)

inline float levelLin (int v)  { return std::clamp (v, 0, 127) / 127.0f; }
inline float levelGain (int v) { const float x = levelLin (v); return x * x; }   // lei quadratica ~ perceptual

inline float velocityCurve (float v, int curve)
{
    static constexpr float e[4] = { 1.0f, 0.6f, 1.6f, 2.4f };
    return std::pow (std::clamp (v, 0.0f, 1.0f), e[std::clamp (curve, 0, 3)]);
}

// Tabelas de key follow (indice 0..15 -> fracao). Faixas vem do manual; os passos intermediarios sao suposicao.
inline float pitchKeyFollow (int i)
{ static constexpr float t[16] = { -100,-50,-25,0,10,20,30,40,50,60,70,80,100,120,150,200 }; return t[std::clamp (i,0,15)] / 100.0f; }
inline float cutoffKeyFollow (int i)
{ static constexpr float t[16] = { -100,-70,-40,-20,0,10,20,30,40,50,60,70,80,90,100,110 }; return t[std::clamp (i,0,15)] / 100.0f; }
inline float timeKeyFollow (int i)
{ static constexpr float t[16] = { -100,-50,0,10,20,30,40,50,60,70,80,90,100,120,135,150 }; return t[std::clamp (i,0,15)] / 100.0f; }

// Profundidade do envelope de pitch (0..34 -> -12..+12 semitons). O padrao de fabrica e 20 = sem desvio.
inline double pitchEnvSemis (int raw)
{ raw = std::clamp (raw, 0, 34); return raw <= 20 ? (raw - 20) * (12.0 / 20.0) : (raw - 20) * (12.0 / 14.0); }

inline float resonanceQ (int r) { const float x = levelLin (r); return 0.707f + x * x * 12.0f; }
inline double lfoRateHz (int v) { return 0.05 * std::pow (2.0, std::clamp (v,0,127) / 127.0 * 9.0); }
inline double lfoSeconds (int v15) { return std::clamp (v15, 0, 15) * 0.25; }

// ---- Efeitos (APROXIMACOES; o manual so da os valores 0..31 de cada parametro)
// Chorus: 0 Chorus 1, 1 Chorus 2, 2 FB-Chorus, 3 Flanger, 4 Short Delay
inline double chorusBaseMs (int type, int dt)
{ dt = std::clamp (dt, 0, 31); return type == 3 ? 0.5 + dt * 0.15 : (type == 4 ? 2.0 + dt * 4.0 : 5.0 + dt * 0.9); }
inline double chorusRateHz (int r)   { return 0.1 * std::pow (2.0, std::clamp (r, 0, 31) / 31.0 * 7.0); }
inline double chorusDepthFrac (int type, int d) { return std::clamp (d, 0, 31) / 31.0 * (type == 3 ? 0.9 : 0.7); }
inline float  chorusFeedback (int type, int raw) { return type < 2 ? 0.0f : (std::clamp (raw, 0, 62) - 31) / 31.0f * 0.85f; }
inline float  effectLevel (int l)    { return std::clamp (l, 0, 31) / 31.0f; }
// Reverb: 0 Room 1, 1 Room 2, 2 Room 3, 3 Hall 1, 4 Hall 2, 5 Gate, 6 Delay, 7 Cross Delay
struct RoomSpec { double size, rt60; };
inline RoomSpec roomSpec (int type)
{ static constexpr RoomSpec t[6] = { {0.6,0.5}, {0.8,0.8}, {1.0,1.2}, {1.4,2.2}, {1.7,3.5}, {0.8,0.3} }; return t[std::clamp (type, 0, 5)]; }
inline double reverbPredelaySeconds (int dt) { return std::clamp (dt, 0, 31) / 31.0 * 0.1; }
inline double delayTimeSeconds (int dt)      { return (std::clamp (dt, 0, 31) + 1) * 0.0225; }
inline float  delayFeedback (int fb)         { return std::clamp (fb, 0, 31) / 31.0f * 0.85f; }

// ---- Controladores, portamento e controles globais (APROXIMACOES)
inline constexpr double kModTvfOct         = 4.0;    // oitavas de abertura do filtro com "value" 127 e fonte no maximo
inline constexpr double kModLfoPitchSemis  = 2.0;    // vibrato extra (semitons) com "value" 127 e fonte no maximo
inline constexpr double kModPitchSemis     = 12.0;   // desvio de pitch com "value" 127 e fonte no maximo
inline constexpr double kVelTimeOct        = 2.0;    // oitavas de variacao dos tempos de envelope com "time vel" 127 (velocity 0 -> 1)
inline constexpr float  kFixedVelocity     = 0.8f;   // velocity usada quando a sensibilidade do patch e 0
inline double velocityTimeMul (float vel01, int amount127)   // velocity alta encurta os tempos
{ return std::pow (2.0, -(vel01 - 0.5) * 2.0 * (std::clamp (amount127, 0, 127) / 127.0) * kVelTimeOct); }
inline double portaSeconds (int v)         { return 0.005 * std::pow (2.0, std::clamp (v, 0, 127) / 127.0 * 9.0); }   // 5 ms ... 2,5 s
}
