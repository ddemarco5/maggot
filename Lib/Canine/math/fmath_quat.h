//////////////////////////////////////////////////////////////////////////////////////
// fmath_quat.h - Canine maths: quaternions.
//
//	CFQuat		plain floats
//	CFQuatA		aligned to 16 bytes, and uses SSE
//	CFTQuatA	a CFQuatA with a position and a scale
//
// A quaternion is a rotation. For a turn about the unit axis (x, y, z), it holds the
// axis times the sine of half the angle, and in w the cosine of half the angle. Q
// and -Q are the same rotation. As with matrices, in A.Mul( B ) B is applied first.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_QUAT_H_
#define _FMATH_QUAT_H_ 1

#include "fang.h"
#include "fmath_scalar.h"
#include "fmath_sse.h"
#include "fmath_vec.h"
#include "fmath_mtx.h"


// Stores the axes of the matrix for a rotation in three rows of at least three floats.
// Pass 2 * the wanted scale as fTwoScale. pfQuat must be a unit quaternion. If it is
// not, pass 2 * scale / its length squared instead.
FINLINE void fmath_QuatAxisX( f32 *pfRow, const f32 *pfQuat, f32 fScale, f32 fTwoScale ) {
	const f32 fY = fTwoScale * pfQuat[1], fZ = fTwoScale * pfQuat[2];
	pfRow[0] = fScale - ( fY * pfQuat[1] + fZ * pfQuat[2] );
	pfRow[1] = fY * pfQuat[0] + fZ * pfQuat[3];
	pfRow[2] = fZ * pfQuat[0] - fY * pfQuat[3];
}

FINLINE void fmath_QuatAxisY( f32 *pfRow, const f32 *pfQuat, f32 fScale, f32 fTwoScale ) {
	const f32 fX = fTwoScale * pfQuat[0], fY = fTwoScale * pfQuat[1], fZ = fTwoScale * pfQuat[2];
	pfRow[0] = fY * pfQuat[0] - fZ * pfQuat[3];
	pfRow[1] = fScale - ( fX * pfQuat[0] + fZ * pfQuat[2] );
	pfRow[2] = fZ * pfQuat[1] + fX * pfQuat[3];
}

FINLINE void fmath_QuatAxisZ( f32 *pfRow, const f32 *pfQuat, f32 fScale, f32 fTwoScale ) {
	const f32 fX = fTwoScale * pfQuat[0], fY = fTwoScale * pfQuat[1], fZ = fTwoScale * pfQuat[2];
	pfRow[0] = fZ * pfQuat[0] + fY * pfQuat[3];
	pfRow[1] = fZ * pfQuat[1] - fX * pfQuat[3];
	pfRow[2] = fScale - ( fX * pfQuat[0] + fY * pfQuat[1] );
}

// M is any of the matrix classes. Only the axes are written, and only x, y and z.
template< class M >
FINLINE void fmath_QuatAxes( M &rMtx, const f32 *pfQuat, f32 fScale, f32 fTwoScale ) {
	fmath_QuatAxisX( rMtx.aa[0], pfQuat, fScale, fTwoScale );
	fmath_QuatAxisY( rMtx.aa[1], pfQuat, fScale, fTwoScale );
	fmath_QuatAxisZ( rMtx.aa[2], pfQuat, fScale, fTwoScale );
}


//--------------------------------------------------------------------
// CFQuat
//--------------------------------------------------------------------

class CFQuat : public CFVec4 {
public:
	// Despite its name, m_Identity is all zeros, as in Fang2.
	static const CFQuat m_Null;
	static const CFQuat m_Identity;

	FINLINE CFQuat( void ) {}
	FINLINE CFQuat( const CFQuat &rQuat ) : CFVec4( rQuat ) {}
	FINLINE CFQuat( f32 fX, f32 fY, f32 fZ, f32 fW ) : CFVec4( fX, fY, fZ, fW ) {}
	FINLINE CFQuat( const CFMtx33 &rSrcMtx ) { BuildQuat( rSrcMtx ); }
	FINLINE CFQuat( const CFMtx43 &rSrcMtx ) { BuildQuat( rSrcMtx ); }

	FINLINE CFQuat &operator = ( const CFQuat &rQuat ) { CFVec4::operator = ( rQuat ); return *this; }

