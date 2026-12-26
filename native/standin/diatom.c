/* Stands in for diatom until external/diatom has an android/ build. */
#include "pd_diatom.h"
bool pd_diatom_start(const pd_diatom_config *cfg) { (void)cfg; return true; }
void pd_diatom_surface_set(ANativeWindow *win, int w, int h) { (void)win; (void)w; (void)h; }
void pd_diatom_surface_clear(void) {}
void pd_diatom_background(bool background) { (void)background; }
void pd_diatom_focus(bool focus) { (void)focus; }
