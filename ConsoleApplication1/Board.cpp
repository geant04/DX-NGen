#include "Board.h"
#include "Player.h"

namespace Chess
{

void Board::SetPiece( int id, Piece* piece ) 
{ 
	if ( id < 0 || id >= totalPieces )
	{
		return;
	}

	pieces[id] = piece;
}

Piece* Board::GetPiece( int id )
{
	if ( id < 0 || id >= totalPieces )
	{
		return nullptr;
	}

	return pieces[id];
}

void Board::PopulateChessBoardByPlayer( Chess::Board* board, Chess::Player* player )
{
	// A further optimization would be to allocate all the pieces in contiguous memory (2*n) so that we can loop through them
	// i'd have to do a tiny bit of analysis to see how this works out in its entirety in terms of cache access/coalescence
	for ( const auto& piece : player->GetPieces() )
	{
		int positionId = Chess::PositionToId( piece->GetPosition() );
		board->SetPiece( positionId, piece.get() );
	}
}


void Board::InitializeInitialBoard( Chess::Player* whitePlayer, Chess::Player* blackPlayer )
{
	PopulateChessBoardByPlayer( this, whitePlayer );
	PopulateChessBoardByPlayer( this, blackPlayer );
}

}