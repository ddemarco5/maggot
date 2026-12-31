//////////////////////////////////////////////////////////////////////////////////////
// fmath_mtx.cpp - Canine maths: matrix constants, and the functions too big to inline.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmath.h"


// Other files copy these constants while the program starts up, so they have to be
// set up before any of the game's own globals.
#pragma warning( disable : 4073 )	// "initializers put in library initialization area"
#pragma init_seg( lib )


#define _IDENTITY_43	1.0f, 0.0f, 0.0f,	0.0f, 1.0f, 0.0f,	0.0f, 0.0f, 1.0f,	0.0f, 0.0f, 0.0f
#define _IDENTITY_44	1.0f, 0.0f, 0.0f, 0.0f,	0.0f, 1.0f, 0.0f, 0.0f,	0.0f, 0.0f, 1.0f, 0.0f,	0.0f, 0.0f, 0.0f, 1.0f

const CFMtx33 CFMtx33::m_IdentityMtx( 1.0f, 0.0f, 0.0f,	0.0f, 1.0f, 0.0f,	0.0f, 0.0f, 1.0f );
const CFMtx43 CFMtx43::m_IdentityMtx( _IDENTITY_43 );
const CFMtx44 CFMtx44::m_IdentityMtx( _IDENTITY_44 );

const CFMtx44A CFMtx44A::m_ZeroMtx( 0.0f, 0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f, 0.0f );
const CFMtx44A CFMtx44A::m_IdentityMtx( _IDENTITY_44 );

const CFMtx43A CFMtx43A::m_ZeroMtx( 0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f,	0.0f, 0.0f, 0.0f );
const CFMtx43A CFMtx43A::m_IdentityMtx( _IDENTITY_43 );

