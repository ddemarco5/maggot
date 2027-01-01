//////////////////////////////////////////////////////////////////////////////////////
// fmath_scalar.h - Canine maths: constants, macros and functions on plain numbers.
//
// The names and the results are Fang2's, so that Canine can stand in for it. The
// code is Canine's own.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_SCALAR_H_
#define _FMATH_SCALAR_H_ 1

#include "fang.h"

#include <emmintrin.h>


//--------------------------------------------------------------------
// Constants
//--------------------------------------------------------------------

#define FMATH_PI				( 3.14159265358979f )
#define FMATH_2PI				( 2.0f * FMATH_PI )
#define FMATH_4PI				( 4.0f * FMATH_PI )
#define FMATH_HALF_PI			( 0.5f * FMATH_PI )
#define FMATH_QUARTER_PI		( 0.25f * FMATH_PI )
#define FMATH_SQRT2				( 1.41421356237310f )

#define FMATH_POS_EPSILON		( 1.0e-7f )
#define FMATH_MAX_FLOAT			( 1.0e30f )


//--------------------------------------------------------------------
// Macros
//
// These work on any number type, and may evaluate an argument twice.
//--------------------------------------------------------------------

// Units
#define FMATH_DEG2RAD( fDegrees )		( (fDegrees) * ( FMATH_PI / 180.0f ) )
#define FMATH_RAD2DEG( fRadians )		( (fRadians) * ( 180.0f / FMATH_PI ) )
#define FMATH_FEET2METERS( fFeet )		( (fFeet) * 0.3048f )

// Arithmetic
#define FMATH_SQUARE( n )				( (n) * (n) )
#define FMATH_CUBE( n )					( (n) * (n) * (n) )
#define FMATH_FABS( f )					fmath_Abs( f )
#define FMATH_FSIGN( f )				( (f) >= 0.0f ? 1.0f : -1.0f )
#define FMATH_FSAMESIGN( fA, fB )		fmath_SameSign( (fA), (fB) )
#define FMATH_FSWAP( fA, fB )			{ fmath_Swap( (fA), (fB) ); }

// Blends from fFrom, at 0, to fTo, at 1.
#define FMATH_FPOT( fUnit, fFrom, fTo )	( (fUnit) * (fTo) + ( 1.0f - (fUnit) ) * (fFrom) )

// Comparisons
#define FMATH_MIN( a, b )				( (a) < (b) ? (a) : (b) )
#define FMATH_MAX( a, b )				( (a) > (b) ? (a) : (b) )
#define FMATH_MAX3( a, b, c )			FMATH_MAX( FMATH_MAX( a, b ), c )
#define FMATH_IS_CLOSE_TO_ZERO( f )		( (f) > -FMATH_POS_EPSILON && (f) < FMATH_POS_EPSILON )
#define FMATH_IS_UNIT_FLOAT( f )		( (f) >= 0.0f && (f) <= 1.0f )
#define FMATH_IS_BIPOLAR_UNIT_FLOAT( f )	( (f) >= -1.0f && (f) <= 1.0f )

// These change their first argument. They are blocks and not expressions, because
// some callers leave out the semicolon.
#define FMATH_CLAMPMIN( n, nMin )		{ if( (n) < (nMin) ) { (n) = (nMin); } }
#define FMATH_CLAMPMAX( n, nMax )		{ if( (n) > (nMax) ) { (n) = (nMax); } }
#define FMATH_CLAMP( n, nMin, nMax )	{ if( (n) < (nMin) ) { (n) = (nMin); } else if( (n) > (nMax) ) { (n) = (nMax); } }
#define FMATH_CLAMP_MIN0( f )			FMATH_CLAMPMIN( f, 0.0f )
#define FMATH_CLAMP_MAX1( f )			FMATH_CLAMPMAX( f, 1.0f )
#define FMATH_CLAMP_UNIT_FLOAT( f )		FMATH_CLAMP( f, 0.0f, 1.0f )

