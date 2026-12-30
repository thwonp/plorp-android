/* SPDX-License-Identifier: MIT */
/* libp8wget.so: what native PICO-8 finds as "wget". Runs plorp's curl, which is beside it, with the
 * options PICO-8 uses. PD_CACERT: the CA file (Pico8.java). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int c, char **v)
{
	static const char curl[] = "libcurlbin.so";
	char self[512], post[4096], *a[32], *ca = getenv("PD_CACERT"), *slash;
	ssize_t l = readlink("/proc/self/exe", self, sizeof self - sizeof curl);
	int n = 0;

	if (l <= 0) { perror("wget"); return 1; }
	self[l] = 0;
	slash = strrchr(self, '/');
	strcpy(slash ? slash + 1 : self, curl);
	a[n++] = "curl"; a[n++] = "-sSL"; a[n++] = "--fail";
	a[n++] = "--connect-timeout"; a[n++] = "10";
	/* PICO-8 sets no limit, and gives up on a list after some 30 s without ending it here:
	 * nothing for 30 s is the end, slow is not. */
	a[n++] = "--speed-limit"; a[n++] = "1"; a[n++] = "--speed-time"; a[n++] = "30";
	if (ca) { a[n++] = "--cacert"; a[n++] = ca; }
	for (int i = 1; i < c && n < 29; i++) {
		if (!strcmp(v[i], "-O") && i + 1 < c) { a[n++] = "-o"; a[n++] = v[++i]; }
		else if (!strncmp(v[i], "-O", 2)) { a[n++] = "-o"; a[n++] = v[i] + 2; }
		else if (!strcmp(v[i], "-T") && i + 1 < c) { a[n++] = "-m"; a[n++] = v[++i]; }
		else if (!strncmp(v[i], "--timeout=", 10)) { a[n++] = "-m"; a[n++] = v[i] + 10; }
		else if (!strncmp(v[i], "--post-file=", 12)) {
			if (snprintf(post, sizeof post, "@%s", v[i] + 12) >= (int)sizeof post) { fprintf(stderr, "wget: name too long\n"); return 1; }
			a[n++] = "--data-binary"; a[n++] = post;
		}
		else if (v[i][0] != '-') a[n++] = v[i];
	}
	a[n] = NULL;
	execv(self, a);
	perror("wget: curl");
	return 127;
}
