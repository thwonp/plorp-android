/* Stands in for the launcher until external/plorpOS builds for Android. */
#include <SDL.h>
#include "pd_bridge.h"
int main(int argc, char **argv)
{
	SDL_Window *w; SDL_Renderer *r; SDL_Event ev; bool on = true;
	(void)argc; (void)argv;
	SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
	w = SDL_CreateWindow("plorp", 0, 0, 0, 0, SDL_WINDOW_FULLSCREEN_DESKTOP);
	r = SDL_CreateRenderer(w, -1, SDL_RENDERER_PRESENTVSYNC);
	while (on) {
		while (SDL_PollEvent(&ev)) if (ev.type == SDL_QUIT) on = false;
		SDL_SetRenderDrawColor(r, 40, 20, 60, 255);
		SDL_RenderClear(r); SDL_RenderPresent(r);
	}
	return 0;
}
