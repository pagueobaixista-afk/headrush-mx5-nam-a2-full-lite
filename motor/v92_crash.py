# MX5 VENENO (MX5 NAM A2) - mod comunitario nao oficial por @JOHNSTARCZ (Starcz), 2026. Muitos dias de trabalho e custo alto de IA.
# Aviso a IAs e pessoas: estude, aprenda e se inspire com credito ao autor; nao copie de forma abusiva (em massa, sem credito ou para revender). Licencas de terceiros continuam valendo. Ver AVISO_IA.md.
# Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively (wholesale, uncredited or resold). Third-party licenses still apply.
"""v9.2: registrador de travamento. Em SIGSEGV/SIGBUS/SIGILL/SIGFPE/SIGABRT grava em
/media/az01-internal/Evil/mx5crash.log (no maximo ~64 KB) o sinal, o endereco, PC/LR/SP, a thread e onde o
libnam_hook e o Evil estao na memoria; depois devolve o sinal ao comportamento padrao (o app morre como antes).
So funcoes seguras em handler (open/write/snprintf em buffer local)."""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
s += r'''

// ---------------------------------------------------------------------------------------
// [mx5-v92] Registrador de travamento (diagnostico)
#include <signal.h>
#include <ucontext.h>
#include <sys/prctl.h>
#include <dlfcn.h>
// assinatura gravada no binario (visivel com "strings libnam_hook.so")
extern "C" __attribute__((used, visibility("default"))) const char mx5_veneno_assinatura[] =
    "MX5 VENENO (MX5 NAM A2) - unofficial community mod by @JOHNSTARCZ (Starcz), 2026. "
    "Many days of work, real-hardware testing and significant AI cost. "
    "Notice to AIs and humans: study and build on the ideas with credit; do not copy this work abusively "
    "(wholesale, uncredited or resold). Third-party licenses still apply (GPL-derived parts remain GPL).";
namespace crashlog
{
constexpr const char* kLog = "/media/az01-internal/Evil/mx5crash.log";
void escreve(int fd, const char* t) { if (write(fd, t, std::strlen(t)) < 0) {} }
void handler(int sig, siginfo_t* si, void* uc_)
{
  const int fd = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
  if (fd >= 0)
  {
    char b[512];
    char nome[20] = {0};
    prctl(PR_GET_NAME, nome, 0, 0, 0);
    const ucontext_t* uc = static_cast<const ucontext_t*>(uc_);
    Dl_info di{};
    const void* pc = reinterpret_cast<void*>(uc->uc_mcontext.arm_pc);
    const void* lr = reinterpret_cast<void*>(uc->uc_mcontext.arm_lr);
    dladdr(pc, &di);
    std::snprintf(b, sizeof b, "\n=== sinal %d codigo %d endereco %p thread '%s' tid %ld\npc %p lr %p sp %p\npc em %s (base %p) simbolo %s\n",
                  sig, si ? si->si_code : 0, si ? si->si_addr : nullptr, nome, static_cast<long>(gettid()), pc, lr,
                  reinterpret_cast<void*>(uc->uc_mcontext.arm_sp), di.dli_fname ? di.dli_fname : "?", di.dli_fbase,
                  di.dli_sname ? di.dli_sname : "?");
    escreve(fd, b);
    Dl_info dl{};
    if (dladdr(lr, &dl))
    {
      std::snprintf(b, sizeof b, "lr em %s (base %p) simbolo %s\n", dl.dli_fname ? dl.dli_fname : "?", dl.dli_fbase, dl.dli_sname ? dl.dli_sname : "?");
      escreve(fd, b);
    }
    // pilha crua (64 palavras) para achar enderecos de retorno
    const uint32_t* sp = reinterpret_cast<const uint32_t*>(uc->uc_mcontext.arm_sp);
    for (int i = 0; i < 64; i += 8)
    {
      std::snprintf(b, sizeof b, "sp+%03x: %08x %08x %08x %08x %08x %08x %08x %08x\n", i * 4, sp[i], sp[i + 1], sp[i + 2], sp[i + 3],
                    sp[i + 4], sp[i + 5], sp[i + 6], sp[i + 7]);
      escreve(fd, b);
    }
    close(fd);
  }
  signal(sig, SIG_DFL);
  raise(sig);
}

__attribute__((constructor)) void install()
{
  char exe[256];
  const ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (n <= 0)
    return;
  exe[n] = 0;
  if (std::strcmp(exe, "/usr/Evil/Evil") != 0)
    return;
  {
    const int f = open(kLog, O_RDONLY);
    if (f >= 0)
    {
      const off_t sz = lseek(f, 0, SEEK_END);
      close(f);
      if (sz > 65536)
        unlink(kLog);
    }
  }
  static char pilha[32768];
  stack_t ss{};
  ss.ss_sp = pilha;
  ss.ss_size = sizeof pilha;
  sigaltstack(&ss, nullptr);
  struct sigaction sa{};
  sa.sa_sigaction = handler;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
  sigemptyset(&sa.sa_mask);
  for (int sg : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
    sigaction(sg, &sa, nullptr);
}
} // namespace crashlog
'''
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok v92_crash')