	// Makes this the identity, not all zeros.
	FINLINE void Zero( void ) { Set( 0.0f, 0.0f, 0.0f, 1.0f ); }

	// From a matrix without scale
	CFQuat &BuildQuat( const CFMtx33 &rSrcMtx );
	FINLINE CFQuat &BuildQuat( const CFMtx43 &rSrcMtx ) { return BuildQuat( rSrcMtx.m33 ); }

	// From an axis and an angle
	CFQuat &BuildQuat( const CFVec3 &rUnitVecToRotateAbout, f32 fRadiansToRotateBy );

	FINLINE CFQuat &Unitize( void ) { CFVec4::Unitize(); return *this; }
	FINLINE CFQuat Unit( void ) const { return CFQuat( *this ).Unitize(); }
	FINLINE CFQuat Inverse( void ) const {	// Doesn't need this to be a unit quaternion
		const f32 fInvMag2 = fmath_Inv( Mag2() );
		return CFQuat( -x * fInvMag2, -y * fInvMag2, -z * fInvMag2, w * fInvMag2 );
	}
	FINLINE CFQuat &Invert( void ) { return *this = Inverse(); }

	FINLINE BOOL operator == ( const CFQuat &rQuat ) const { return CFVec4::operator == ( rQuat ); }
	FINLINE CFQuat operator - ( void ) { return CFQuat( -x, -y, -z, -w ); }
	FINLINE CFQuat operator + ( const CFQuat &rQuat ) const { return CFQuat( x + rQuat.x, y + rQuat.y, z + rQuat.z, w + rQuat.w ); }
	FINLINE CFQuat operator - ( const CFQuat &rQuat ) const { return CFQuat( x - rQuat.x, y - rQuat.y, z - rQuat.z, w - rQuat.w ); }
	FINLINE CFQuat operator * ( const CFQuat &rQuat ) const {
		CFQuat Result;
		_mm_storeu_ps( Result.a, fmath_sse_QuatMul( _mm_loadu_ps( a ), _mm_loadu_ps( rQuat.a ) ) );
		return Result;
	}
	FINLINE CFQuat &operator += ( const CFQuat &rQuat ) { return *this = *this + rQuat; }
	FINLINE CFQuat &operator -= ( const CFQuat &rQuat ) { return *this = *this - rQuat; }
	FINLINE CFQuat &operator *= ( const CFQuat &rQuat ) { return *this = *this * rQuat; }

	// These don't need this to be a unit quaternion.
	CFMtx33 &BuildMtx( CFMtx33 &rDestMtx, f32 fScale ) const;
	CFMtx33 &BuildMtx( CFMtx33 &rDestMtx ) const { return BuildMtx( rDestMtx, 1.0f ); }

