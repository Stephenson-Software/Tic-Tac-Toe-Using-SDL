// using SDL, SDL_image, iostream, string, time, usage reporting, the 3D view
#include <SDL.h>
#include <SDL_image.h>
#include <cstring>
#include <iostream>
#include <string>
#include <time.h>
#include "usageReporting.h"
#include "view3d_strata.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// tells the page how far the player got (an arcade:reached event, which only
// the arcade listens for); never throws into the game
EM_JS(void, arcadeReached, (const char* id), {
	try {
		window.dispatchEvent(new CustomEvent("arcade:reached", {detail: UTF8ToString(id)}));
	} catch (e) {}
});
#else
static void arcadeReached(const char*) {}
#endif

// using declaration
using namespace std;

// screen constants
const int SCREEN_WIDTH = 600;
const int SCREEN_HEIGHT = 600;

// pause after each redraw, about 60 frames a second, so the loops don't spin
const int FRAME_DELAY_MS = 16;

// tracker
int moves;

// set when the user closes the window, from any loop
bool quitRequested = false;

// the board is shown in 3D (view3d_strata.h) unless --2d is given or 3D can't
// run here; the 2D window is then shown as before
bool want3D = true;

// starts up SDL and creates window
bool init();

// starts up SDL with no window, behind the 3D view
bool initOffscreen();

// sets the renderer's colour and starts PNG loading
bool initRendererAndImages();

// loads media
bool loadMedia();

// frees media and shuts down SDL
void close();

// loads individual image as texture
SDL_Texture* loadTexture(string path);

// -------------------------------------------------

// the window we'll be rendering to
SDL_Window* window = NULL;

// the window renderer
SDL_Renderer* renderer = NULL;

// what the renderer draws into instead of a window, behind the 3D view
SDL_Surface* offscreen = NULL;

// possible displayed textures
SDL_Texture* texture = NULL;
SDL_Texture* oTexture = NULL;
SDL_Texture* xTexture = NULL;

// texture locations
SDL_Texture* topLeftT = NULL;
SDL_Texture* topMiddleT = NULL;
SDL_Texture* topRightT = NULL;
SDL_Texture* middleLeftT = NULL;
SDL_Texture* middleMiddleT = NULL;
SDL_Texture* middleRightT = NULL;
SDL_Texture* bottomLeftT = NULL;
SDL_Texture* bottomMiddleT = NULL;
SDL_Texture* bottomRightT = NULL;

// end screens
SDL_Texture* playerWin = NULL;
SDL_Texture* computerWin = NULL;
// (not "tie": with `using namespace std`, that name collides with std::tie
// once <tuple> is included, as the usage-reporting header does)
SDL_Texture* tieTexture = NULL;

// -------------------------------------------------

bool init() {
	// with the board in its own 3D window (view3d_strata.h), SDL draws the 2D
	// boxes into memory instead: its video subsystem would take over the GL
	// context the 3D window draws with, and the textures still tell the marks
	// apart
	if (view3d::ownsWindow()) {
		return initOffscreen();
	}
	
	// initialize SDL
	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		cerr << "SDL could not initialize: " << SDL_GetError() << endl;
		return false;
	}
	
	// set texture filtering to linear
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	
	// create window
	window = SDL_CreateWindow("Tic Tac Toe", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_SHOWN);
	if (window == NULL) {
		cerr << "Window could not be created: " << SDL_GetError() << endl;
		return false;
	}
	
	// create renderer for window
	renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
	if (renderer == NULL) {
		cerr << "Renderer could not be created: " << SDL_GetError() << endl;
		return false;
	}
	
	return initRendererAndImages();
}

// the 2D board drawn into memory behind the 3D window: SDL's events (for a
// quit signal) and a software renderer on a surface, with no window
bool initOffscreen() {
	if (SDL_Init(SDL_INIT_EVENTS) < 0) {
		cerr << "SDL could not initialize: " << SDL_GetError() << endl;
		return false;
	}
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	offscreen = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_WIDTH, SCREEN_HEIGHT, 32, SDL_PIXELFORMAT_RGBA32);
	renderer = offscreen == NULL ? NULL : SDL_CreateSoftwareRenderer(offscreen);
	if (renderer == NULL) {
		cerr << "Renderer could not be created: " << SDL_GetError() << endl;
		return false;
	}
	return initRendererAndImages();
}

