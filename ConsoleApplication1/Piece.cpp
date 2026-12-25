#include "Chess.h"
#include "Piece.h"

namespace Chess
{

std::vector<Chess::Move*> Pawn::MakeMove( Board* board )
{
	std::vector<Move*> availableMoves = {};

	bool isObstructedByInfrontByOne = false;
	bool isObstructedByInfrontByTwo = false;

	if ( !isObstructedByInfrontByOne )
	{
		availableMoves.push_back( std::make_unique<AdvanceMove>( 0, 1 ).get() );

		if ( movesMade == 0 && isObstructedByInfrontByTwo )
		{
			availableMoves.push_back( std::make_unique<AdvanceMove>( 0, 2 ).get() );
		}
	}

	Piece* leftDiagonalPiece = nullptr;
	if ( leftDiagonalPiece && ( leftDiagonalPiece->isWhite && !this->isWhite ) )
	{
		availableMoves.push_back( std::make_unique<TakeMove>( leftDiagonalPiece ).get() );
	}

	Piece* rightDiagonalPiece = nullptr;
	if ( rightDiagonalPiece && ( rightDiagonalPiece->isWhite && !this->isWhite ) )
	{
		availableMoves.push_back( std::make_unique<TakeMove>( rightDiagonalPiece ).get() );
	}

	++movesMade;
	return availableMoves;
}

}