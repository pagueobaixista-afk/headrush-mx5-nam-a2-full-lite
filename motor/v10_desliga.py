# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v10: desligar sem religar (relato de 05-06/12: MX5 religava sozinha ou so apagava a tela ao desligar).

Causa: o /usr/Evil/Scripts/evil so desliga (systemctl poweroff) quando o Evil sai com codigo 0 e sem arquivo de pedido.
Se o app trava ao fechar (sinal 6/11 no mx5crash.log, varios registros), o script recebe codigo != 0 e REABRE o app;
se ele fica preso no fechamento, a tela some e nada acontece. A v9.6 so cobria os fechamentos com arquivo de pedido.

Correcao (so dentro do Evil, nada muda fora do fechamento):
  - uma thread le o botao liga/desliga (gpio-keys, KEY_POWER, mesmo /dev/input que o Evil le; sem EVIOCGRAB, nao rouba
    eventos) e marca a hora do aperto;
  - registrador de travamento: se o botao foi apertado ha menos de 300 s, termina com _exit(0) (= desligar, como o app queria);
  - vigia de fechamento preso: depois de aperto do botao (ou com arquivo de pedido do app), se a thread de desenho da tela
    (QSGRenderThread) sumiu ha 15 s e o processo continua vivo, termina com _exit(0).
Sem aperto do botao e sem pedido, um travamento segue como antes (o app reabre).
uso (WSL): python3 v10_desliga.py <build>/patch/nam_hook.cpp   (depois do v96_saida)"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
ancora_ns = 'namespace crashlog\n{\nconstexpr const char* kLog'
novo_ns = r'''// [mx5-v10] desligar sem religar: ver v10_desliga.py
#include <linux/input.h>
#include <poll.h>
#include <dirent.h>
#include <time.h>
#include <sys/ioctl.h>
namespace desliga10
{
volatile uint32_t g_botao_s = 0; // CLOCK_MONOTONIC (s, sempre impar = nunca 0) do ultimo aperto do botao liga/desliga
inline uint32_t agora_s()
{
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t);
  return static_cast<uint32_t>(t.tv_sec) | 1u;
}
inline bool pediu_desligar()
{
  const uint32_t b = g_botao_s;
  return b != 0 && agora_s() - b < 300u;
}
inline bool pedido_app()
{
  static const char* const q[] = {"/tmp/evil-reboot-loader", "/tmp/evil-reboot", "/tmp/evil-restart",
                                  "/tmp/evil-factory-reset", "/tmp/evil-start-production-test"};
  for (const char* x : q)
    if (access(x, F_OK) == 0)
      return true;
  return false;
}
bool tem_tela()
{
  DIR* d = opendir("/proc/self/task");
  if (!d)
    return true;
  bool achou = false;
  char p[64], c[32];
  while (dirent* e = readdir(d))
  {
    if (e->d_name[0] == '.')
      continue;
    std::snprintf(p, sizeof p, "/proc/self/task/%s/comm", e->d_name);
    const int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0)
      continue;
    const ssize_t n = read(f, c, sizeof c - 1);
    close(f);
    if (n > 0 && std::strncmp(c, "QSGRenderThread", 15) == 0)
    {
      achou = true;
      break;
    }
  }
  closedir(d);
  return achou;
}
void anota(const char* t)
{
  const int f = open("/media/az01-internal/Evil/mx5crash.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (f >= 0)
  {
    if (write(f, t, std::strlen(t)) < 0) {}
    close(f);
  }
}
void* vigia(void*)
{
  prctl(PR_SET_NAME, "mx5desliga", 0, 0, 0);
  int fd = -1;
  for (int i = 0; i < 12 && fd < 0; ++i)
  {
    char p[32];
    std::snprintf(p, sizeof p, "/dev/input/event%d", i);
    const int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (f < 0)
      continue;
    constexpr int L = 8 * sizeof(unsigned long);
    unsigned long bits[KEY_MAX / L + 1] = {0};
    if (ioctl(f, EVIOCGBIT(EV_KEY, sizeof bits), bits) >= 0 && ((bits[KEY_POWER / L] >> (KEY_POWER % L)) & 1ul))
      fd = f;
    else
      close(f);
  }
  nam_a2_log(fd >= 0 ? "desliga: botao liga/desliga vigiado" : "desliga: botao nao achado (vale so o pedido do app)");
  uint32_t sem_tela_desde = 0;
  for (;;)
  {
    if (fd >= 0)
    {
      pollfd pf{fd, POLLIN, 0};
      if (poll(&pf, 1, 1000) > 0)
      {
        input_event ev[16];
        const ssize_t n = read(fd, ev, sizeof ev);
        for (ssize_t k = 0; n > 0 && k < n / static_cast<ssize_t>(sizeof(input_event)); ++k)
          if (ev[k].type == EV_KEY && ev[k].code == KEY_POWER && ev[k].value == 1)
          {
            g_botao_s = agora_s();
            nam_a2_log("desliga: botao apertado");
          }
      }
    }
    else
      sleep(1);
    if ((pediu_desligar() || pedido_app()) && !tem_tela())
    {
      const uint32_t t = agora_s();
      if (!sem_tela_desde)
        sem_tela_desde = t;
      else if (t - sem_tela_desde >= 15u)
      {
        anota("\n=== fechamento preso ha 15 s sem tela depois do pedido de desligar: saida 0 (v10)\n");
        _exit(0);
      }
    }
    else
      sem_tela_desde = 0;
  }
  return nullptr;
}
void inicia()
{
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  pthread_attr_setstacksize(&a, 65536);
  pthread_t th;
  if (pthread_create(&th, &a, vigia, nullptr) != 0)
    nam_a2_log("desliga: thread nao criada");
  pthread_attr_destroy(&a);
}
} // namespace desliga10

namespace crashlog
{
constexpr const char* kLog'''
ancora_h = '''      _exit(0);
    }
  signal(sig, SIG_DFL);
  raise(sig);
}'''
novo_h = r'''      _exit(0);
    }
  // [mx5-v10] travou depois do botao liga/desliga (ha < 300 s): o usuario pediu para desligar -> saida 0 = desligar
  if (desliga10::pediu_desligar())
  {
    const int f3 = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f3 >= 0) { escreve(f3, "travou depois do botao de desligar: saida 0 (v10)\n"); close(f3); }
    _exit(0);
  }
  signal(sig, SIG_DFL);
  raise(sig);
}'''
ancora_i = '''  for (int sg : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
    sigaction(sg, &sa, nullptr);
}
} // namespace crashlog'''
novo_i = '''  for (int sg : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
    sigaction(sg, &sa, nullptr);
  desliga10::inicia(); // [mx5-v10]
}
} // namespace crashlog'''
for a, b in ((ancora_ns, novo_ns), (ancora_h, novo_h), (ancora_i, novo_i)):
    if s.count(a) != 1:
        sys.exit('v10_desliga: ancora %d vezes (esperado 1): %r' % (s.count(a), a[:60]))
    s = s.replace(a, b)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('v10_desliga ok (botao liga/desliga + vigia de fechamento preso -> _exit(0))')
