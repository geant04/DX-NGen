#include <iostream>

#include "WinInclude.h"
#include "MinimalDXApp.h"
#include "Settings.h"
#include <iostream>

// Messy chrono timing code
#include <chrono>

int main()
{
	HINSTANCE hInstance = GetModuleHandle( nullptr );
	int nCmdShow = SW_SHOW;

	MinimalDXApp app;
	GlobalSettings globalSettings = {};

	auto now = [] { return std::chrono::steady_clock::now(); };
	auto ms = [] ( auto end, auto start ) { return std::chrono::duration<double, std::milli>( end - start ).count(); };

	app.CreateDisplayWindow( hInstance, nCmdShow );

	auto t0 = now();
	app.InitializeDX( globalSettings );

	auto t1 = now();
	app.BuildTaskList();

	auto t2 = now();

	std::cout << "InitializeDX: " << ms( t1, t0 ) << "ms\n"
			  << "BuildTaskList: " << ms( t2, t1 ) << "ms\n";

	app.Run();
}
