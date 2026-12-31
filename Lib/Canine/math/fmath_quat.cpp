//////////////////////////////////////////////////////////////////////////////////////
// fmath_quat.cpp - Canine maths: the quaternion functions too big to inline.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmath.h"


// Other files copy these constants while the program starts up, so they have to be
// set up before any of the game's own globals.
#pragma warning( disable : 4073 )	// "initializers put in library initialization area"
#pragma init_seg( lib )


const CFQuat CFQuat::m_Null( 0.0f, 0.0f, 0.0f, 0.0f );
const CFQuat CFQuat::m_Identity( 0.0f, 0.0f, 0.0f, 0.0f );


//--------------------------------------------------------------------
// Matrix to quaternion
//--------------------------------------------------------------------

// The two ways to work out 1/sqrt(f) and 1/f
struct _Fast {
	static f32 InvSqrt( f32 fVal ) { return fmath_InvSqrt( fVal ); }
	static f32 QuarterOver( f32 fVal ) { return fmath_Div( 0.25f, fVal ); }
};

struct _Accurate {
	static f32 InvSqrt( f32 fVal ) { return fmath_AcuInvSqrt( fVal ); }
	static f32 QuarterOver( f32 fVal ) { return 0.25f / fVal; }
};

// Shepperd's method. The sums and differences of the matrix's floats are products of
// two of the quaternion's components. Finding one component from the diagonal gives
// the rest by division, so it starts with one that can't be close to zero: w if the
// diagonal adds up to more than zero, or else the one for the largest on the diagonal.
template< class ACCURACY, class M >
static void _QuatFromMtx( f32 *pfQuat, const M &rMtx, f32 fOOScale = 1.0f ) {
	const auto &m = rMtx.aa;
	const f32 fTrace = m[0][0] + m[1][1] + m[2][2];

	// In both cases, fInv is 1 / (4 * the first component).
	if( fTrace > 0.0f ) {
		f32 fInv = 0.5f * ACCURACY::InvSqrt( fTrace * fOOScale + 1.0f );
		pfQuat[3] = ACCURACY::QuarterOver( fInv );

		fInv *= fOOScale;
		pfQuat[0] = ( m[1][2] - m[2][1] ) * fInv;
		pfQuat[1] = ( m[2][0] - m[0][2] ) * fInv;
		pfQuat[2] = ( m[0][1] - m[1][0] ) * fInv;
	} else {
		int i = m[1][1] > m[0][0] ? 1 : 0;
		if( m[2][2] > m[i][i] ) {
			i = 2;
		}
		const int j = ( i + 1 ) % 3, k = ( i + 2 ) % 3;

		f32 fInv = 0.5f * ACCURACY::InvSqrt( ( m[i][i] - ( m[j][j] + m[k][k] ) ) * fOOScale + 1.0f );
		pfQuat[i] = ACCURACY::QuarterOver( fInv );

		fInv *= fOOScale;
		pfQuat[j] = ( m[i][j] + m[j][i] ) * fInv;
		pfQuat[k] = ( m[i][k] + m[k][i] ) * fInv;
		pfQuat[3] = ( m[j][k] - m[k][j] ) * fInv;
	}
}

CFQuat &CFQuat::BuildQuat( const CFMtx33 &rSrcMtx ) { _QuatFromMtx<_Fast>( a, rSrcMtx ); return *this; }

CFQuatA &CFQuatA::BuildQuat( const CFMtx33 &rSrcMtx ) { _QuatFromMtx<_Fast>( a, rSrcMtx ); return *this; }
CFQuatA &CFQuatA::BuildQuat( const CFMtx44 &rSrcMtx ) { _QuatFromMtx<_Fast>( a, rSrcMtx ); return *this; }
CFQuatA &CFQuatA::BuildQuat( const CFMtx43A &rSrcMtx ) { _QuatFromMtx<_Fast>( a, rSrcMtx ); return *this; }
CFQuatA &CFQuatA::BuildQuat( const CFMtx44A &rSrcMtx ) { _QuatFromMtx<_Fast>( a, rSrcMtx ); return *this; }
CFQuatA &CFQuatA::BuildQuat( const CFMtx43A &rSrcMtx, f32 fOOMtxScale ) { _QuatFromMtx<_Fast>( a, rSrcMtx, fOOMtxScale ); return *this; }
CFQuatA &CFQuatA::AcuBuildQuat( const CFMtx43A &rSrcMtx ) { _QuatFromMtx<_Accurate>( a, rSrcMtx ); return *this; }


//--------------------------------------------------------------------
// Other conversions
//--------------------------------------------------------------------

CFMtx33 &CFQuat::BuildMtx( CFMtx33 &rDestMtx, f32 fScale ) const {
	const f32 fMag2 = Mag2();
	const f32 fTwoScale = fMag2 < 0.00001f ? 0.0f : 2.0f * fScale / fMag2;	// 0 gives a matrix that doesn't rotate

	fmath_QuatAxes( rDestMtx, a, fScale, fTwoScale );
	return rDestMtx;
}