// The bipolar ones limit the distance from zero and keep the sign.
#define FMATH_BIPOLAR_CLAMPMIN( n, nMin )	{ if( (n) < 0 ) { FMATH_CLAMPMAX( n, -(nMin) ) } else { FMATH_CLAMPMIN( n, nMin ) } }
#define FMATH_BIPOLAR_CLAMPMAX( n, nMax )	{ if( (n) < 0 ) { FMATH_CLAMPMIN( n, -(nMax) ) } else { FMATH_CLAMPMAX( n, nMax ) } }

// Bits. FMATH_WRITEBIT takes a mask, not a bit number.
#define FMATH_SETBITMASK( nVar, nMask )		( (nVar) |= (nMask) )
#define FMATH_CLEARBITMASK( nVar, nMask )	( (nVar) &= ~(nMask) )
#define FMATH_SETBIT( nVar, nBit )			FMATH_SETBITMASK( nVar, 1 << (nBit) )
#define FMATH_CLEARBIT( nVar, nBit )		FMATH_CLEARBITMASK( nVar, 1 << (nBit) )
#define FMATH_WRITEBIT( bSet, nVar, nMask )	{ if( bSet ) { FMATH_SETBITMASK( nVar, nMask ); } else { FMATH_CLEARBITMASK( nVar, nMask ); } }

// nAlign must be a power of two. The ?: only makes it as wide as nAddress. Without that, a 32-bit
// nAlign would clear the upper half of a 64-bit address.
#define FMATH_BYTE_ALIGN_DOWN( nAddress, nAlign )	( (nAddress) & ~( ( 1 ? (nAlign) : (nAddress) ) - 1 ) )
#define FMATH_BYTE_ALIGN_UP( nAddress, nAlign )		FMATH_BYTE_ALIGN_DOWN( (nAddress) + (nAlign) - 1, nAlign )


//--------------------------------------------------------------------
// Checking for infinities and NaNs
//--------------------------------------------------------------------

typedef enum {
	FMATH_FCHECK_RESULT_OK = 0,
	FMATH_FCHECK_RESULT_SNAN,
	FMATH_FCHECK_RESULT_QNAN,
	FMATH_FCHECK_RESULT_INF,
	FMATH_FCHECK_RESULT_NINF,

	FMATH_FCHECK_RESULT_COUNT
} FMathFcheckResult_e;

extern FMathFcheckResult_e fmath_Fcheck( f32 fVal );

#if FANG_DEBUG_BUILD || FANG_TEST_BUILD
	#define FMATH_DEBUG_FCHECK( fVal )			FASSERT( fmath_Fcheck( fVal ) == FMATH_FCHECK_RESULT_OK )
	#define FMATH_CLASS_DEBUG_FCHECK( rObject )	FASSERT( (rObject).FCheck() == FMATH_FCHECK_RESULT_OK )
#else
	#define FMATH_DEBUG_FCHECK( fVal )
	#define FMATH_CLASS_DEBUG_FCHECK( rObject )
#endif


//--------------------------------------------------------------------
// Bits of a float, sign, swap
//--------------------------------------------------------------------

FINLINE u32 fmath_FloatBits( f32 fVal ) { return (u32)_mm_cvtsi128_si32( _mm_castps_si128( _mm_set_ss( fVal ) ) ); }
FINLINE f32 fmath_BitsToFloat( u32 nBits ) { return _mm_cvtss_f32( _mm_castsi128_ps( _mm_cvtsi32_si128( (int)nBits ) ) ); }

FINLINE f32 fmath_Abs( f32 fVal ) { return fmath_BitsToFloat( fmath_FloatBits( fVal ) & 0x7fffffff ); }
FINLINE s32 fmath_Abs( s32 nVal ) { return nVal < 0 ? -nVal : nVal; }

// Goes by the sign bit, so 0.0f and -0.0f have different signs.
FINLINE BOOL fmath_SameSign( f32 fA, f32 fB ) { return ( ( fmath_FloatBits( fA ) ^ fmath_FloatBits( fB ) ) >> 31 ) == 0; }

FINLINE void fmath_Swap( f32 &rfA, f32 &rfB ) {
	const f32 fOldA = rfA;
	rfA = rfB;
	rfB = fOldA;
}


//--------------------------------------------------------------------
// Roots and division
//
// The plain versions are the CPU's fast estimates, good to about 1 part in 3000.
// The Acu versions are exact to the last bit or so.
//--------------------------------------------------------------------

