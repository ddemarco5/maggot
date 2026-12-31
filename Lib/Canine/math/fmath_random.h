//////////////////////////////////////////////////////////////////////////////////////
// fmath_random.h - Canine maths: random numbers, directions and points.
//
// The generator itself is still Fang2's fmath_rand.cpp. The order in which these
// functions draw from it must not change, or every random result in the game does.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_RANDOM_H_
#define _FMATH_RANDOM_H_ 1

#include "fang.h"
#include "fmath_scalar.h"
#include "fmath_vec.h"
#include "fmath_mtx.h"


// The generator
extern u32 fmath_GenRandInt32( void );
extern f32 fmath_GenRandFloat( void );
extern f32 fmath_GenRandFloatLessThanOne( void );

extern void fmath_SetRandomSeed( u32 nNewSeed );


//--------------------------------------------------------------------
// Numbers
//--------------------------------------------------------------------

FINLINE u32 fmath_RandomInt32( void ) { return fmath_GenRandInt32(); }
FINLINE u32 fmath_RandomInt24( void ) { return fmath_GenRandInt32() & 0x00ffffff; }
FINLINE u16 fmath_RandomInt16( void ) { return (u16)fmath_GenRandInt32(); }

// 0 to 1, with and without 1 itself
FINLINE f32 fmath_RandomFloat( void ) { return fmath_GenRandFloat(); }
FINLINE f32 fmath_RandomUnitFloatLessThan1( void ) { return fmath_GenRandFloatLessThanOne(); }

// fMin to fMax
FINLINE f32 fmath_RandomFloatRange( f32 fMin, f32 fMax ) {
	const f32 fUnit = fmath_RandomFloat();
	return FMATH_FPOT( fUnit, fMin, fMax );
}

// -1 to 1
FINLINE f32 fmath_RandomBipolarUnitFloat( void ) { return 2.0f * fmath_RandomFloat() - 1.0f; }

// -1 to 1, but never closer to 0 than fPosGap. Draws from a range that is shorter
// by the width of the gap, then moves the part below the gap down past it.
FINLINE f32 fmath_RandomBipolarUnitFloatWithGap( f32 fPosGap ) {
	FASSERT( FMATH_IS_UNIT_FLOAT( fPosGap ) );
	const f32 fGapWidth = 2.0f * fPosGap;
	const f32 fRandom = fmath_RandomFloatRange( fGapWidth - 1.0f, 1.0f );
	return fRandom < fPosGap ? fRandom - fGapWidth : fRandom;
}

// 0 to nChoice-1
FINLINE u32 fmath_RandomChoice( u32 nChoice ) {
	FASSERT( nChoice <= 0xffff );
	return ( fmath_RandomInt16() * nChoice ) >> 16;
}

// nMin to nMax, both included
FINLINE s32 fmath_RandomRange( s32 nMin, s32 nMax ) {
	FASSERT( nMin <= nMax );
	const f32 fCount = (f32)( nMax - nMin + 1 );
	return nMin + (s32)( fCount * fmath_RandomUnitFloatLessThan1() );
}

// TRUE this often: 0 is never, 1 is always
FINLINE BOOL fmath_RandomChance( f32 fChanceOfSuccess ) {
	FASSERT( FMATH_IS_UNIT_FLOAT( fChanceOfSuccess ) );
	return fmath_RandomFloat() < fChanceOfSuccess;
}


//--------------------------------------------------------------------
// Directions
//--------------------------------------------------------------------

// Nudges a unit vector in a random direction. 0 leaves it as it is.
FINLINE void fmath_ScatterUnitVec( CFVec3A *pDestUnitVec, const CFVec3A *pSrcUnitVec, f32 fScatterFactor ) {
	for( int i = 0; i < 3; i++ ) {
		pDestUnitVec->a[i] = pSrcUnitVec->a[i] + fScatterFactor * fmath_RandomBipolarUnitFloat();
	}
	pDestUnitVec->Unitize();
}

FINLINE void fmath_ScatterUnitVec( CFVec3A *pUnitVec, f32 fScatterFactor ) { fmath_ScatterUnitVec( pUnitVec, pUnitVec, fScatterFactor ); }


//--------------------------------------------------------------------
// Points in and on shapes
//
// All of them are centred on the origin, or start there, and point along +Y. The
// Transformed versions then take the point through a matrix. Points on spheres crowd
// towards the poles.
//--------------------------------------------------------------------