bool initRendererAndImages() {
	// initialize renderer color
	SDL_SetRenderDrawColor(renderer, 0xFF, 0xFF, 0xFF, 0xFF);
	
	// initialize PNG loading
	int imgFlags = IMG_INIT_PNG;
	if ((IMG_Init(imgFlags) & imgFlags) != imgFlags) {
		cerr << "SDL_image could not initialize PNG loading: " << IMG_GetError() << endl;
		return false;
	}
	
	return true;
}

bool loadMedia() {
	// load texture
	texture = loadTexture("viewport.png");
	oTexture = loadTexture("o.png");
	xTexture = loadTexture("x.png");
	
	topLeftT = texture;
	topMiddleT = texture;
	topRightT = texture;
	middleLeftT = texture;
	middleMiddleT = texture;
	middleRightT = texture;
	bottomLeftT = texture;
	bottomMiddleT = texture;
	bottomRightT = texture;
	
	playerWin = loadTexture("playerWin.png");
	computerWin = loadTexture("computerWin.png");
	tieTexture = loadTexture("tie.png");
	
	// loadTexture has already reported which image failed
	return texture != NULL && oTexture != NULL && xTexture != NULL && playerWin != NULL && computerWin != NULL && tieTexture != NULL;
}

void close() {
	// the box pointers only ever alias the three loaded box textures, so they
	// are cleared rather than destroyed
	topLeftT = NULL;
	topMiddleT = NULL;
	topRightT = NULL;
	middleLeftT = NULL;
	middleMiddleT = NULL;
	middleRightT = NULL;
	bottomLeftT = NULL;
	bottomMiddleT = NULL;
	bottomRightT = NULL;
	
	// free loaded images
	SDL_DestroyTexture(texture);
	SDL_DestroyTexture(oTexture);
	SDL_DestroyTexture(xTexture);
	SDL_DestroyTexture(playerWin);
	SDL_DestroyTexture(computerWin);
	SDL_DestroyTexture(tieTexture);
	texture = NULL;
	oTexture = NULL;
	xTexture = NULL;
	playerWin = NULL;
	computerWin = NULL;
	tieTexture = NULL;
	
	// destroy window
	SDL_DestroyRenderer(renderer);
	if (window != NULL) {
		SDL_DestroyWindow(window);
	}
	SDL_FreeSurface(offscreen);
	window = NULL;
	renderer = NULL;
	offscreen = NULL;
	
	// close the 3D view, if it was open
	view3d::close();
	
	// quit SDL subsystems
	IMG_Quit();
	SDL_Quit();
}

SDL_Texture* loadTexture(string path) {
	// the final texture
	SDL_Texture* newTexture = NULL;
	
	// load image at specified path
	SDL_Surface* loadedSurface = IMG_Load(path.c_str());
	if (loadedSurface == NULL) {
		cerr << "Unable to load image " << path << ": " << IMG_GetError() << endl;
		return NULL;
	}
	
	// create texture from surface pixels
	newTexture = SDL_CreateTextureFromSurface(renderer, loadedSurface);
	if (newTexture == NULL) {
		cerr << "Unable to create texture from " << path << ": " << SDL_GetError() << endl;
	}
	
	// get rid of old loaded surface
	SDL_FreeSurface(loadedSurface);
	
	return newTexture;
}

// the mark a box's texture shows, for the 3D view
view3d::Mark markOf(SDL_Texture* box) {
	if (box == xTexture) {
		return view3d::MARK_X;
	}
	if (box == oTexture) {
		return view3d::MARK_O;
	}
	return view3d::EMPTY;
}

// draws the board in 3D, when it is shown in 3D, with the end screen for result
void show3D(view3d::Result result) {
	const view3d::Mark cells[9] = {
		markOf(topLeftT), markOf(topMiddleT), markOf(topRightT),
		markOf(middleLeftT), markOf(middleMiddleT), markOf(middleRightT),
		markOf(bottomLeftT), markOf(bottomMiddleT), markOf(bottomRightT)
	};
	view3d::show(cells, result);
}

// the next event for the game: from the 2D window, then from the 3D view. While
// the board is shown in 3D, the 3D view's keys, clicks and taps are the ones
// that count (in a browser both see the keyboard), handed over as the events
// the 2D window would have produced
int pollEvent(SDL_Event* e) {
	while (SDL_PollEvent(e) != 0) {
		bool input = e->type == SDL_KEYDOWN || e->type == SDL_MOUSEBUTTONDOWN;
		if (!(input && view3d::active())) {
			return 1;
		}
	}
	return view3d::pollEvent(e);
}