FINLINE f32 fmath_Inv( f32 fVal ) {
	FASSERT( fVal != 0.0f );
	const f32 fResult = _mm_cvtss_f32( _mm_rcp_ss( _mm_set_ss( fVal ) ) );
	FMATH_DEBUG_FCHECK( fResult );
	return fResult;
}

FINLINE f32 fmath_Div( f32 fNumerator, f32 fDenominator ) {
	FASSERT( fDenominator != 0.0f );
	const f32 fResult = _mm_cvtss_f32( _mm_rcp_ss( _mm_set_ss( fDenominator ) ) ) * fNumerator;
	FMATH_DEBUG_FCHECK( fResult );
	return fResult;
}

FINLINE f32 fmath_InvSqrt( f32 fVal ) {
	FASSERT_POS_FLOAT( fVal );
	const f32 fResult = _mm_cvtss_f32( _mm_rsqrt_ss( _mm_set_ss( fVal ) ) );
	FMATH_DEBUG_FCHECK( fResult );
	return fResult;
}

FINLINE f32 fmath_Sqrt( f32 fVal ) {
	FASSERT_POS_FLOAT( fVal );
	const f32 fResult = _mm_cvtss_f32( _mm_rcp_ss( _mm_rsqrt_ss( _mm_set_ss( fVal ) ) ) );
	FMATH_DEBUG_FCHECK( fResult );
	return fResult;
}

FINLINE f32 fmath_AcuSqrt( f32 fVal ) {
	FASSERT_POS_FLOAT( fVal );
	const f32 fResult = _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( fVal ) ) );
	FMATH_DEBUG_FCHECK( fResult );
	return fResult;
}

FINLINE f32 fmath_AcuInvSqrt( f32 fVal ) { return 1.0f / fmath_AcuSqrt( fVal ); }

// The remainder of a division. It has the sign of fNumerator.
extern f32 fmath_Fmod( f32 fNumerator, f32 fDenominator );

// fUnitBase to the power of fExp, for bases from 0 to 1. The second version takes
// the exponent as fExp*fExp and fExp*fExp - fExp.
extern f32 fmath_ApproxUnitPow( f32 fUnitBase, f32 fExp );
FINLINE f32 fmath_ApproxUnitPow( f32 fUnitBase, f32 fExp2, f32 fExp2MinusExp ) { return fmath_ApproxUnitPow( fUnitBase, fExp2 - fExp2MinusExp ); }


//--------------------------------------------------------------------
// Trigonometry, in radians
//--------------------------------------------------------------------

extern f32 fmath_Sin( f32 fAngle );
extern f32 fmath_Cos( f32 fAngle );

// The angle of the point (fDenominatorX, fNumeratorY), from -PI to PI.
extern f32 fmath_Atan( f32 fNumeratorY, f32 fDenominatorX );

// Takes values beyond -1 and 1 as -1 and 1.
extern f32 fmath_InvCos( f32 fUnitBipolar );

// Work in 64-bit precision before rounding.
extern f32 fmath_AcuSin( f32 fAngle );
extern f32 fmath_AcuCos( f32 fAngle );

FINLINE void fmath_SinCos( f32 fAngle, f32 *pfSin, f32 *pfCos ) { *pfSin = fmath_Sin( fAngle ); *pfCos = fmath_Cos( fAngle ); }
FINLINE void fmath_AcuSinCos( f32 fAngle, f32 *pfSin, f32 *pfCos ) { *pfSin = fmath_AcuSin( fAngle ); *pfCos = fmath_AcuCos( fAngle ); }

// The Positive versions go from 0 to 1 instead of -1 to 1.
FINLINE f32 fmath_BipolarToUnit( f32 fBipolar ) { return 0.5f + 0.5f * fBipolar; }

FINLINE f32 fmath_PositiveSin( f32 fAngle ) { return fmath_BipolarToUnit( fmath_Sin( fAngle ) ); }
FINLINE f32 fmath_PositiveCos( f32 fAngle ) { return fmath_BipolarToUnit( fmath_Cos( fAngle ) ); }
FINLINE void fmath_PositiveSinCos( f32 fAngle, f32 *pfSin, f32 *pfCos ) { *pfSin = fmath_PositiveSin( fAngle ); *pfCos = fmath_PositiveCos( fAngle ); }

