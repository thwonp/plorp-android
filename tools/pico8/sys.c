/* SPDX-License-Identifier: MIT */
/* libp8sys.so (glibc), preloaded into native PICO-8. A system call that Android's filter for apps
 * refuses arrives as SIGSYS and would end PICO-8: say which one, and answer ENOSYS as an old kernel does.
 * The one call Android 12 refuses comes before this is loaded: patch-glibc.py takes that out. */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>

static void refused(int sig, siginfo_t *i, void *u)
{
	char m[] = "pico8: Android refused system call 000\n";
	int n = i->si_syscall, e = errno;

	(void)sig;
	m[35] = (char)('0' + n / 100 % 10);
	m[36] = (char)('0' + n / 10 % 10);
	m[37] = (char)('0' + n % 10);
	if (write(2, m, sizeof m - 1) < 0) { /* nowhere to say it */ }
	((ucontext_t *)u)->uc_mcontext.regs[0] = (unsigned long)-ENOSYS;
	errno = e;
}

__attribute__((constructor)) static void init(void)
{
	struct sigaction sa = { .sa_sigaction = refused, .sa_flags = SA_SIGINFO | SA_NODEFER };

	sigaction(SIGSYS, &sa, NULL);
}
