#include "Player.h"

namespace Chess
{

Player::Player( bool isWhite ) : isWhite( isWhite )
{
	// Initialize all pieces
	
	// Note: boardLength must be >= 4!!!
	int sideStartingRow = isWhite ? 1 : boardLength - 2;

	// Assign pawns
	for ( int i = 0; i < boardLength; i++ )
	{
		Position t = { i, sideStartingRow };
		Pawn newPawn( t, isWhite );

		pieces.push_back( std::make_unique<Pawn>( newPawn ) );
	}

	return;
}

}