FINLINE f32 fmath_AcuPositiveSin( f32 fAngle ) { return fmath_BipolarToUnit( fmath_AcuSin( fAngle ) ); }
FINLINE f32 fmath_AcuPositiveCos( f32 fAngle ) { return fmath_BipolarToUnit( fmath_AcuCos( fAngle ) ); }
FINLINE void fmath_AcuPositiveSinCos( f32 fAngle, f32 *pfSin, f32 *pfCos ) { *pfSin = fmath_AcuPositiveSin( fAngle ); *pfCos = fmath_AcuPositiveCos( fAngle ); }

// Eases in and out: 0 gives 0, 1 gives 1, flat at both ends.
FINLINE f32 fmath_UnitLinearToSCurve( f32 fUnitVal ) { return fmath_PositiveCos( FMATH_PI * ( 1.0f + fUnitVal ) ); }

// Turns the pair (rfA, rfB) by an angle, from the A axis towards the B axis. All of
// the vector and matrix rotations are this on two of their components.
FINLINE void fmath_RotatePair( f32 &rfA, f32 &rfB, f32 fSin, f32 fCos ) {
	const f32 fA = rfA, fB = rfB;
	rfA = fA * fCos - fB * fSin;
	rfB = fA * fSin + fB * fCos;
}


//--------------------------------------------------------------------
// Float to integer, rounding to the nearest. A cast rounds towards zero.
//--------------------------------------------------------------------

FINLINE s32 fmath_FloatToS32( f32 fVal ) {
	FMATH_DEBUG_FCHECK( fVal );
	FASSERT( fVal > -2130706432.0f && fVal < 2130706432.0f );
	return _mm_cvtss_si32( _mm_set_ss( fVal ) );
}

// Gives 0x80000000 for anything that does not fit in an s32, as Fang2 did.
FINLINE u32 fmath_FloatToU32( f32 fVal ) {
	FMATH_DEBUG_FCHECK( fVal );
	FASSERT( fVal >= 0.0f && fVal < 4278190080.0f );
	return (u32)_mm_cvtss_si32( _mm_set_ss( fVal ) );
}


//--------------------------------------------------------------------
// Integers and bits
//--------------------------------------------------------------------

extern s32 fmath_Log2( u32 nVal );					// Rounded down. 0 gives 0
extern u32 fmath_CountBits( u32 nVal );				// How many bits are set
extern u32 fmath_FindFirstSetBit( u32 nVal );		// Number of the lowest set bit. 0 gives 32
extern u32 fmath_FindPrevPowerOf2( u32 nVal );		// The largest power of two that is not above nVal. 0 gives 0
extern u32 fmath_FindNextPowerOf2( u32 nVal );		// The smallest power of two above nVal, or 0 if it needs more than 32 bits

FINLINE u32 fmath_LowestBitMask( u32 nVal ) { return nVal & ( 0u - nVal ); }

FINLINE BOOL fmath_IsPowerOf2( u32 nVal, BOOL bConsiderZeroAPowerOfTwo ) {
	return nVal ? fmath_LowestBitMask( nVal ) == nVal : bConsiderZeroAPowerOfTwo;
}

// nNumerator modulo nDenominator. The result is never negative.
extern u32 fmath_ExtendedMod( s32 nNumerator, u32 nDenominator );

// Continues the CRC-32 in nCrc over nDataSize more bytes. Start with 0.
extern u32 fmath_Crc32( u32 nCrc, const u8 *pnData, u32 nDataSize );


//--------------------------------------------------------------------
// Tables
//
// Reads a table at a fractional index, blending the two nearest entries. An index
// off either end gives the entry at that end.
//--------------------------------------------------------------------

extern u32 fmath_TableLookup_u32( const u32 *pnTable, f32 fIndex, int nTableEntries );
extern s32 fmath_TableLookup_s32( const s32 *pnTable, f32 fIndex, int nTableEntries );
extern f32 fmath_TableLookup_f32( const f32 *pfTable, f32 fIndex, int nTableEntries );


#endif
