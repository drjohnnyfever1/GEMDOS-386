/* signal.c - minimal signal support (GEMDOS has no signal delivery). */
#include <signal.h>
#include <stdlib.h>

static sighandler_t handlers[16];

sighandler_t signal(int sig, sighandler_t handler)
{
    sighandler_t old;
    if (sig < 0 || sig >= 16)
        return SIG_ERR;
    old = handlers[sig];
    handlers[sig] = handler;
    return old;
}

int raise(int sig)
{
    sighandler_t h = (sig >= 0 && sig < 16) ? handlers[sig] : SIG_DFL;
    if (h == SIG_IGN)
        return 0;
    if (h != SIG_DFL) {
        h(sig);
        return 0;
    }
    if (sig == SIGABRT)
        abort();
    exit(128 + sig);
}
