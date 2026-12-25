#pragma once
namespace Chess
{
	
const int boardLength = 8;

struct Position
{
	int x;
	int y;
};

inline int PositionToId( const Position& position ) // WHY???? Linker issue now!!!
{
	if ( position.x < 0 || position.x >= boardLength 
		|| position.y < 0 || position.y >= boardLength )
	{
		return -1;
	}

	return position.y * boardLength + position.x;
}

inline Position IdToPosition( int boardPositionId )
{
	if ( boardPositionId < 0 || boardPositionId >= ( boardLength * boardLength ) )
	{
		return { -1, -1 };
	}

	return { boardPositionId % boardLength, boardPositionId / boardLength };
}

}