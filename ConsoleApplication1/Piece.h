#pragma once
#include "Moves.h"
#include "ChessCommon.h"
#include <vector>

namespace Chess
{
	class Board;

	enum PieceType
	{
		PawnType,
		None,
	};

	class Piece
	{
	protected:
		int movesMade = 0;

		Position position;
		bool isAlive = true;

	public:
		bool isWhite;
		PieceType pieceType = None;
		char charName = '*';

		// default constructor should not exist if this is meant to be an interface C++ class
		Position& GetPosition() { return this->position; };
		
		virtual ~Piece() = default;
		virtual std::vector<Chess::Move*> MakeMove( Board* board ) = 0;

		Piece( Position position, bool isWhite, PieceType pieceType, char charName ) : 
			position( position ), isWhite( isWhite ), pieceType( pieceType ), charName( charName ) {};
	};

	class Pawn : public Piece {
	public:
		// Lessons noted so far:
		// derived classes don't have a default constructor, you have to build that shit yourself
		// if you want to iniitialize a base class member, it has to be done from the base class constructor or via setter, thanks C++
		Pawn( Position position, bool isWhite ) : 
			Piece( position, isWhite, PieceType::PawnType, isWhite ? 'p' : 'b' ) {};

		std::vector<Chess::Move*> MakeMove( Board* board ) override;
	};
}