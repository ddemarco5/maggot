//////////////////////////////////////////////////////////////////////////////////////
// fdisc_aigraph.cpp - Canine description of a level's path data (.gt) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_aigraph.h"

#include <algorithm>
#include <cstring>
#include <span>


namespace {

// Only for a vert that is used.
std::span<const FDiscAiEdge> GetEdges( const FDiscAiVert &Vert ) {
	return std::span( Vert.aEdges, Vert.nEdges );
}

}


bool fdisc_ReadAiGraph( const FDiscView &File, FDiscAiGraph &Graph ) {
	Graph = {};

	const auto *pHeader = File.Get<FDiscAiGraphHeader>( 0 );
	if( !pHeader ) {
		return false;
	}

	const size_t nPoisOffset = sizeof( FDiscAiGraphHeader ) + pHeader->nVerts * sizeof( FDiscAiVert );
	const size_t nNamesOffset = nPoisOffset + pHeader->nPois * sizeof( FDiscAiPoi ) + pHeader->nHazardNames * sizeof( uint32_t );

	const auto *pVerts = File.GetArray<FDiscAiVert>( sizeof( FDiscAiGraphHeader ), pHeader->nVerts );
	const auto *pPois = File.GetArray<FDiscAiPoi>( nPoisOffset, pHeader->nPois );
	const auto *pszNames = File.GetArray<char>( nNamesOffset, 0 );
	if( !pVerts || !pPois || !pszNames ) {
		return false;
	}

	const std::span Verts( pVerts, pHeader->nVerts );
	const auto IsUsed = [&]( uint32_t nVert ) {
		return nVert < Verts.size() && Verts[nVert].nEdges != FDISC_AIGRAPH_FREE_VERT;
	};

	if( std::ranges::any_of( Verts, []( const FDiscAiVert &Vert ) {
			return Vert.nEdges > FDISC_AIGRAPH_EDGES_PER_VERT && Vert.nEdges != FDISC_AIGRAPH_FREE_VERT; } ) ) {
		return false;
	}

	for( uint32_t i = 0; i < Verts.size(); i++ ) {
		if( !IsUsed( i ) ) {
			continue;
		}

		for( const FDiscAiEdge &Edge : GetEdges( Verts[i] ) ) {
			// The search for the shortest path may never end if an edge doesn't add to it.
			if( Edge.nToVert == 0 || !IsUsed( Edge.nToVert ) || !( Edge.fLength > 0.0f ) ) {
				return false;
			}

			// The game counts on a way back.
			if( std::ranges::find( GetEdges( Verts[Edge.nToVert] ), i, &FDiscAiEdge::nToVert ) == GetEdges( Verts[Edge.nToVert] ).end() ) {
				return false;
			}
		}
	}

	for( const FDiscAiPoi &Poi : std::span( pPois, pHeader->nPois ) ) {
		if( Poi.nFlags & FDISC_AIGRAPH_FREE_POI ) {
			continue;
		}

		const uint32_t nVert = Poi.nOwner & 0xfff;
		const uint32_t nEdge = ( Poi.nOwner >> 12 ) & 7;
		if( !IsUsed( nVert ) || ( ( Poi.nOwner & 0x8000 ) && nEdge >= Verts[nVert].nEdges ) ) {
			return false;
		}
	}

	const char *pszEnd = pszNames + ( File.GetBytes() - nNamesOffset );
	const char *pszName = pszNames;
	for( uint32_t i = 0; i < pHeader->nHazardNames; i++ ) {
		const char *pszZero = (const char *)std::memchr( pszName, 0, pszEnd - pszName );
		if( !pszZero ) {
			return false;
		}
		pszName = pszZero + 1;
	}

	Graph = { pHeader, pVerts, pPois, pszNames };
	return true;
}