CFQuat &CFQuat::BuildQuat( const CFVec3 &rUnitVecToRotateAbout, f32 fRadiansToRotateBy ) {
	if( FMATH_IS_CLOSE_TO_ZERO( fRadiansToRotateBy ) ) {
		Zero();
	} else {
		f32 fSin, fCos;
		fmath_SinCos( 0.5f * fRadiansToRotateBy, &fSin, &fCos );
		*(CFVec4 *)this = CFVec4( rUnitVecToRotateAbout * fSin, fCos );
	}

	return *this;
}

CFQuatA &CFQuatA::BuildQuat( const CFVec3A &rUnitVecToRotateFrom, const CFVec3A &rUnitVecToRotateTo ) {
	// The half angle formulas give the sine and cosine of half the angle. The extra
	// 0.0003 keeps the first square root above zero for opposite vectors.
	const f32 fCos = rUnitVecToRotateFrom.Dot( rUnitVecToRotateTo );
	const f32 fHalfCos = fmath_Sqrt( 0.5f * ( 1.0003f + fCos ) );

	CFVec3 vAxis( 0.0f, 0.0f, 0.0f );
	if( 1.0f - fCos > 0.00001f ) {
		const CFVec3 vCross = rUnitVecToRotateFrom.v3.Cross( rUnitVecToRotateTo.v3 );
		const f32 fMag = vCross.Mag();
		if( fMag > 0.00001f ) {
			vAxis = vCross * ( fmath_Inv( fMag ) * fmath_Sqrt( 0.5f * ( 1.0f - fCos ) ) );
		}
	}

	return Set( vAxis.x, vAxis.y, vAxis.z, fHalfCos );
}


//--------------------------------------------------------------------
// Slerp
//
// Quaternions are points on a sphere, and a slerp follows the shortest path on it
// from Q0 to Q1. At a distance of fAngle * u along the path, the point is
//
//	Q0 * sin( fAngle * (1 - u) ) / sin( fAngle )  +  Q1 * sin( fAngle * u ) / sin( fAngle )
//--------------------------------------------------------------------

// Two quaternions, and the angle between them on that sphere
struct _Arc {
	__m128 m_mQ0, m_mQ1;	// Q1 is negated if that makes the path shorter
	BOOL m_bStraight;		// So close together that the path is a straight line, and the rest is not set
	f32 m_fAngle;			// 0 to PI/2
	f32 m_fInvSin;			// 1 / sin( m_fAngle )

	_Arc( const f32 *pfQ0, const f32 *pfQ1 ) {
		m_mQ0 = _mm_loadu_ps( pfQ0 );
		m_mQ1 = _mm_loadu_ps( pfQ1 );

		f32 fCos = pfQ0[0] * pfQ1[0] + pfQ0[1] * pfQ1[1] + pfQ0[2] * pfQ1[2] + pfQ0[3] * pfQ1[3];
		if( fCos < 0.0f ) {
			fCos = -fCos;
			m_mQ1 = _mm_mul_ps( m_mQ1, _mm_set1_ps( -1.0f ) );
		}

		const f32 fSinSq = 1.0f - fCos * fCos;	// Below 0 if they are not quite unit length
		m_bStraight = !( fSinSq > 0.0001f );
		if( !m_bStraight ) {
			m_fInvSin = fmath_InvSqrt( fSinSq );
			m_fAngle = fmath_Atan( fmath_Inv( m_fInvSin ), fCos );
		}
	}

	f32 SinRatio( f32 fAngle ) const { return fmath_Sin( fAngle ) * m_fInvSin; }

	__m128 Blend( f32 fWeight0, f32 fWeight1 ) const {
		return _mm_add_ps( _mm_mul_ps( m_mQ0, _mm_set1_ps( fWeight0 ) ), _mm_mul_ps( m_mQ1, _mm_set1_ps( fWeight1 ) ) );
	}

	__m128 Slerp( f32 fUnit ) const {
		return m_bStraight ? Blend( 1.0f - fUnit, fUnit ) : Blend( SinRatio( m_fAngle - m_fAngle * fUnit ), SinRatio( m_fAngle * fUnit ) );
	}
};

CFQuat &CFQuat::ReceiveSlerpOf( f32 fUnitSlerp, const CFQuat &rQuat0, const CFQuat &rQuat1 ) {
	_mm_storeu_ps( a, _Arc( rQuat0.a, rQuat1.a ).Slerp( fUnitSlerp ) );
	return *this;
}

CFQuatA &CFQuatA::ReceiveSlerpOf( f32 fUnitSlerp, const CFQuatA &rQ0, const CFQuatA &rQ1 ) {
	v._m = _Arc( rQ0.a, rQ1.a ).Slerp( fUnitSlerp );
	return *this;
}

CFQuatA &CFQuatA::ReceiveSlerpedStep( f32 fRadiansToStep, const CFQuatA &rQuat0, const CFQuatA &rQuat1 ) {
	const _Arc Arc( rQuat0.a, rQuat1.a );

	// The angle on the sphere is half the angle that the rotation turns by.
	const f32 fStep = 0.5f * fRadiansToStep;
	if( Arc.m_bStraight || fStep >= Arc.m_fAngle ) {
		return Set( rQuat1 );
	}

	v._m = Arc.Blend( Arc.SinRatio( Arc.m_fAngle - fStep ), Arc.SinRatio( fStep ) );
	return *this;
}
