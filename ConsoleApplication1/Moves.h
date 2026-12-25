#pragma once
namespace Chess
{
	class Piece;

	struct Move
	{
		Piece* source = nullptr;
	};

	struct AdvanceMove : public Move
	{
		int dirX;
		int dirY;

		AdvanceMove( int dirX, int dirY ) : Move(), dirX( dirX ), dirY( dirY ) {};
	};

	struct TakeMove : public Move
	{
		Piece* victim;

		TakeMove( Piece* victim ) : Move(), victim( victim ) {};
	};
}