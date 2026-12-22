#include <iostream>

#include "WinInclude.h"
#include "MinimalDXApp.h"
#include "Settings.h"
#include <iostream>

int main()
{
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
}
