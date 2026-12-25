#include "Chess.h"
#include <iostream>

namespace Chess
{

void Chess::GameManager::SimulateAStupidGame()
{
	// First create our players
	// Then create our board
	// Then finally run the game... which for me is just the opening right now for simplciity
	
	// thought experiment: how many unique pieces are there in chess?
	// pawn, rook, knight, bishop, queen, king
	// 6 unique pieces in total... so you could in theory represent the game-state using a 64-length string
	// 1 byte can store all piece types, so we just need 64 bytes to compress everythings
	
	// Print the BOARD!!!!
	for ( int i = boardLength - 1; i >= 0; i-- )
	{
		for ( int j = 0; j < boardLength; j++ )
		{
			int idx = ( i * boardLength + j );
			Piece* piece = board.GetPiece( idx );

			char outChar = '*';

			if ( piece )
			{
				outChar = piece->charName;
			}

			std::cout << outChar << " ";
		}
		std::cout << std::endl;
	}
}

}