string checkForWinner() {
	string winner = "none";
	
	// case top row
	if (topLeftT == xTexture && topMiddleT == xTexture && topRightT == xTexture) {
		winner = "player";
	}
	
	if (topLeftT == oTexture && topMiddleT == oTexture && topRightT == oTexture) {
		winner = "computer";
	}
	
	// case middle row
	if (middleLeftT == xTexture && middleMiddleT == xTexture && middleRightT == xTexture) {
		winner = "player";
	}
	
	if (middleLeftT == oTexture && middleMiddleT == oTexture && middleRightT == oTexture) {
		winner = "computer";
	}
	
	// case bottom row
	if (bottomLeftT == xTexture && bottomMiddleT == xTexture && bottomRightT == xTexture) {
		winner = "player";
	}
	
	if (bottomLeftT == oTexture && bottomMiddleT == oTexture && bottomRightT == oTexture) {
		winner = "computer";
	}
	
	// case left column
	if (topLeftT == xTexture && middleLeftT == xTexture && bottomLeftT == xTexture) {
		winner = "player";
	}
	
	if (topLeftT == oTexture && middleLeftT == oTexture && bottomLeftT == oTexture) {
		winner = "computer";
	}
	
	// case middle column
	if (topMiddleT == xTexture && middleMiddleT == xTexture && bottomMiddleT == xTexture) {
		winner = "player";
	}
	
	if (topMiddleT == oTexture && middleMiddleT == oTexture && bottomMiddleT == oTexture) {
		winner = "computer";
	}
	
	// case right column
	if (topRightT == xTexture && middleRightT == xTexture && bottomRightT == xTexture) {
		winner = "player";
	}
	
	if (topRightT == oTexture && middleRightT == oTexture && bottomRightT == oTexture) {
		winner = "computer";
	}
	
	// case right diagonal
	if (bottomLeftT == xTexture && middleMiddleT == xTexture && topRightT == xTexture) {
		winner = "player";
	}
	
	if (bottomLeftT == oTexture && middleMiddleT == oTexture && topRightT == oTexture) {
		winner = "computer";
	}
	
	// case left diagonal
	if (topLeftT == xTexture && middleMiddleT == xTexture && bottomRightT == xTexture) {
		winner = "player";
	}
	
	if (topLeftT == oTexture && middleMiddleT == oTexture && bottomRightT == oTexture) {
		winner = "computer";
	}
	
	// case tie, only when a full board completed no line
	if (moves == 9 && winner == "none") {
		winner = "tie";
	}
	
	return winner;
}

// shows the result (win, lose or tie) over the whole window until it is closed
void resultScreen(SDL_Texture* result) {
	// main loop flag
	bool running = true;
	
	// event handler
	SDL_Event e;
	
	// while app is running
	while (running) {
		
		// handle events on queue
		while (pollEvent(&e) != 0) {
			
			// user requests quit, teardown is left to main
			if (e.type == SDL_QUIT) {
				quitRequested = true;
				running = false;
			}
			
		}
		
		// clear screen
		SDL_SetRenderDrawColor(renderer, 0xFF, 0xFF, 0xFF, 0xFF);
		SDL_RenderClear(renderer);

		// full screen viewport
		SDL_Rect fullScreen;
		fullScreen.x = 0;
		fullScreen.y = 0;
		fullScreen.w = SCREEN_WIDTH;
		fullScreen.h = SCREEN_HEIGHT;
		SDL_RenderSetViewport(renderer, &fullScreen);

		// render texture to screen
		SDL_RenderCopy(renderer, result, NULL, NULL);
		
		// update screen
		SDL_RenderPresent(renderer);
		
		// and the 3D view: the board, dimmed, under the same words
		show3D(result == playerWin ? view3d::RESULT_PLAYER : result == computerWin ? view3d::RESULT_COMPUTER : view3d::RESULT_TIE);

		SDL_Delay(FRAME_DELAY_MS);
	}
}

// announces each arcade milestone once, from the board's state
void announceMilestones(const string& result) {
	static bool moved = false;
	static bool finished = false;
	if (!moved && moves > 0) {
		moved = true;
		arcadeReached("first-move");
	}
	if (!finished && result != "none") {
		finished = true;
		arcadeReached("game-finished");
		if (result == "player") {
			arcadeReached("first-win");
		}
	}
}

