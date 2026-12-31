//////////////////////////////////////////////////////////////////////////////////////
// fmath_vec.cpp - Canine maths: vector constants, and the functions too big to inline.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmath.h"


// Other files copy these constants while the program starts up, so they have to be
// set up before any of the game's own globals.
#pragma warning( disable : 4073 )	// "initializers put in library initialization area"
#pragma init_seg( lib )


const CFVec2 CFVec2::m_Null( 0.0f, 0.0f );
const CFVec2 CFVec2::m_UnitAxisX( 1.0f, 0.0f );
const CFVec2 CFVec2::m_UnitAxisY( 0.0f, 1.0f );

const CFVec3 CFVec3::m_Null( 0.0f, 0.0f, 0.0f );
const CFVec3 CFVec3::m_UnitAxisX( 1.0f, 0.0f, 0.0f );
const CFVec3 CFVec3::m_UnitAxisY( 0.0f, 1.0f, 0.0f );
const CFVec3 CFVec3::m_UnitAxisZ( 0.0f, 0.0f, 1.0f );

const CFVec4 CFVec4::m_Null( 0.0f, 0.0f, 0.0f, 0.0f );
const CFVec4 CFVec4::m_UnitAxisX( 1.0f, 0.0f, 0.0f, 0.0f );
const CFVec4 CFVec4::m_UnitAxisY( 0.0f, 1.0f, 0.0f, 0.0f );
const CFVec4 CFVec4::m_UnitAxisZ( 0.0f, 0.0f, 1.0f, 0.0f );
const CFVec4 CFVec4::m_UnitAxisQ( 0.0f, 0.0f, 0.0f, 1.0f );

const CFVec4A CFVec4A::m_Null( 0.0f );
const CFVec4A CFVec4A::m_NullW1( 0.0f, 0.0f, 0.0f, 1.0f );
const CFVec4A CFVec4A::m_Ones( 1.0f );
const CFVec4A CFVec4A::m_NegOnes( -1.0f );
const CFVec4A CFVec4A::m_NegOnesW0( -1.0f, -1.0f, -1.0f, 0.0f );
const CFVec4A CFVec4A::m_NegOnesW1( -1.0f, -1.0f, -1.0f, 1.0f );
const CFVec4A CFVec4A::m_UnitAxisX( 1.0f, 0.0f, 0.0f, 0.0f );
const CFVec4A CFVec4A::m_UnitAxisY( 0.0f, 1.0f, 0.0f, 0.0f );
const CFVec4A CFVec4A::m_UnitAxisZ( 0.0f, 0.0f, 1.0f, 0.0f );
const CFVec4A CFVec4A::m_UnitAxisW( 0.0f, 0.0f, 0.0f, 1.0f );
const CFVec4A CFVec4A::m_HalfVec( 0.5f );
const CFVec4A CFVec4A::m_NegHalfVec( -0.5f );
const CFVec4A CFVec4A::m_DoubleVec( 2.0f );
const CFVec4A CFVec4A::m_NegDoubleVec( -2.0f );

const CFVec3A CFVec3A::m_Null( 0.0f );
const CFVec3A CFVec3A::m_Ones( 1.0f );
const CFVec3A CFVec3A::m_NegOnes( -1.0f );
const CFVec3A CFVec3A::m_UnitAxisX( 1.0f, 0.0f, 0.0f );
const CFVec3A CFVec3A::m_UnitAxisY( 0.0f, 1.0f, 0.0f );
const CFVec3A CFVec3A::m_UnitAxisZ( 0.0f, 0.0f, 1.0f );
const CFVec3A CFVec3A::m_HalfVec( 0.5f );
const CFVec3A CFVec3A::m_NegHalfVec( -0.5f );
const CFVec3A CFVec3A::m_DoubleVec( 2.0f );
const CFVec3A CFVec3A::m_NegDoubleVec( -2.0f );


// The result of the first component that is not a finite number
static FMathFcheckResult_e _CheckComponents( const f32 *pfVals, int nCount ) {
	for( int i = 0; i < nCount; i++ ) {
		const FMathFcheckResult_e nResult = fmath_Fcheck( pfVals[i] );
		if( nResult != FMATH_FCHECK_RESULT_OK ) {
			return nResult;
		}
	}

	return FMATH_FCHECK_RESULT_OK;
}

FMathFcheckResult_e CFVec4A::FCheck( void ) const { return _CheckComponents( a, 4 ); }

FMathFcheckResult_e CFVec3A::FCheck( void ) const {
	FASSERT( w == 0.0f );
	return _CheckComponents( a, 3 );
}


CFVec3A &CFVec3A::SetUnitRandom( void ) {
	x = fmath_RandomBipolarUnitFloat();
	y = fmath_RandomBipolarUnitFloat();
	z = fmath_RandomBipolarUnitFloat();

	const f32 fMagSq = MagSq();
	if( fMagSq < 0.00001f ) {
		// Too short to tell its direction
		return Set( m_UnitAxisX );
	}

	return Mul( fmath_InvSqrt( fMagSq ) );
}


BOOL CFVec3A::InYawPitchRange( const CFVec3A &vCenter, const CFVec3A &vUp, f32 fYawCos, f32 fPitchCos ) {
	// Neither is exactly a cosine, because the flattened vector is not made unit length
	// again. The limits in the game data were tuned with this test, so it stays.
	CFVec3A Flattened;
	Flattened.ReceivePlanarProjection( *this, vUp );

	return !( Flattened.Dot( vCenter ) < fYawCos || Flattened.Dot( *this ) < fPitchCos );
}
