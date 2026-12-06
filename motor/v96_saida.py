# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.6: saida limpa quando o Evil trava AO FECHAR (bloqueava o menu Firmware Update).

Causa (29/11, registro mx5crash_29nov.log): ao fechar, a thread 'airAssignments' (MX5 Bridge) acessa memoria ja
liberada (SIGSEGV em 0x11f0a84, ldr r6,[r5] com r5 invalido). O app ja tinha pedido o fechamento: o Evil cria
/tmp/evil-reboot-loader (ou -reboot, -restart, -factory-reset, -start-production-test) e sai. Como o processo morre
por sinal, o /usr/Evil/Scripts/evil recebe codigo != 0 e so reabre o app (e a Bridge conta um travamento).

Correcao: no registrador de travamento (v92_crash), depois de gravar o log, se um desses pedidos existe o processo
termina com _exit(0) -- exatamente o que o script espera. Sem pedido, nada muda (o sinal segue como antes).
access()/_exit() sao seguras dentro do handler. uso (WSL): python3 v96_saida.py <build>/patch/nam_hook.cpp (depois do v92_crash)"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
a = '''    close(fd);
  }
  signal(sig, SIG_DFL);
  raise(sig);
}'''
b = r'''    close(fd);
  }
  // [mx5-v9.6] o app ja tinha pedido para fechar (Firmware Update, reiniciar, reset...): sair com 0, como o script espera
  static const char* const pedidos[] = {"/tmp/evil-reboot-loader", "/tmp/evil-reboot", "/tmp/evil-restart",
                                        "/tmp/evil-factory-reset", "/tmp/evil-start-production-test"};
  for (const char* q : pedidos)
    if (access(q, F_OK) == 0)
    {
      const int f2 = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
      if (f2 >= 0) { escreve(f2, "travou ao fechar com pedido "); escreve(f2, q); escreve(f2, ": saida 0 (v9.6)\n"); close(f2); }
      _exit(0);
    }
  signal(sig, SIG_DFL);
  raise(sig);
}'''
if s.count(a) != 1:
    sys.exit('v96_saida: trecho do v92_crash %d vezes (esperado 1)' % s.count(a))
s = s.replace(a, b)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v96_saida ok (travamento ao fechar com pedido do app -> _exit(0))')
