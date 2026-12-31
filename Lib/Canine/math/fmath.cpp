//////////////////////////////////////////////////////////////////////////////////////
// fmath.cpp - Canine maths: startup, and the functions that use the standard library.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmath.h"

#include <array>
#include <bit>
#include <cmath>


extern void fmath_RandomInit( void );	// fmath_rand.cpp, in Fang2

static BOOL _bModuleStarted = FALSE;


BOOL fmath_ModuleStartup( void ) {
	FASSERT( !_bModuleStarted );

	fmath_RandomInit();
	_bModuleStarted = TRUE;

	return TRUE;
}

void fmath_ModuleShutdown( void ) {
	FASSERT( _bModuleStarted );

	_bModuleStarted = FALSE;
}

// Fang2 ignored the seed too: every run draws the same numbers.
void fmath_SetRandomSeed( u32 nNewSeed ) {
	FASSERT( _bModuleStarted );
}


FMathFcheckResult_e fmath_Fcheck( f32 fVal ) {
	switch( std::fpclassify( fVal ) ) {
	case FP_INFINITE:
		return std::signbit( fVal ) ? FMATH_FCHECK_RESULT_NINF : FMATH_FCHECK_RESULT_INF;

	case FP_NAN:
		// The top bit of the mantissa marks a quiet NaN
		return ( fmath_FloatBits( fVal ) & 0x00400000 ) ? FMATH_FCHECK_RESULT_QNAN : FMATH_FCHECK_RESULT_SNAN;

	default:
		return FMATH_FCHECK_RESULT_OK;
	}
}


//--------------------------------------------------------------------
// Floating point
//--------------------------------------------------------------------

f32 fmath_Sin( f32 fAngle ) { return std::sin( fAngle ); }
f32 fmath_Cos( f32 fAngle ) { return std::cos( fAngle ); }

f32 fmath_AcuSin( f32 fAngle ) { return (f32)std::sin( (f64)fAngle ); }
f32 fmath_AcuCos( f32 fAngle ) { return (f32)std::cos( (f64)fAngle ); }

f32 fmath_Atan( f32 fNumeratorY, f32 fDenominatorX ) {
	// Adding 0.0f turns -0.0f into 0.0f. atan2 tells them apart, and would give -PI
	// where callers expect PI.
	return std::atan2( fNumeratorY + 0.0f, fDenominatorX + 0.0f );
}

f32 fmath_InvCos( f32 fUnitBipolar ) {
	return std::acos( FMATH_MAX( -1.0f, FMATH_MIN( 1.0f, fUnitBipolar ) ) );
}

f32 fmath_Fmod( f32 fNumerator, f32 fDenominator ) {
	FASSERT( fDenominator != 0.0f );
	return std::fmod( fNumerator, fDenominator );
}

f32 fmath_ApproxUnitPow( f32 fUnitBase, f32 fExp ) { return std::pow( fUnitBase, fExp ); }


//--------------------------------------------------------------------
// Integers
//--------------------------------------------------------------------

s32 fmath_Log2( u32 nVal ) { return nVal ? (s32)std::bit_width( nVal ) - 1 : 0; }
u32 fmath_CountBits( u32 nVal ) { return (u32)std::popcount( nVal ); }
u32 fmath_FindFirstSetBit( u32 nVal ) { return (u32)std::countr_zero( nVal ); }
u32 fmath_FindPrevPowerOf2( u32 nVal ) { return std::bit_floor( nVal ); }

u32 fmath_FindNextPowerOf2( u32 nVal ) {
	const int nBit = std::bit_width( nVal );
	return nBit < 32 ? 1u << nBit : 0;
}

u32 fmath_ExtendedMod( s32 nNumerator, u32 nDenominator ) {
	const s64 nRemainder = (s64)nNumerator % (s64)nDenominator;
	return (u32)( nRemainder < 0 ? nRemainder + nDenominator : nRemainder );
}


// The CRC-32 of zip and PNG files. Entry n is the CRC register after shifting out
// the byte n.
static constexpr std::array<u32, 256> _anCrcTable = [] {
	std::array<u32, 256> anTable{};

	for( u32 nByte = 0; nByte < 256; nByte++ ) {
		u32 nRegister = nByte;
		for( int nBit = 0; nBit < 8; nBit++ ) {
			nRegister = ( nRegister >> 1 ) ^ ( ( nRegister & 1 ) ? 0xedb88320 : 0 );
		}
		anTable[nByte] = nRegister;
	}

	return anTable;
}();

u32 fmath_Crc32( u32 nCrc, const u8 *pnData, u32 nDataSize ) {
	if( pnData == NULL ) {
		return 0;
	}

	u32 nRegister = ~nCrc;
	for( const u8 *pnEnd = pnData + nDataSize; pnData != pnEnd; pnData++ ) {
		nRegister = ( nRegister >> 8 ) ^ _anCrcTable[( nRegister ^ *pnData ) & 0xff];
	}

	return ~nRegister;
}


//--------------------------------------------------------------------
// Tables
//--------------------------------------------------------------------

template< class T >
static T _TableLookup( const T *pTable, f32 fIndex, int nTableEntries ) {
	const int nLast = nTableEntries - 1;

	if( fIndex <= 0.0f ) {
		return pTable[0];
	}
	if( fIndex >= (f32)nLast ) {
		return pTable[nLast];
	}

	const int nIndex = (int)fIndex;
	const f32 fUnit = fIndex - (f32)nIndex;
	return (T)( pTable[nIndex] * ( 1.0f - fUnit ) + pTable[nIndex + 1] * fUnit );
}

u32 fmath_TableLookup_u32( const u32 *pnTable, f32 fIndex, int nTableEntries ) { return _TableLookup( pnTable, fIndex, nTableEntries ); }
s32 fmath_TableLookup_s32( const s32 *pnTable, f32 fIndex, int nTableEntries ) { return _TableLookup( pnTable, fIndex, nTableEntries ); }
f32 fmath_TableLookup_f32( const f32 *pfTable, f32 fIndex, int nTableEntries ) { return _TableLookup( pfTable, fIndex, nTableEntries ); }