	// These do.
	FINLINE CFVec3 &BuildAxisX( CFVec3 &rDestVec ) const { fmath_QuatAxisX( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }
	FINLINE CFVec3 &BuildAxisY( CFVec3 &rDestVec ) const { fmath_QuatAxisY( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }
	FINLINE CFVec3 &BuildAxisZ( CFVec3 &rDestVec ) const { fmath_QuatAxisZ( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }

	// See CFQuatA.
	CFQuat &ReceiveSlerpOf( f32 fUnitSlerp, const CFQuat &rQuat0, const CFQuat &rQuat1 );

	FCLASS_STACKMEM_NOALIGN( CFQuat );
};


//--------------------------------------------------------------------
// CFQuatA
//--------------------------------------------------------------------

// A quaternion in single bytes: 127 times each component. Because the two structs
// follow each other, a[] is not another name for x, y, z and w.
typedef struct {
	struct { s8 x, y, z, w; };
	struct { s8 a[4]; };
} FPackedQuat_t;


FCLASS_ALIGN_PREFIX class CFQuatA {
public:
	union {
		struct { CFVec4A v; };
		struct { f32 x, y, z, w; };
		f32 a[4];
	};

	FINLINE CFQuatA( void ) {}
	FINLINE CFQuatA( const CFQuatA &rQ ) { v._m = rQ.v._m; }
	FINLINE CFQuatA( const CFVec4A &rV ) { v._m = rV._m; }
	FINLINE CFQuatA( f32 fX, f32 fY, f32 fZ, f32 fW ) { v._m = _mm_setr_ps( fX, fY, fZ, fW ); }

	FINLINE CFQuatA &operator = ( const CFQuatA &rQ ) { v._m = rQ.v._m; return *this; }
	FINLINE BOOL operator == ( const CFQuatA &rQ ) const { return v == rQ.v; }
	FINLINE BOOL operator != ( const CFQuatA &rQ ) const { return v != rQ.v; }

	FINLINE CFQuatA &Zero( void ) { v.Zero(); return *this; }
	FINLINE CFQuatA &Identity( void ) { v.ZeroW1(); return *this; }

	FINLINE CFQuatA &Set( const CFQuatA &rQ ) { v._m = rQ.v._m; return *this; }
	FINLINE CFQuatA &Set( const CFVec4A &rV ) { v._m = rV._m; return *this; }
	FINLINE CFQuatA &Set( const CFVec3A &rV ) { v._m = rV._m; return *this; }	// With a w of zero
	FINLINE CFQuatA &Set( f32 fX, f32 fY, f32 fZ, f32 fW ) { v._m = _mm_setr_ps( fX, fY, fZ, fW ); return *this; }

	FINLINE CFQuatA &BuildQuat( const FPackedQuat_t &rPackedQuat ) {
		v._m = _mm_mul_ps( _mm_setr_ps( rPackedQuat.x, rPackedQuat.y, rPackedQuat.z, rPackedQuat.w ), _mm_set1_ps( 1.0f / 127.0f ) );
		return *this;
	}

	// From a matrix without scale, or given 1 / its scale
	CFQuatA &BuildQuat( const CFMtx33 &rSrcMtx );
	FINLINE CFQuatA &BuildQuat( const CFMtx43 &rSrcMtx ) { return BuildQuat( rSrcMtx.m33 ); }
	CFQuatA &BuildQuat( const CFMtx44 &rSrcMtx );
	CFQuatA &BuildQuat( const CFMtx43A &rSrcMtx );
	CFQuatA &BuildQuat( const CFMtx43A &rSrcMtx, f32 fOOMtxScale );
	CFQuatA &BuildQuat( const CFMtx44A &rSrcMtx );

	// The same, with accurate instead of fast square roots and divisions
	CFQuatA &AcuBuildQuat( const CFMtx43A &rSrcMtx );

	// From an axis and an angle
	FINLINE CFQuatA &BuildQuat( const CFVec3A &rUnitVecToRotateAbout, f32 fRadiansToRotateBy ) {
		f32 fSin, fCos;
		fmath_SinCos( 0.5f * fRadiansToRotateBy, &fSin, &fCos );
		return Set( rUnitVecToRotateAbout.x * fSin, rUnitVecToRotateAbout.y * fSin, rUnitVecToRotateAbout.z * fSin, fCos );
	}
	FINLINE CFQuatA &BuildQuat( const CFVec4A &rUnitVecToRotateAbout, f32 fRadiansToRotateBy ) {
		return BuildQuat( CFVec3A( rUnitVecToRotateAbout.v3 ), fRadiansToRotateBy );
	}
	FINLINE CFQuatA &BuildQuatRotX( f32 fRadiansToRotateBy ) { return Set( fmath_Sin( 0.5f * fRadiansToRotateBy ), 0.0f, 0.0f, fmath_Cos( 0.5f * fRadiansToRotateBy ) ); }
	FINLINE CFQuatA &BuildQuatRotY( f32 fRadiansToRotateBy ) { return Set( 0.0f, fmath_Sin( 0.5f * fRadiansToRotateBy ), 0.0f, fmath_Cos( 0.5f * fRadiansToRotateBy ) ); }
	FINLINE CFQuatA &BuildQuatRotZ( f32 fRadiansToRotateBy ) { return Set( 0.0f, 0.0f, fmath_Sin( 0.5f * fRadiansToRotateBy ), fmath_Cos( 0.5f * fRadiansToRotateBy ) ); }

	// The shortest rotation that takes one vector to another
	CFQuatA &BuildQuat( const CFVec3A &rUnitVecToRotateFrom, const CFVec3A &rUnitVecToRotateTo );

	// The opposite rotation. ReceiveNegative and Negate do this too: they keep w as it is,
	// and the bots' torso twist depends on it.
	FINLINE CFQuatA &ReceiveNegative( const CFQuatA &rQ ) { return ReceiveInverse( rQ ); }
	FINLINE CFQuatA &Negate( void ) { return ReceiveNegative( *this ); }
	FINLINE CFQuatA &ReceiveInverse( const CFQuatA &rQ ) { v._m = _mm_mul_ps( rQ.v._m, fmath_sse_NegOnesW1() ); return *this; }
	FINLINE CFQuatA &Invert( void ) { return ReceiveInverse( *this ); }
	FINLINE CFQuatA &ReceiveNonUnitInverse( const CFQuatA &rQ ) {
		v._m = _mm_mul_ps( rQ.v._m, _mm_mul_ps( _mm_set1_ps( fmath_Inv( rQ.v.MagSq() ) ), fmath_sse_NegOnesW1() ) );
		FMATH_CLASS_DEBUG_FCHECK( *this );
		return *this;
	}
	FINLINE CFQuatA &NonUnitInvert( void ) { return ReceiveNonUnitInverse( *this ); }

	FINLINE CFQuatA &ReceiveUnit( const CFQuatA &rQ ) { v.ReceiveUnit( rQ.v ); return *this; }
	FINLINE CFQuatA &Unitize( void ) { return ReceiveUnit( *this ); }

	FINLINE CFQuatA &Mul( const CFQuatA &rQ1, const CFQuatA &rQ2 ) { v._m = fmath_sse_QuatMul( rQ1.v._m, rQ2.v._m ); return *this; }
	FINLINE CFQuatA &Mul( const CFQuatA &rQ ) { return Mul( *this, rQ ); }

	// Rotate a point, or rotate it back. The result has a w of zero.
	FINLINE CFVec4A &MulPoint( CFVec4A &rRV, const CFVec4A &rV ) const { rRV._m = fmath_sse_ZeroW( fmath_sse_QuatRotate( v._m, rV._m ) ); return rRV; }
	FINLINE CFVec3A &MulPoint( CFVec3A &rRV, const CFVec3A &rV ) const { MulPoint( rRV.v4a, rV.v4a ); return rRV; }
	FINLINE CFVec4A &MulPoint( CFVec4A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec3A &MulPoint( CFVec3A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec4A &InvMulPoint( CFVec4A &rRV, const CFVec4A &rV ) const { return CFQuatA().ReceiveInverse( *this ).MulPoint( rRV, rV ); }
	FINLINE CFVec3A &InvMulPoint( CFVec3A &rRV, const CFVec3A &rV ) const { InvMulPoint( rRV.v4a, rV.v4a ); return rRV; }
	FINLINE CFVec4A &InvMulPoint( CFVec4A &rV ) const { return InvMulPoint( rV, rV ); }
	FINLINE CFVec3A &InvMulPoint( CFVec3A &rV ) const { return InvMulPoint( rV, rV ); }

	// The matrix for this rotation, times a scale. For a CFMtx43A, BuildMtx sets the
	// position to zero and BuildMtx33 leaves it alone.
	FINLINE CFMtx33 &BuildMtx( CFMtx33 &rDestMtx, f32 fScale ) const { fmath_QuatAxes( rDestMtx, a, fScale, 2.0f * fScale ); return rDestMtx; }
	FINLINE CFMtx33 &BuildMtx( CFMtx33 &rDestMtx ) const { return BuildMtx( rDestMtx, 1.0f ); }
	FINLINE CFMtx43A &BuildMtx33( CFMtx43A &rDestMtx33, f32 fScale ) const { fmath_QuatAxes( rDestMtx33, a, fScale, 2.0f * fScale ); return rDestMtx33; }
	FINLINE CFMtx43A &BuildMtx33( CFMtx43A &rDestMtx33 ) const { return BuildMtx33( rDestMtx33, 1.0f ); }
	FINLINE CFMtx43A &BuildMtx( CFMtx43A &rDestMtx, f32 fScale ) const { rDestMtx.m_vPos.Zero(); return BuildMtx33( rDestMtx, fScale ); }
	FINLINE CFMtx43A &BuildMtx( CFMtx43A &rDestMtx ) const { return BuildMtx( rDestMtx, 1.0f ); }

	// One axis of that matrix
	FINLINE CFVec3A &BuildAxisX( CFVec3A &rDestVec ) const { fmath_QuatAxisX( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }
	FINLINE CFVec3A &BuildAxisY( CFVec3A &rDestVec ) const { fmath_QuatAxisY( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }
	FINLINE CFVec3A &BuildAxisZ( CFVec3A &rDestVec ) const { fmath_QuatAxisZ( rDestVec.a, a, 1.0f, 2.0f ); return rDestVec; }

	// Turns at a steady rate from rQ0, at 0, to rQ1, at 1, the short way round.
	CFQuatA &ReceiveSlerpOf( f32 fUnitSlerp, const CFQuatA &rQ0, const CFQuatA &rQ1 );

	// Turns from rQuat0 towards rQuat1 by an angle, stopping at rQuat1.
	CFQuatA &ReceiveSlerpedStep( f32 fRadiansToStep, const CFQuatA &rQuat0, const CFQuatA &rQuat1 );

	// Returns the first bad component's result, or OK.
	FMathFcheckResult_e FCheck( void ) const { return v.FCheck(); }

	void ChangeEndian( void ) { v.ChangeEndian(); }

	FCLASS_STACKMEM_ALIGN( CFQuatA );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFTQuatA
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFTQuatA : public CFQuatA {
public:
	union {
		struct { CFVec4A m_PosScale; };
		struct {
			CFVec3 m_Pos;
			f32 m_fScale;
		};
	};

	FINLINE CFTQuatA( void ) {}
	FINLINE CFTQuatA( const CFTQuatA &rTQ ) { Set( rTQ ); }
	FINLINE CFTQuatA( const CFQuatA &rQ, const CFVec3A &rPos, f32 fScale = 1.0f ) { Set( rQ, rPos, fScale ); }
	FINLINE CFTQuatA( const CFVec4A &rV, const CFVec3A &rPos, f32 fScale = 1.0f ) { Set( rV, rPos, fScale ); }
	FINLINE CFTQuatA( f32 fQX, f32 fQY, f32 fQZ, f32 fQW, f32 fPX, f32 fPY, f32 fPZ, f32 fScale = 1.0f ) { Set( fQX, fQY, fQZ, fQW, fPX, fPY, fPZ, fScale ); }

	FINLINE CFTQuatA &operator = ( const CFTQuatA &rTQ ) { return Set( rTQ ); }
	FINLINE BOOL operator == ( const CFTQuatA &rQ ) const { return fmath_sse_EqualResult( _Differences( rQ ) ); }
	FINLINE BOOL operator != ( const CFTQuatA &rQ ) const { return fmath_sse_NotEqualResult( _Differences( rQ ) ); }

	FINLINE CFTQuatA &Zero( void ) { v.Zero(); m_PosScale.Zero(); return *this; }
	FINLINE CFTQuatA &Identity( void ) { v.ZeroW1(); m_PosScale.ZeroW1(); return *this; }

	FINLINE CFTQuatA &Set( const CFTQuatA &rTQ ) { v._m = rTQ.v._m; m_PosScale._m = rTQ.m_PosScale._m; return *this; }
	FINLINE CFTQuatA &Set( const CFQuatA &rQ ) { v._m = rQ.v._m; m_PosScale.ZeroW1(); return *this; }	// At the origin, with a scale of 1
	FINLINE CFTQuatA &Set( const CFQuatA &rQ, const CFVec3A &rPos, f32 fScale = 1.0f ) { return Set( rQ.v, rPos, fScale ); }
	FINLINE CFTQuatA &Set( const CFVec4A &rV, const CFVec3A &rPos, f32 fScale = 1.0f ) { v._m = rV._m; return _SetPosScale( rPos, fScale ); }
	FINLINE CFTQuatA &Set( f32 fQX, f32 fQY, f32 fQZ, f32 fQW, f32 fPX, f32 fPY, f32 fPZ, f32 fScale = 1.0f ) {
		v._m = _mm_setr_ps( fQX, fQY, fQZ, fQW );
		m_PosScale._m = _mm_setr_ps( fPX, fPY, fPZ, fScale );
		return *this;
	}

	// From a matrix. Pass TRUE if it may have a scale, which must be the same for all
	// axes, and otherwise the scale is taken as 1.
	FINLINE CFTQuatA &BuildQuat( const CFMtx33 &rSrcMtx, const CFVec3A &rPos, BOOL bMtxHasNonUnitScale = FALSE ) { return _Build( rSrcMtx, rPos.v3, bMtxHasNonUnitScale ); }
	FINLINE CFTQuatA &BuildQuat( const CFMtx43 &rSrcMtx, BOOL bMtxHasNonUnitScale = FALSE ) { return _Build( rSrcMtx, rSrcMtx.m_vPos, bMtxHasNonUnitScale ); }
	FINLINE CFTQuatA &BuildQuat( const CFMtx44 &rSrcMtx, BOOL bMtxHasNonUnitScale = FALSE ) { return _Build( rSrcMtx, rSrcMtx.m_vPos.v3, bMtxHasNonUnitScale ); }
	FINLINE CFTQuatA &BuildQuat( const CFMtx43A &rSrcMtx, BOOL bMtxHasNonUnitScale = FALSE ) { return _Build( rSrcMtx, rSrcMtx.m_vPos.v3, bMtxHasNonUnitScale ); }
	FINLINE CFTQuatA &BuildQuat( const CFMtx44A &rSrcMtx, BOOL bMtxHasNonUnitScale = FALSE ) { return _Build( rSrcMtx, rSrcMtx.m_vPos.v3, bMtxHasNonUnitScale ); }

	// From an axis and an angle
	FINLINE CFTQuatA &BuildQuat( const CFVec3A &rUnitVecToRotateAbout, f32 fRadiansToRotateBy, const CFVec3A &rPos, f32 fScale = 1.0f ) {
		CFQuatA::BuildQuat( rUnitVecToRotateAbout, fRadiansToRotateBy );
		return _SetPosScale( rPos, fScale );
	}
	FINLINE CFTQuatA &BuildQuat( const CFVec4A &rUnitVecToRotateAbout, f32 fRadiansToRotateBy, const CFVec3A &rPos, f32 fScale = 1.0f ) {
		CFQuatA::BuildQuat( rUnitVecToRotateAbout, fRadiansToRotateBy );
		return _SetPosScale( rPos, fScale );
	}

	// rQ2 first, then rQ1
	FINLINE CFTQuatA &Mul( const CFTQuatA &rQ1, const CFTQuatA &rQ2 ) {
		const __m128 mQuat = fmath_sse_QuatMul( rQ1.v._m, rQ2.v._m );
		const __m128 mPos = rQ1._MulPoint( rQ2.m_PosScale._m );
		const f32 fScale = rQ1.m_fScale * rQ2.m_fScale;

		v._m = mQuat;
		m_PosScale._m = mPos;
		m_fScale = fScale;
		return *this;
	}
	FINLINE CFTQuatA &Mul( const CFTQuatA &rQ ) { return Mul( *this, rQ ); }

	// Scales, rotates and moves a point. The result has a w of zero.
	FINLINE CFVec4A &MulPoint( CFVec4A &rRV, const CFVec4A &rV ) const { rRV._m = fmath_sse_ZeroW( _MulPoint( rV._m ) ); return rRV; }
	FINLINE CFVec3A &MulPoint( CFVec3A &rRV, const CFVec3A &rV ) const { MulPoint( rRV.v4a, rV.v4a ); return rRV; }
	FINLINE CFVec4A &MulPoint( CFVec4A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec3A &MulPoint( CFVec3A &rV ) const { return MulPoint( rV, rV ); }

	// A CFMtx43A's axes keep their fourth components. A CFMtx44A gets the scale in the
	// fourth component of its position, as in Fang2.
	FINLINE CFMtx43 &BuildMtx( CFMtx43 &rDestMtx ) const { _BuildAxes( rDestMtx ); rDestMtx.m_vPos = m_Pos; return rDestMtx; }
	FINLINE CFMtx44 &BuildMtx( CFMtx44 &rDestMtx ) const {
		_BuildAxes( rDestMtx );
		rDestMtx.m_vRight.w = rDestMtx.m_vUp.w = rDestMtx.m_vFront.w = 0.0f;
		rDestMtx.m_vPos = CFVec4( m_Pos, 1.0f );
		return rDestMtx;
	}
	FINLINE CFMtx43A &BuildMtx( CFMtx43A &rDestMtx ) const { _BuildAxes( rDestMtx ); rDestMtx.m_vPos.Set( m_Pos ); return rDestMtx; }
	FINLINE CFMtx44A &BuildMtx( CFMtx44A &rDestMtx ) const {
		_BuildAxes( rDestMtx );
		rDestMtx.m_vRight.w = rDestMtx.m_vUp.w = rDestMtx.m_vFront.w = 0.0f;
		rDestMtx.m_vPos = m_PosScale;
		return rDestMtx;
	}

	// Blends the rotation as CFQuatA does, and the position and scale in a straight
	// line.
	FINLINE CFTQuatA &ReceiveSlerpOf( f32 fUnitSlerp, const CFTQuatA &rQuat0, const CFTQuatA &rQuat1 ) {
		CFQuatA::ReceiveSlerpOf( fUnitSlerp, rQuat0, rQuat1 );
		m_PosScale.Lerp( fUnitSlerp, rQuat0.m_PosScale, rQuat1.m_PosScale );
		return *this;
	}

	// Returns the first bad component's result, or OK.
	FMathFcheckResult_e FCheck( void ) const {
		const FMathFcheckResult_e nResult = v.FCheck();
		return nResult != FMATH_FCHECK_RESULT_OK ? nResult : m_PosScale.FCheck();
	}

	FCLASS_STACKMEM_ALIGN( CFTQuatA );

private:
	FINLINE __m128 _Differences( const CFTQuatA &rQ ) const { return _mm_or_ps( _mm_cmpneq_ps( v._m, rQ.v._m ), _mm_cmpneq_ps( m_PosScale._m, rQ.m_PosScale._m ) ); }
	FINLINE CFTQuatA &_SetPosScale( const CFVec3A &rPos, f32 fScale ) { m_PosScale._m = rPos._m; m_fScale = fScale; return *this; }

	template< class M >
	FINLINE void _BuildAxes( M &rMtx ) const { fmath_QuatAxes( rMtx, a, m_fScale, 2.0f * m_fScale ); }

	// The w of the result is meaningless.
	FINLINE __m128 _MulPoint( const __m128 &mV ) const {
		return _mm_add_ps( _mm_mul_ps( fmath_sse_QuatRotate( v._m, mV ), _mm_set1_ps( m_fScale ) ), m_PosScale._m );
	}

	template< class M >
	FINLINE CFTQuatA &_Build( const M &rMtx, const CFVec3 &rPos, BOOL bMtxHasNonUnitScale ) {
		const CFVec3 vPos = rPos;
		f32 fScale = 1.0f;
		if( bMtxHasNonUnitScale ) {
			const CFVec3 vX( rMtx.aa[0][0], rMtx.aa[0][1], rMtx.aa[0][2] );
			fScale = vX.Mag();
			_BuildScaled( rMtx, fmath_Inv( fScale ) );
		} else {
			CFQuatA::BuildQuat( rMtx );
		}
		m_Pos = vPos;
		m_fScale = fScale;
		return *this;
	}
	FINLINE void _BuildScaled( const CFMtx43A &rMtx, f32 fOOScale ) { CFQuatA::BuildQuat( rMtx, fOOScale ); }
	FINLINE void _BuildScaled( const CFMtx33 &rMtx, f32 fOOScale ) { CFQuatA::BuildQuat( rMtx * fOOScale ); }
	FINLINE void _BuildScaled( const CFMtx43 &rMtx, f32 fOOScale ) { CFQuatA::BuildQuat( rMtx.m33 * fOOScale ); }
	FINLINE void _BuildScaled( const CFMtx44 &rMtx, f32 fOOScale ) { CFQuatA::BuildQuat( CFMtx33( rMtx ) * fOOScale ); }
	FINLINE void _BuildScaled( const CFMtx44A &rMtx, f32 fOOScale ) { CFQuatA::BuildQuat( CFMtx33( rMtx.m44 ) * fOOScale ); }
} FCLASS_ALIGN_SUFFIX;


#endif