void renderBoxes() {
	// clear screen
	SDL_SetRenderDrawColor(renderer, 0xFF, 0xFF, 0xFF, 0xFF);
	SDL_RenderClear(renderer);
	
	// top left viewport
	SDL_Rect topLeft;
	topLeft.x = 0;
	topLeft.y = 0;
	topLeft.w = SCREEN_WIDTH/3;
	topLeft.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &topLeft);
	
	// render texture to screen
	SDL_RenderCopy(renderer, topLeftT, NULL, NULL);
	
	// top middle viewport
	SDL_Rect topMiddle;
	topMiddle.x = SCREEN_WIDTH/3;
	topMiddle.y = 0;
	topMiddle.w = SCREEN_WIDTH/3;
	topMiddle.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &topMiddle);
	
	// render texture to screen
	SDL_RenderCopy(renderer, topMiddleT, NULL, NULL);		
	
	// top right viewport
	SDL_Rect topRight;
	topRight.x = SCREEN_WIDTH/3 * 2;
	topRight.y = 0;
	topRight.w = SCREEN_WIDTH/3;
	topRight.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &topRight);
	
	// render texture to screen
	SDL_RenderCopy(renderer, topRightT, NULL, NULL);	
	
	// middle left viewport
	SDL_Rect middleLeft;
	middleLeft.x = 0;
	middleLeft.y = SCREEN_HEIGHT/3;
	middleLeft.w = SCREEN_WIDTH/3;
	middleLeft.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &middleLeft);
	
	// render texture to screen
	SDL_RenderCopy(renderer, middleLeftT, NULL, NULL);
	
	// middle middle viewport
	SDL_Rect middleMiddle;
	middleMiddle.x = SCREEN_WIDTH/3;
	middleMiddle.y = SCREEN_HEIGHT/3;
	middleMiddle.w = SCREEN_WIDTH/3;
	middleMiddle.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &middleMiddle);
	
	// render texture to screen
	SDL_RenderCopy(renderer, middleMiddleT, NULL, NULL);		
	
	// middle right viewport
	SDL_Rect middleRight;
	middleRight.x = SCREEN_WIDTH/3 * 2;
	middleRight.y = SCREEN_HEIGHT/3;
	middleRight.w = SCREEN_WIDTH/3;
	middleRight.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &middleRight);
	
	// render texture to screen
	SDL_RenderCopy(renderer, middleRightT, NULL, NULL);
	
	// bottom left viewport
	SDL_Rect bottomLeft;
	bottomLeft.x = 0;
	bottomLeft.y = SCREEN_HEIGHT/3 * 2;
	bottomLeft.w = SCREEN_WIDTH/3;
	bottomLeft.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &bottomLeft);
	
	// render texture to screen
	SDL_RenderCopy(renderer, bottomLeftT, NULL, NULL);
	
	// bottom middle viewport
	SDL_Rect bottomMiddle;
	bottomMiddle.x = SCREEN_WIDTH/3;
	bottomMiddle.y = SCREEN_HEIGHT/3 * 2;
	bottomMiddle.w = SCREEN_WIDTH/3;
	bottomMiddle.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &bottomMiddle);
	
	// render texture to screen
	SDL_RenderCopy(renderer, bottomMiddleT, NULL, NULL);		
	
	// bottom right viewport
	SDL_Rect bottomRight;
	bottomRight.x = SCREEN_WIDTH/3 * 2;
	bottomRight.y = SCREEN_HEIGHT/3 * 2;
	bottomRight.w = SCREEN_WIDTH/3;
	bottomRight.h = SCREEN_HEIGHT/3;
	SDL_RenderSetViewport(renderer, &bottomRight);
	
	// render texture to screen
	SDL_RenderCopy(renderer, bottomRightT, NULL, NULL);
	
	// update screen
	SDL_RenderPresent(renderer);
	
	// and the 3D view
	show3D(view3d::RESULT_NONE);

	string result = checkForWinner();
	announceMilestones(result);

	if (result != "none") {
		// wait 1 second
		SDL_Delay(1000);
		
		if (result == "player") {
			resultScreen(playerWin);
		} else if (result == "computer") {
			resultScreen(computerWin);
		} else {
			resultScreen(tieTexture);
		}
	}

}

// the key for the box under a click or tap, laid out like the keys themselves:
// Q W E / A S D / Z X C
SDL_Keycode keyForClick(int x, int y) {
	const SDL_Keycode keys[3][3] = {
		{SDLK_q, SDLK_w, SDLK_e},
		{SDLK_a, SDLK_s, SDLK_d},
		{SDLK_z, SDLK_x, SDLK_c}
	};
	if (x < 0 || y < 0 || x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT) {
		return SDLK_UNKNOWN;
	}
	return keys[y * 3 / SCREEN_HEIGHT][x * 3 / SCREEN_WIDTH];
}