// A point fRadInner to fRadOuter from the origin, at most fMaxPhi away from +Y
FINLINE void fmath_RandomPointInSphericalSector( CFVec3A &rDest, f32 fRadInner, f32 fRadOuter, f32 fMaxPhi ) {
	f32 fSinTheta, fCosTheta, fSinPhi, fCosPhi;
	fmath_SinCos( fmath_RandomFloatRange( 0.0f, FMATH_2PI ), &fSinTheta, &fCosTheta );
	fmath_SinCos( fmath_RandomFloatRange( 0.0f, fMaxPhi ), &fSinPhi, &fCosPhi );

	rDest.Set( fSinPhi * fSinTheta, fCosPhi, fSinPhi * fCosTheta );
	rDest.Mul( fmath_RandomFloatRange( fRadInner, fRadOuter ) );
}

FINLINE void fmath_RandomDir( CFVec3A &rDest, f32 fRadInner, f32 fRadOuter, f32 fMaxPhi ) {
	fmath_RandomPointInSphericalSector( rDest, fRadInner, fRadOuter, fMaxPhi );
}

// Despite the name, the point is always on the surface, as it was in Fang2.
FINLINE void fmath_RandomPointInSphere( CFVec3A &rDest, f32 fRadius ) {
	fmath_RandomPointInSphericalSector( rDest, fRadius, fRadius, FMATH_2PI );
}

FINLINE void fmath_RandomPointInBox( CFVec3A &rDest, f32 fHalfSpanX, f32 fHalfSpanY, f32 fHalfSpanZ ) {
	rDest.x = fHalfSpanX * fmath_RandomBipolarUnitFloat();
	rDest.y = fHalfSpanY * fmath_RandomBipolarUnitFloat();
	rDest.z = fHalfSpanZ * fmath_RandomBipolarUnitFloat();
}

// From the origin along +Z
FINLINE void fmath_RandomPointOnLineSeg( CFVec3A &rDest, f32 fLength ) {
	rDest.Set( 0.0f, 0.0f, fLength * fmath_RandomFloat() );
}

// On the curved surface
FINLINE void fmath_RandomPointInCylinder( CFVec3A &rDest, f32 fRadius, f32 fHeight ) {
	f32 fSin, fCos;
	fmath_SinCos( FMATH_2PI * fmath_RandomFloat(), &fSin, &fCos );
	rDest.Set( fRadius * fCos, fHeight * fmath_RandomFloat(), fRadius * fSin );
}

FINLINE void fmath_RandomPointInSphericalSectorTransformed( CFVec3A &rDest, f32 fRadInner, f32 fRadOuter, f32 fMaxPhi, CFMtx43A &rMtx ) {
	fmath_RandomPointInSphericalSector( rDest, fRadInner, fRadOuter, fMaxPhi );
	rMtx.MulPoint( rDest );
}

FINLINE void fmath_RandomDirTransformed( CFVec3A &rDest, f32 fRadInner, f32 fRadOuter, f32 fMaxPhi, CFMtx43A &rMtx ) {
	fmath_RandomDir( rDest, fRadInner, fRadOuter, fMaxPhi );
	rMtx.MulDir( rDest );
}

FINLINE void fmath_RandomPointInSphereTransformed( CFVec3A &rDest, f32 fRadius, CFMtx43A &rMtx ) {
	fmath_RandomPointInSphere( rDest, fRadius );
	rMtx.MulPoint( rDest );
}

FINLINE void fmath_RandomPointInBoxTransformed( CFVec3A &rDest, f32 fHalfSpanX, f32 fHalfSpanY, f32 fHalfSpanZ, CFMtx43A &rMtx ) {
	fmath_RandomPointInBox( rDest, fHalfSpanX, fHalfSpanY, fHalfSpanZ );
	rMtx.MulPoint( rDest );
}

FINLINE void fmath_RandomPointOnLineSegTransformed( CFVec3A &rDest, f32 fLength, CFMtx43A &rMtx ) {
	fmath_RandomPointOnLineSeg( rDest, fLength );
	rMtx.MulPoint( rDest );
}

FINLINE void fmath_RandomPointInCylinderTransformed( CFVec3A &rDest, f32 fRadius, f32 fHeight, CFMtx43A &rMtx ) {
	fmath_RandomPointInCylinder( rDest, fRadius, fHeight );
	rMtx.MulPoint( rDest );
}


#endif
