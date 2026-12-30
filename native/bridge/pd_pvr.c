/* PowerVR's GL driver recompiles a game's shaders on a thread of its own while the game runs. On older
 * ones (1.11, GE8300, Android 10) that thread never gets the N64 core's done and starts over for ever,
 * with the driver's lock held (F-Zero X at 2 fps), or takes the game down. The driver has a setting for it,
 * in /vendor/etc/powervr.ini, which an app cannot write: here the driver's own fopen() of that file gets
 * ours instead, in this process only. Any other GPU's driver has no libsrv_um.so, and nothing happens. */
#include "pd_pvr.h"

#include <EGL/egl.h>
#include <android/log.h>
#include <elf.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define PVR_INI "/vendor/etc/powervr.ini"

static const char PD_INI[] = "[default]\nShaderRecompileEnable=0\n";

static FILE *pvr_fopen(const char *path, const char *mode)
{
	/* A device with a file of its own keeps it. */
	if (path && !strcmp(path, PVR_INI) && access(path, F_OK))
		return fmemopen((void *)(uintptr_t)PD_INI, sizeof PD_INI - 1, "r");
	return fopen(path, mode);
}

/* Points the library's imported fopen at ours, wherever its relocations put it. */
static int point(const ElfW(Rela) *r, size_t n, const ElfW(Sym) *sym, const char *str, ElfW(Addr) base)
{
	int done = 0;

	for (size_t i = 0; i < n; i++) {
		uintptr_t at = base + r[i].r_offset, page = (uintptr_t)getpagesize();

		if (strcmp(str + sym[ELF64_R_SYM(r[i].r_info)].st_name, "fopen")) continue;
		if (mprotect((void *)(at & -page), page, PROT_READ | PROT_WRITE)) continue;
		*(void **)at = (void *)pvr_fopen;
		mprotect((void *)(at & -page), page, PROT_READ);
		done++;
	}
	return done;
}

static int each(struct dl_phdr_info *in, size_t size, void *user)
{
	const char *name = in->dlpi_name ? strrchr(in->dlpi_name, '/') : NULL;
	const ElfW(Rela) *plt = NULL, *rela = NULL;
	size_t plts = 0, relas = 0;
	const ElfW(Sym) *sym = NULL;
	const char *str = NULL;

	(void)size;
	if (!name || strcmp(name, "/libsrv_um.so")) return 0;
	for (int i = 0; i < in->dlpi_phnum; i++) {
		if (in->dlpi_phdr[i].p_type != PT_DYNAMIC) continue;
		for (const ElfW(Dyn) *d = (const void *)(in->dlpi_addr + in->dlpi_phdr[i].p_vaddr); d->d_tag != DT_NULL; d++) {
			const void *p = (const void *)(in->dlpi_addr + d->d_un.d_ptr);

			if (d->d_tag == DT_JMPREL) plt = p;
			else if (d->d_tag == DT_PLTRELSZ) plts = d->d_un.d_val / sizeof *plt;
			else if (d->d_tag == DT_RELA) rela = p;
			else if (d->d_tag == DT_RELASZ) relas = d->d_un.d_val / sizeof *rela;
			else if (d->d_tag == DT_SYMTAB) sym = p;
			else if (d->d_tag == DT_STRTAB) str = p;
		}
	}
	if (sym && str) *(int *)user = point(plt, plt ? plts : 0, sym, str, in->dlpi_addr) + point(rela, rela ? relas : 0, sym, str, in->dlpi_addr);
	return 1;
}

void pd_pvr_settings(void)
{
	int done = -1;

	eglGetDisplay(EGL_DEFAULT_DISPLAY); /* the driver is loaded by now */
	dl_iterate_phdr(each, &done);
	if (done >= 0) __android_log_print(ANDROID_LOG_INFO, "plorp", "PowerVR settings: %s", done ? "ours" : "not taken");
}