CFMtx43A CFMtx43A::m_Temp( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_Xlat( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_RotX( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_RotY( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_RotZ( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_XlatRotX( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_XlatRotY( _IDENTITY_43 );
CFMtx43A CFMtx43A::m_XlatRotZ( _IDENTITY_43 );


// The axes of one ready-made rotation, at the origin
#define _AXES( XX, XY, XZ, YX, YY, YZ, ZX, ZY, ZZ )		CFMtx43A( XX, XY, XZ,	YX, YY, YZ,	ZX, ZY, ZZ,	0.0f, 0.0f, 0.0f )

const CFMtx43A FMath_aRotMtx43A[FMTX_ROTTYPE_COUNT] = {
	//		 X					 Y					 Z
	_AXES(	 1,  0,  0,			 0,  1,  0,			 0,  0,  1 ),	// 0

	_AXES(	 1,  0,  0,			 0,  0,  1,			 0, -1,  0 ),	// 90X
	_AXES(	 1,  0,  0,			 0, -1,  0,			 0,  0, -1 ),	// 180X
	_AXES(	 1,  0,  0,			 0,  0, -1,			 0,  1,  0 ),	// 270X

	_AXES(	 0,  0, -1,			 0,  1,  0,			 1,  0,  0 ),	// 90Y
	_AXES(	-1,  0,  0,			 0,  1,  0,			 0,  0, -1 ),	// 180Y
	_AXES(	 0,  0,  1,			 0,  1,  0,			-1,  0,  0 ),	// 270Y

	_AXES(	 0,  1,  0,			-1,  0,  0,			 0,  0,  1 ),	// 90Z
	_AXES(	-1,  0,  0,			 0, -1,  0,			 0,  0,  1 ),	// 180Z
	_AXES(	 0, -1,  0,			 1,  0,  0,			 0,  0,  1 ),	// 270Z

	_AXES(	-1,  0,  0,			 0,  0,  1,			 0,  1,  0 )	// Z180X90
};


//--------------------------------------------------------------------
// Inverses
//--------------------------------------------------------------------

// The inverse of a 3x3 matrix, from the cross products of its axes. These are at
// right angles to the other two axes, so each axis times its own product gives the
// determinant, and times the others gives zero. They are the columns of the result.
CFMtx33 CFMtx33::GetInverse( void ) const {
	CFMtx33 Products( m_vY.Cross( m_vZ ), m_vZ.Cross( m_vX ), m_vX.Cross( m_vY ) );

	const f32 fDeterminant = m_vX.Dot( Products.m_vX );
	FASSERT( fDeterminant != 0.0f );

	return Products.Transpose() * ( 1.0f / fDeterminant );
}

CFMtx43 CFMtx43::GetInverse( void ) const {
	// Undoing the move comes first, so it has to go through the inverted axes.
	const CFMtx33 Axes = m33.GetInverse();
	return CFMtx43( Axes.m_vX, Axes.m_vY, Axes.m_vZ, Axes * -m_vPos );
}

CFMtx43A &CFMtx43A::ReceiveInverse( const CFMtx43A &rM ) {
	const CFMtx43 Inverse = CFMtx43( rM.m_vX.v3, rM.m_vY.v3, rM.m_vZ.v3, rM.m_vP.v3 ).GetInverse();

	Zero();
	Set( Inverse );

	// This should be 0, as in all other CFMtx43As. Fang2 treated the matrix as a
	// 4x4 and left a 1 here, which points that go through the matrix pick up in w.
	m_vP.w = 1.0f;

	return *this;
}

// The inverse of a 4x4 matrix, by Laplace expansion: every 2x2 determinant in the
// top two rows, paired with the one in the bottom two rows that uses the other two
// columns.
CFMtx44A &CFMtx44A::ReceiveInverse( const CFMtx44A &rM ) {
	const f32 (&m)[4][4] = rM.aa;

	const auto Top = [&m]( int i, int j ) { return m[0][i] * m[1][j] - m[0][j] * m[1][i]; };
	const auto Bottom = [&m]( int i, int j ) { return m[2][i] * m[3][j] - m[2][j] * m[3][i]; };

	const f32 fT01 = Top( 0, 1 ), fT02 = Top( 0, 2 ), fT03 = Top( 0, 3 ), fT12 = Top( 1, 2 ), fT13 = Top( 1, 3 ), fT23 = Top( 2, 3 );
	const f32 fB01 = Bottom( 0, 1 ), fB02 = Bottom( 0, 2 ), fB03 = Bottom( 0, 3 ), fB12 = Bottom( 1, 2 ), fB13 = Bottom( 1, 3 ), fB23 = Bottom( 2, 3 );

	const f32 fDeterminant = fT01 * fB23 - fT02 * fB13 + fT03 * fB12 + fT12 * fB03 - fT13 * fB02 + fT23 * fB01;
	FASSERT( fDeterminant != 0.0f );

	const CFMtx44A Adjugate(
		m[1][1] * fB23 - m[1][2] * fB13 + m[1][3] * fB12,
		m[0][2] * fB13 - m[0][1] * fB23 - m[0][3] * fB12,
		m[3][1] * fT23 - m[3][2] * fT13 + m[3][3] * fT12,
		m[2][2] * fT13 - m[2][1] * fT23 - m[2][3] * fT12,

		m[1][2] * fB03 - m[1][0] * fB23 - m[1][3] * fB02,
		m[0][0] * fB23 - m[0][2] * fB03 + m[0][3] * fB02,
		m[3][2] * fT03 - m[3][0] * fT23 - m[3][3] * fT02,
		m[2][0] * fT23 - m[2][2] * fT03 + m[2][3] * fT02,

		m[1][0] * fB13 - m[1][1] * fB03 + m[1][3] * fB01,
		m[0][1] * fB03 - m[0][0] * fB13 - m[0][3] * fB01,
		m[3][0] * fT13 - m[3][1] * fT03 + m[3][3] * fT01,
		m[2][1] * fT03 - m[2][0] * fT13 - m[2][3] * fT01,

		m[1][1] * fB02 - m[1][0] * fB12 - m[1][2] * fB01,
		m[0][0] * fB12 - m[0][1] * fB02 + m[0][2] * fB01,
		m[3][1] * fT02 - m[3][0] * fT12 - m[3][2] * fT01,
		m[2][0] * fT12 - m[2][1] * fT02 + m[2][2] * fT01
	);

	return Mul( Adjugate, 1.0f / fDeterminant );
}

CFMtx33 &CFMtx33::Invert( void ) { return *this = GetInverse(); }
CFMtx43 &CFMtx43::Invert( void ) { return *this = GetInverse(); }
CFMtx43A &CFMtx43A::Invert( void ) { return ReceiveInverse( *this ); }
CFMtx44A &CFMtx44A::Invert( void ) { return ReceiveInverse( *this ); }


//--------------------------------------------------------------------
// Building rotations
//--------------------------------------------------------------------

void CFMtx43::SetPitchYawRoll( f32 &rfPitchRadians, f32 &rfYawRadians, f32 &rfRollRadians ) {
	CFMtx43 Pitch( m_IdentityMtx ), Yaw( m_IdentityMtx ), Roll( m_IdentityMtx );
	Pitch.SetRotationX( rfPitchRadians );
	Yaw.SetRotationY( rfYawRadians );
	Roll.SetRotationZ( rfRollRadians );

	*this = Roll * Yaw * Pitch;
}

void CFMtx43A::SetRotationYXZ( f32 fRadiansY, f32 fRadiansX, f32 fRadiansZ ) {
	f32 fSinX, fCosX, fSinY, fCosY, fSinZ, fCosZ;
	fmath_SinCos( fRadiansX, &fSinX, &fCosX );
	fmath_SinCos( fRadiansY, &fSinY, &fCosY );
	fmath_SinCos( fRadiansZ, &fSinZ, &fCosZ );

	// The product RotY * RotX * RotZ, multiplied out
	m_vX.Set( fCosY * fCosZ + fSinX * fSinY * fSinZ, fCosX * fSinZ, fSinX * fCosY * fSinZ - fSinY * fCosZ );
	m_vY.Set( fSinX * fSinY * fCosZ - fCosY * fSinZ, fCosX * fCosZ, fSinX * fCosY * fCosZ + fSinY * fSinZ );
	m_vZ.Set( fCosX * fSinY, -fSinX, fCosX * fCosY );
}


CFMtx43A &CFMtx43A::UnitMtxFromUnitVec( const CFVec3A *pUnitVecZ ) {
	const CFVec3A vZ( *pUnitVecZ );	// It may be one of the rows we are about to write

	// X is level, and at right angles to Z.
	CFVec3A vX;
	vX.CrossYWithVec( vZ );

	const f32 fMagSq = vX.MagSq();
	if( fMagSq > 0.0001f ) {
		m_vX.Mul( vX, fmath_InvSqrt( fMagSq ) );
		m_vY.Cross( vZ, m_vX );
		m_vZ = vZ;
		return *this;
	}

	// Z is straight up or down, so any level X will do.
	const f32 fSign = FMATH_FSIGN( vZ.y );
	m_vX = CFVec3A::m_UnitAxisX;
	m_vY.Set( 0.0f, 0.0f, -fSign );
	m_vZ.Set( 0.0f, fSign, 0.0f );
	return *this;
}

CFMtx43A &CFMtx43A::UnitMtxFromNonUnitVec( const CFVec3A *pVecZ ) {
	const f32 fMagSq = pVecZ->MagSq();
	if( fMagSq < 0.0001f ) {
		return Identity33();
	}

	CFVec3A vUnit;
	vUnit.Mul( *pVecZ, fmath_InvSqrt( fMagSq ) );
	return UnitMtxFromUnitVec( &vUnit );
}

CFMtx43A &CFMtx43A::UnitMtxFromUnitVecPreserveAxes( const CFVec3A *pUnitVecZ ) {
	FASSERT( m_vY.FCheck() == FMATH_FCHECK_RESULT_OK );
	FASSERT( fmath_Abs( m_vY.MagSq() - 1.0f ) < 0.1f );

	const CFVec3A vZ( *pUnitVecZ );

	CFVec3A vX;
	vX.Cross( m_vY, vZ );

	const f32 fMagSq = vX.MagSq();
	if( !( fMagSq > 0.0001f ) ) {
		// The old Y runs along the new Z, so it can't be kept.
		return UnitMtxFromUnitVec( &vZ );
	}

	m_vX.Mul( vX, fmath_InvSqrt( fMagSq ) );
	m_vY.Cross( vZ, m_vX );
	m_vZ = vZ;
	return *this;
}
