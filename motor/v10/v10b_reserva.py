# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Ver AVISO_IA.md.
"""[mx5-v10b] Estalo do NAM no 1o minuto depois de ligar (reserva de modelos sendo preparada no nucleo 3).
Medido em 06/12: 1 bloco atrasado do nucleo proprio -> o bloco saia zerado (degrau = estalo).
1) bloco atrasado: em vez de zeros, o som desce suave a partir da ultima amostra e o bloco seguinte sobe suave.
2) (retirado em 06/12 a tarde) reserva mais devagar com o NAM tocando: o reaquecimento dos modelos usados ficava lento e
   trocas rapidas de modelo caiam em modelo nao pronto (estalo). A reserva fica como na v10.
uso: python3 v10b_reserva.py <build>/patch/nam_hook.cpp   (depois do v10b_bypass_fade)"""
import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
def troca(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)

# bloco atrasado: desce suave, o seguinte sobe suave
troca('''  float out[2][kOffMaxF];
  sem_t go;''', '''  float out[2][kOffMaxF];
  float tail[2] = {0.f, 0.f}; // [mx5-v10b] ultima amostra entregue
  bool fadein = false;        // [mx5-v10b] o bloco anterior foi encoberto
  sem_t go;''')
troca('''      g_st_late.fetch_add(1, std::memory_order_relaxed);
      for (uint32_t ch = 0; ch < numChannels; ++ch)
        std::memset(output[ch], 0, static_cast<size_t>(numFrames) * sizeof(float));
      return;''', '''      g_st_late.fetch_add(1, std::memory_order_relaxed);
      for (uint32_t ch = 0; ch < numChannels; ++ch) // [mx5-v10b] desce suave em vez de cortar seco
      {
        const float t0 = ch < 2 ? o->tail[ch] : 0.f;
        for (int32_t i = 0; i < numFrames; ++i)
          output[ch][i] = t0 * 0.5f * (1.f + std::cos(3.14159265f * static_cast<float>(i + 1) / static_cast<float>(numFrames)));
      }
      o->tail[0] = o->tail[1] = 0.f;
      o->fadein = true;
      return;''')
troca('''  const uint64_t now = now_ms();
  const bool fresh = o->last_ms == 0 || now - o->last_ms > 50 || o->nch != numChannels || o->nf != numFrames;''',
'''  const uint64_t now = now_ms();
  const bool fresh = o->last_ms == 0 || now - o->last_ms > 50 || o->nch != numChannels || o->nf != numFrames;''')
troca('''  sem_post(&o->go);
  for (uint32_t ch = 0; ch < numChannels; ++ch)
    std::memcpy(output[ch], res[ch], bytes);
}''', '''  sem_post(&o->go);
  for (uint32_t ch = 0; ch < numChannels; ++ch)
  {
    if (o->fadein) // [mx5-v10b] volta suave depois de um bloco encoberto
      for (int32_t i = 0; i < numFrames; ++i)
      {
        const float x = static_cast<float>(i + 1) / static_cast<float>(numFrames);
        res[ch][i] *= x * x * (3.f - 2.f * x);
      }
    std::memcpy(output[ch], res[ch], bytes);
    o->tail[ch] = res[ch][numFrames - 1];
  }
  o->fadein = false;
}''')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v10b_reserva: bloco atrasado sem degrau (reserva como na v10)')