void computerTurn() {
	if (moves < 9) {
		
		renderBoxes();
		
		// the player may have won and then quit from the end screen
		if (quitRequested) {
			return;
		}
		
		// wait 1 second
		SDL_Delay(1000);
		
		bool turn = true;
		
		while (turn) {
			int num = rand() % 9 + 1;
			
			switch(num) {
				case 1:
					if (topLeftT == texture) {
						topLeftT = oTexture;
						turn = false;
					}
					break;
				case 2:
					if (topMiddleT == texture) {
						topMiddleT = oTexture;
						turn = false;
					}
					break;
				case 3:
					if (topRightT == texture) {
						topRightT = oTexture;
						turn = false;
					}
					break;
				case 4:
					if (middleLeftT == texture) {
						middleLeftT = oTexture;
						turn = false;
					}
					break;
				case 5:
					if (middleMiddleT == texture) {
						middleMiddleT = oTexture;
						turn = false;
					}
					break;
				case 6:
					if (middleRightT == texture) {
						middleRightT = oTexture;
						turn = false;
					}
					break;
				case 7:
					if (bottomLeftT == texture) {
						bottomLeftT = oTexture;
						turn = false;
					}
					break;
				case 8:
					if (bottomMiddleT == texture) {
						bottomMiddleT = oTexture;
						turn = false;
					}
					break;
				case 9:
					if (bottomRightT == texture) {
						bottomRightT = oTexture;
						turn = false;
					}
					break;
			}
		}
		moves = moves + 1;
	}
}

int main(int argc, char* args[]) {
	// One startup event to trace, sent in the background; see usageReporting.h
	// and "Usage reporting" in README.md.
	// The browser build does not report: there is no curl or config directory there.
#ifndef __EMSCRIPTEN__
	usage_reporting::UsageReporter usageReporting;
	usageReporting.reportStartup();
#endif

	// seed the computer's move selection once, not on every retry
	srand(time(NULL));
	
	// --2d keeps to the 2D window
	for (int i = 1; i < argc; i++) {
		if (strcmp(args[i], "--2d") == 0) {
			want3D = false;
		}
	}
	
	// the 3D view first, so the 2D window can start hidden behind it; where
	// Strata can't run, say why and play in 2D (in a browser the page decides)
	if (want3D && !view3d::open(SCREEN_WIDTH, SCREEN_HEIGHT, "Tic Tac Toe") && !view3d::reason().empty()) {
		cerr << "Playing in 2D: " << view3d::reason() << endl;
	}

	// start up SDL and create window, then load media; either failing leaves
	// nothing to play, so exit rather than enter the game loop
	if (!init() || !loadMedia()) {
		close();
		return 1;
	}
	
	// main loop flag
	bool running = true;
	
	// event handler
	SDL_Event e;
	
	// while app is running
	while (running) {
		
		// handle events on queue
		while (pollEvent(&e) != 0) {
			
			// user requests quit
			if (e.type == SDL_QUIT) {
				running = false;
			}
			// keys and clicks queued after a quit request, or during the computer's
			// turn once it has won, are ignored
			else if (running && (e.type == SDL_KEYDOWN || (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)) && checkForWinner() == "none") {
				// a click (or a tap, which SDL reports as a click) on a box counts as its key
				SDL_Keycode key = e.type == SDL_KEYDOWN ? e.key.keysym.sym : keyForClick(e.button.x, e.button.y);

				// select surfaces based on key press
				switch(key) {
					case SDLK_q:
					if (topLeftT == texture) {
						topLeftT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_w:
					if (topMiddleT == texture) {
						topMiddleT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_e:
					if (topRightT == texture) {
						topRightT = xTexture;
						moves = moves + 1;						
						computerTurn();
					}
					break;
					case SDLK_a:
					if (middleLeftT == texture) {
						middleLeftT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_s:
					if (middleMiddleT == texture) {
						middleMiddleT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_d:
					if (middleRightT == texture) {
						middleRightT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_z:
					if (bottomLeftT == texture) {
						bottomLeftT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					case SDLK_x:
					if (bottomMiddleT == texture) {
						bottomMiddleT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					
					break;
					case SDLK_c:
					if (bottomRightT == texture) {
						bottomRightT = xTexture;
						moves = moves + 1;
						computerTurn();
					}
					break;
					default:
					break;
				}
			}
		}
		
		// an end screen may have absorbed the quit event
		if (quitRequested) {
			running = false;
		}
		
		if (running) {
			renderBoxes();
			SDL_Delay(FRAME_DELAY_MS);
		}
	}
	
	// free resources and close SDL
	close();
	
	return 0;
}