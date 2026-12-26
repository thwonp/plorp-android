/* SPDX-License-Identifier: MIT */
/* A crash in :game or :video. Included once in each one's library. */
#ifndef PD_CRASH_H
#define PD_CRASH_H
#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

/* Android's own handler would put "plorp has stopped" over the shelf the
 * player is back at already. Ours writes where it was to stderr, the log, and ends
 * the process. A core's own handler (fast memory access) comes before it. */
static int frames;

static void where(uintptr_t pc)
{
	Dl_info d;
	char b[256];
	int n;

	if (dladdr((void *)pc, &d) && d.dli_fname) {
		const char *f = strrchr(d.dli_fname, '/');
		n = snprintf(b, sizeof b, "crash:   %s +0x%lx %s\n", f ? f + 1 : d.dli_fname,
		             (unsigned long)(pc - (uintptr_t)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
	} else n = snprintf(b, sizeof b, "crash:   0x%lx\n", (unsigned long)pc);
	if (write(2, b, n < (int)sizeof b ? n : (int)sizeof b - 1) < 0) return;
}

static _Unwind_Reason_Code frame(struct _Unwind_Context *c, void *unused)
{
	uintptr_t pc = _Unwind_GetIP(c);

	(void)unused;
	if (pc) where(pc);
	return ++frames < 24 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

static void crashed(int sig, siginfo_t *si, void *uc)
{
	char b[128];
	int n;

	signal(SIGALRM, SIG_DFL);
	alarm(2);               /* the lookups below may hang on a lock the crash holds */
	n = snprintf(b, sizeof b, "crash: signal %d code %d at %p, pc:\n", sig, si->si_code, si->si_addr);
	if (write(2, b, n) > 0) where(((ucontext_t *)uc)->uc_mcontext.pc);
	_Unwind_Backtrace(frame, NULL);
	kill(getpid(), SIGKILL);
}

static void crash_catch(void)
{
	static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
	struct sigaction sa = { .sa_sigaction = crashed, .sa_flags = SA_SIGINFO | SA_ONSTACK };
	unsigned i;

	for (i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &sa, NULL);
}
#endif
