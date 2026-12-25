#pragma once
#include <string>
#include <vector>
#include <memory>

#include "Board.h"
#include "Player.h"

namespace Chess
{	
	class GameManager
	{
		Player blackPlayer;
		Player whitePlayer;

		Player* currentPlayer;
		
		Board board;
	
	public:
		GameManager() : blackPlayer( false ), whitePlayer( true ),
			board( &whitePlayer, &blackPlayer ), currentPlayer( &whitePlayer )
		{
		};

		void SimulateAStupidGame();
	};
}