#include <iostream>

#include "WinInclude.h"
#include "MinimalDXApp.h"
#include "Settings.h"
#include "Chess.h"
#include <iostream>

#define LETS_PLAY_CHESS 1

int main()
{
#if !LETS_PLAY_CHESS
	HINSTANCE hInstance = GetModuleHandle( nullptr );
	int nCmdShow = SW_SHOW;

	MinimalDXApp app;
	GlobalSettings globalSettings = {};

	app.CreateDisplayWindow( hInstance, nCmdShow );

	app.InitializeDX( globalSettings );
	std::cout << "App + scene initialization done!" << std::endl;

	app.BuildTaskList();
	std::cout << "Tasklist creation complete!" << std::endl;

	app.Run();
#else
	// LOL THIS IS WHERE WE HYPOTHETICALLY RUN OUR CHESS CRAP FOR NOW
	// AFTERWARDS, THIS ACTUALLY BECOMES CHESS

	Chess::GameManager gameManager;

	gameManager.SimulateAStupidGame();

	return 0;
#endif
}
