#pragma once
#include <vector>
#include <memory>

#include "Piece.h"

namespace Chess
{

class Player
{
private:
	// not sure how I'll construct this to automatically populate the pieces (8 pawns, 2 rooks, 2 bishops, 2 knights, 1 queen, 1 king)
	std::vector<std::unique_ptr<Piece>> pieces;
	Piece* king = nullptr;
	bool isWhite = false;

public:
	// had to make this a unique ptr vector because apparently at compile time it will
	// try to basically make this allocate, but Piece is a pure abstract class (interface), so
	// it can't really define a size at compile time
	// which then begs the question... how big is a vector at compile time?
	// it don't matter tho if we make this a bunch of unique ptrs... which work... I guess..
	std::vector<std::unique_ptr<Piece>>& GetPieces() { return this->pieces; };
	Player( bool isWhite );
};

}