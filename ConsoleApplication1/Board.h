#pragma once

#include "ChessCommon.h"

namespace Chess
{

class Piece;
class Player;

class Board
{
private:
	const int totalPieces = boardLength * boardLength;
	Piece* pieces[64];
	
	void PopulateChessBoardByPlayer( Chess::Board* board, Chess::Player* player );

public:
	void SetPiece( int id, Piece* piece );
	Piece* GetPiece( int id );

	void InitializeInitialBoard( Player* whitePlayer, Player* blackPlayer );

	Board( Player* whitePlayer, Player* blackPlayer ) { InitializeInitialBoard( whitePlayer, blackPlayer ); };
};

}