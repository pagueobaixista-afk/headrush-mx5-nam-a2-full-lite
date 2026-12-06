# MX5 VENENO - [mx5-v10b] troca de modelo do NAM sem crossfade simultaneo (teste 06/12).
# Medido com baixo: no crossfade de 15 ms (antigo + novo rodando juntos) sai uma rajada serrilhada (estalo) em toda troca,
# tambem na v10 gravada. Aqui a troca vira "desce o antigo (10 ms) + sobe o novo (15 ms)", que ja existia para estereo.
import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
a = 'const bool can_xfade = (numChannels == 1u)'
assert s.count(a) == 1, s.count(a)
s = s.replace(a, 'const bool can_xfade = false /* [mx5-v10b] sem rajada na troca */ && (numChannels == 1u)')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v10b_troca: troca de modelo por desce/sobe (sem crossfade simultaneo)')
