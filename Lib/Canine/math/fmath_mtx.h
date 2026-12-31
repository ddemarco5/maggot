//////////////////////////////////////////////////////////////////////////////////////
// fmath_mtx.h - Canine maths: matrices.
//
//	CFMtx33, CFMtx43, CFMtx44	plain floats, as they are stored in the game's data
//	CFMtx43A, CFMtx44A			aligned to 16 bytes, and use SSE
//
// A matrix is a list of axes: aa[0] is X (right), aa[1] is Y (up), aa[2] is Z
// (front) and aa[3], if there is one, is the position. Taking the point (x, y, z)
// through it gives x*X + y*Y + z*Z + position. So in A.Mul( B ), points go through B
// first.
//
// CFMtx43A has a fourth column, as its axes are CFVec3As. It should be zero.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_MTX_H_
#define _FMATH_MTX_H_ 1

#include "fang.h"
#include "fmath_scalar.h"
#include "fmath_sse.h"
#include "fmath_vec.h"


class CFMtx43;
class CFMtx44;
class CFMtx43A;


// Indices into FMath_aRotMtx43A: a rotation in degrees and its axis. Z180X90 is the
// product Z180 * X90.
typedef enum {
	FMTX_ROTTYPE_0,

	FMTX_ROTTYPE_90X,
	FMTX_ROTTYPE_180X,
	FMTX_ROTTYPE_270X,

	FMTX_ROTTYPE_90Y,
	FMTX_ROTTYPE_180Y,
	FMTX_ROTTYPE_270Y,

	FMTX_ROTTYPE_90Z,
	FMTX_ROTTYPE_180Z,
	FMTX_ROTTYPE_270Z,

	FMTX_ROTTYPE_Z180X90,

	FMTX_ROTTYPE_COUNT
} FmtxRotType_e;


//--------------------------------------------------------------------
// CFMtxRotationOps - rotations, for all of the matrices
//
// M is the matrix class itself. It supplies aa[][].
//--------------------------------------------------------------------

template< class M >
class CFMtxRotationOps {
public:
	// Rotate what is already in the matrix, including its position.
	FINLINE void RotateX( f32 fRadians ) { _RotateColumns( 1, 2, fRadians ); }
	FINLINE void RotateY( f32 fRadians ) { _RotateColumns( 2, 0, fRadians ); }
	FINLINE void RotateZ( f32 fRadians ) { _RotateColumns( 0, 1, fRadians ); }

	// These only write the four floats that depend on the angle, so the matrix has to be
	// the identity, or an earlier rotation about the same axis. The scale is only applied
	// to those four, so not along the axis itself.
	FINLINE void SetRotationX( f32 fRadians, f32 fScale = 1.0f ) { _SetRotation( 1, 2, fRadians, fScale ); }
	FINLINE void SetRotationY( f32 fRadians, f32 fScale = 1.0f ) { _SetRotation( 2, 0, fRadians, fScale ); }
	FINLINE void SetRotationZ( f32 fRadians, f32 fScale = 1.0f ) { _SetRotation( 0, 1, fRadians, fScale ); }

	// Degrees, not radians. Each angle assumes that there is no other rotation.
	FINLINE void GetPitchYawRoll( f32 &rfPitchDegrees, f32 &rfYawDegrees, f32 &rfRollDegrees ) const {
		const M &rMtx = static_cast<const M &>( *this );
		rfPitchDegrees = FMATH_RAD2DEG( fmath_Atan( rMtx.aa[1][2], rMtx.aa[1][1] ) );
		rfYawDegrees = FMATH_RAD2DEG( fmath_Atan( rMtx.aa[2][0], rMtx.aa[2][2] ) );
		rfRollDegrees = FMATH_RAD2DEG( fmath_Atan( rMtx.aa[0][1], rMtx.aa[0][0] ) );
	}

private:
	// Turns component nA towards component nB, in every row.
	FINLINE void _RotateColumns( int nA, int nB, f32 fRadians ) {
		M &rMtx = static_cast<M &>( *this );
		const f32 fSin = fmath_Sin( fRadians ), fCos = fmath_Cos( fRadians );
		for( int nRow = 0; nRow < (int)( sizeof( rMtx.aa ) / sizeof( rMtx.aa[0] ) ); nRow++ ) {
			fmath_RotatePair( rMtx.aa[nRow][nA], rMtx.aa[nRow][nB], fSin, fCos );
		}
	}

	// Turns axis nA towards axis nB.
	FINLINE void _SetRotation( int nA, int nB, f32 fRadians, f32 fScale ) {
		M &rMtx = static_cast<M &>( *this );
		const f32 fSin = fmath_Sin( fRadians ) * fScale, fCos = fmath_Cos( fRadians ) * fScale;
		rMtx.aa[nA][nA] = rMtx.aa[nB][nB] = fCos;
		rMtx.aa[nA][nB] = fSin;
		rMtx.aa[nB][nA] = -fSin;
	}
};


//--------------------------------------------------------------------
// CFMtxOps - what CFMtx33, CFMtx43 and CFMtx44 have in common
//
// M is the matrix class itself. It supplies a[], aa[][], SIZE (the number of
// floats), the product of two matrices, and m_IdentityMtx.
//--------------------------------------------------------------------

template< class M >
class CFMtxOps : public CFMtxRotationOps<M> {
public:
	FINLINE M &Zero( void ) { for( int i = 0; i < M::SIZE; i++ ) { _Self().a[i] = 0.0f; } return _Self(); }
	FINLINE M &Identity( void ) { return _Self() = M::m_IdentityMtx; }

	FINLINE M &operator += ( const M &m ) { for( int i = 0; i < M::SIZE; i++ ) { _Self().a[i] += m.a[i]; } return _Self(); }
	FINLINE M &operator -= ( const M &m ) { for( int i = 0; i < M::SIZE; i++ ) { _Self().a[i] -= m.a[i]; } return _Self(); }
	FINLINE M &operator *= ( f32 fS ) { for( int i = 0; i < M::SIZE; i++ ) { _Self().a[i] *= fS; } return _Self(); }
	FINLINE M &operator *= ( const M &m ) { return _Self() = _Self() * m; }

	FINLINE M operator + ( const M &m ) const { M Result( _Self() ); return Result += m; }
	FINLINE M operator - ( const M &m ) const { M Result( _Self() ); return Result -= m; }
	FINLINE M operator * ( f32 fS ) const { M Result( _Self() ); return Result *= fS; }

	FINLINE BOOL operator == ( const M &m ) const {
		for( int i = 0; i < M::SIZE; i++ ) {
			if( _Self().a[i] != m.a[i] ) {
				return FALSE;
			}
		}
		return TRUE;
	}
	FINLINE BOOL operator != ( const M &m ) const { return !( _Self() == m ); }

	void ChangeEndian( void ) { for( int i = 0; i < M::SIZE; i++ ) { _Self().a[i] = fang_ConvertEndian( _Self().a[i] ); } }

private:
	FINLINE M &_Self( void ) { return static_cast<M &>( *this ); }
	FINLINE const M &_Self( void ) const { return static_cast<const M &>( *this ); }
};


//--------------------------------------------------------------------
// CFMtx33
//--------------------------------------------------------------------

class CFMtx33 : public CFMtxOps<CFMtx33> {
public:
	enum { SIZE = 9 };

	union {
		f32 a[SIZE];
		f32 aa[3][3];
		struct { CFVec3 m_vX, m_vY, m_vZ; };
		struct { CFVec3 m_vRight, m_vUp, m_vFront; };
	};

	static const CFMtx33 m_IdentityMtx;

	FINLINE CFMtx33( void ) {}
	FINLINE CFMtx33( const CFVec3 &vRight, const CFVec3 &vUp, const CFVec3 &vFront ) { m_vX = vRight; m_vY = vUp; m_vZ = vFront; }
	FINLINE CFMtx33( const CFMtx33 &m ) { *this = m; }
	FINLINE CFMtx33( const CFMtx43 &m );
	FINLINE CFMtx33( const CFMtx44 &m );
	FINLINE CFMtx33( f32 f00, f32 f01, f32 f02, f32 f10, f32 f11, f32 f12, f32 f20, f32 f21, f32 f22 ) {
		m_vX.Set( f00, f01, f02 );
		m_vY.Set( f10, f11, f12 );
		m_vZ.Set( f20, f21, f22 );
	}

	FINLINE CFMtx33 &operator = ( const CFMtx33 &m ) { m_vX = m.m_vX; m_vY = m.m_vY; m_vZ = m.m_vZ; return *this; }
	FINLINE CFMtx33 &operator = ( const CFMtx43 &m );
	FINLINE CFMtx33 &operator = ( const CFMtx44 &m );

	using CFMtxOps<CFMtx33>::operator *;
	FINLINE CFVec3 operator * ( const CFVec3 &v ) const { return m_vX * v.x + m_vY * v.y + m_vZ * v.z; }
	FINLINE CFVec4 operator * ( const CFVec4 &v ) const { return CFVec4( *this * v.v3, 0.0f ); }
	FINLINE CFMtx33 operator * ( const CFMtx33 &m ) const { return CFMtx33( *this * m.m_vX, *this * m.m_vY, *this * m.m_vZ ); }

	CFMtx33 GetInverse( void ) const;
	CFMtx33 &Invert( void );

	// Stores the transpose of this matrix in rDestMtx.
	FINLINE CFMtx33 &Transpose( CFMtx33 &rDestMtx ) const {
		return rDestMtx = CFMtx33( aa[0][0], aa[1][0], aa[2][0], aa[0][1], aa[1][1], aa[2][1], aa[0][2], aa[1][2], aa[2][2] );
	}
	FINLINE CFMtx33 &Transpose( void ) { return Transpose( *this ); }

	// Removes the scale, if it is the same for all three axes.
	FINLINE CFMtx33 &UnitizeWithUniformScale( void ) { return *this *= m_vX.InvMag(); }

	FCLASS_STACKMEM_NOALIGN( CFMtx33 );
};


//--------------------------------------------------------------------
// CFMtx43
//--------------------------------------------------------------------

class CFMtx43 : public CFMtxOps<CFMtx43> {
public:
	enum { SIZE = 12 };

	union {
		f32 a[SIZE];
		f32 aa[4][3];
		struct { CFMtx33 m33; };
		struct { CFVec3 m_vX, m_vY, m_vZ; };
		struct { CFVec3 m_vRight, m_vUp, m_vFront, m_vPos; };
	};

	static const CFMtx43 m_IdentityMtx;

	FINLINE CFMtx43( void ) {}
	FINLINE CFMtx43( const CFVec3 &vRight, const CFVec3 &vUp, const CFVec3 &vFront, const CFVec3 &vPos = CFVec3( 0.0f, 0.0f, 0.0f ) ) {
		m_vX = vRight;
		m_vY = vUp;
		m_vZ = vFront;
		m_vPos = vPos;
	}
	FINLINE CFMtx43( const CFMtx33 &m ) { m33 = m; m_vPos.Zero(); }
	FINLINE CFMtx43( const CFMtx43 &m ) { *this = m; }
	FINLINE CFMtx43( const CFMtx44 &m ) { *this = m; }
	FINLINE CFMtx43( f32 f00, f32 f01, f32 f02, f32 f10, f32 f11, f32 f12, f32 f20, f32 f21, f32 f22, f32 f30, f32 f31, f32 f32_ ) {
		m_vX.Set( f00, f01, f02 );
		m_vY.Set( f10, f11, f12 );
		m_vZ.Set( f20, f21, f22 );
		m_vPos.Set( f30, f31, f32_ );
	}

	FINLINE CFMtx43 &operator = ( const CFMtx33 &m ) { m33 = m; return *this; }	// Leaves the position alone
	FINLINE CFMtx43 &operator = ( const CFMtx43 &m ) { m33 = m.m33; m_vPos = m.m_vPos; return *this; }
	FINLINE CFMtx43 &operator = ( const CFMtx44 &m );

	// Points move with the position, directions do not.
	FINLINE CFVec3 MultDir( const CFVec3 &v ) const { return m33 * v; }
	FINLINE CFVec3 MultPoint( const CFVec3 &v ) const { return m33 * v + m_vPos; }
	FINLINE CFVec4 MultDir( const CFVec4 &v ) const { return CFVec4( MultDir( v.v3 ), 0.0f ); }
	FINLINE CFVec4 MultPoint( const CFVec4 &v ) const { return CFVec4( MultDir( v.v3 ) + m_vPos * v.w, 0.0f ); }	// Loses w

	using CFMtxOps<CFMtx43>::operator *;
	FINLINE CFMtx43 operator * ( const CFMtx43 &m ) const { return CFMtx43( MultDir( m.m_vX ), MultDir( m.m_vY ), MultDir( m.m_vZ ), MultPoint( m.m_vPos ) ); }

	// Whether no two floats are further apart than fTolerance
	FINLINE BOOL TestTolerance( const CFMtx43 &m, f32 fTolerance = 0.0000001f ) const {
		for( int i = 0; i < SIZE; i++ ) {
			if( fmath_Abs( a[i] - m.a[i] ) > fmath_Abs( fTolerance ) ) {
				return FALSE;
			}
		}
		return TRUE;
	}

	CFMtx43 GetInverse( void ) const;
	CFMtx43 &Invert( void );

	// Pitch (X) is applied first, then yaw (Y), then roll (Z).
	void SetPitchYawRoll( f32 &rfPitchRadians, f32 &rfYawRadians, f32 &rfRollRadians );

	FCLASS_STACKMEM_NOALIGN( CFMtx43 );
};


//--------------------------------------------------------------------
// CFMtx44
//--------------------------------------------------------------------

class CFMtx44 : public CFMtxOps<CFMtx44> {
public:
	enum { SIZE = 16 };

	union {
		f32 a[SIZE];
		f32 aa[4][4];
		struct { CFVec4 m_vX, m_vY, m_vZ; };
		struct { CFVec4 m_vRight, m_vUp, m_vFront, m_vPos; };
	};

	static const CFMtx44 m_IdentityMtx;

	// Building one from anything smaller fills the fourth column with zeros. That
	// includes the position, where a 1 might be expected.
	FINLINE CFMtx44( void ) {}
	FINLINE CFMtx44( const CFVec3 &vRight, const CFVec3 &vUp, const CFVec3 &vFront, const CFVec3 &vPos = CFVec3( 0.0f, 0.0f, 0.0f ) ) { _Set( vRight, vUp, vFront, vPos ); }
	FINLINE CFMtx44( const CFVec4 &vRight, const CFVec4 &vUp, const CFVec4 &vFront, const CFVec4 &vPos = CFVec4( 0.0f, 0.0f, 0.0f, 1.0f ) ) { _Set( vRight, vUp, vFront, vPos ); }
	FINLINE CFMtx44( const CFMtx33 &m ) { *this = m; }
	FINLINE CFMtx44( const CFMtx43 &m ) { *this = m; }
	FINLINE CFMtx44( const CFMtx44 &m ) { *this = m; }
	FINLINE CFMtx44( f32 f00, f32 f01, f32 f02, f32 f03, f32 f10, f32 f11, f32 f12, f32 f13, f32 f20, f32 f21, f32 f22, f32 f23, f32 f30, f32 f31, f32 f32_, f32 f33 ) {
		m_vX.Set( f00, f01, f02, f03 );
		m_vY.Set( f10, f11, f12, f13 );
		m_vZ.Set( f20, f21, f22, f23 );
		m_vPos.Set( f30, f31, f32_, f33 );
	}

	FINLINE CFMtx44 &operator = ( const CFMtx33 &m ) { return _Set( m.m_vX, m.m_vY, m.m_vZ, CFVec4( 0.0f, 0.0f, 0.0f, 0.0f ) ); }
	FINLINE CFMtx44 &operator = ( const CFMtx43 &m ) { return _Set( m.m_vX, m.m_vY, m.m_vZ, m.m_vPos ); }
	FINLINE CFMtx44 &operator = ( const CFMtx44 &m ) { return _Set( m.m_vX, m.m_vY, m.m_vZ, m.m_vPos ); }

	// Points move with the position, directions do not. For a CFVec4 point, the
	// position counts w times.
	FINLINE CFVec4 MultDir( const CFVec4 &v ) const { return m_vX * v.x + m_vY * v.y + m_vZ * v.z; }
	FINLINE CFVec4 MultPoint( const CFVec4 &v ) const { return MultDir( v ) + m_vPos * v.w; }
	FINLINE CFVec3 MultDir( const CFVec3 &v ) const { return m_vX.v3 * v.x + m_vY.v3 * v.y + m_vZ.v3 * v.z; }
	FINLINE CFVec3 MultPoint( const CFVec3 &v ) const { return MultDir( v ) + m_vPos.v3; }

	using CFMtxOps<CFMtx44>::operator *;
	FINLINE CFMtx44 operator * ( const CFMtx44 &m ) const { return CFMtx44( MultPoint( m.m_vX ), MultPoint( m.m_vY ), MultPoint( m.m_vZ ), MultPoint( m.m_vPos ) ); }

	// Stores the transpose of this matrix in rDestMtx.
	FINLINE CFMtx44 &Transpose( CFMtx44 &rDestMtx ) const {
		__m128 mX = _mm_loadu_ps( aa[0] ), mY = _mm_loadu_ps( aa[1] ), mZ = _mm_loadu_ps( aa[2] ), mP = _mm_loadu_ps( aa[3] );
		_MM_TRANSPOSE4_PS( mX, mY, mZ, mP );
		_mm_storeu_ps( rDestMtx.aa[0], mX );
		_mm_storeu_ps( rDestMtx.aa[1], mY );
		_mm_storeu_ps( rDestMtx.aa[2], mZ );
		_mm_storeu_ps( rDestMtx.aa[3], mP );
		return rDestMtx;
	}
	FINLINE CFMtx44 &Transpose( void ) { return Transpose( *this ); }

	FCLASS_STACKMEM_NOALIGN( CFMtx44 );

private:
	template< class V >
	FINLINE CFMtx44 &_Set( const V &vX, const V &vY, const V &vZ, const V &vPos ) { m_vX = vX; m_vY = vY; m_vZ = vZ; m_vPos = vPos; return *this; }
	FINLINE CFMtx44 &_Set( const CFVec3 &vX, const CFVec3 &vY, const CFVec3 &vZ, const CFVec4 &vPos ) { m_vX = vX; m_vY = vY; m_vZ = vZ; m_vPos = vPos; return *this; }
};


FINLINE CFMtx33::CFMtx33( const CFMtx43 &m ) { *this = m.m33; }
FINLINE CFMtx33::CFMtx33( const CFMtx44 &m ) { *this = m; }
FINLINE CFMtx33 &CFMtx33::operator = ( const CFMtx43 &m ) { return *this = m.m33; }
FINLINE CFMtx33 &CFMtx33::operator = ( const CFMtx44 &m ) { m_vX = m.m_vX; m_vY = m.m_vY; m_vZ = m.m_vZ; return *this; }
FINLINE CFMtx43 &CFMtx43::operator = ( const CFMtx44 &m ) { m33 = m; m_vPos = m.m_vPos; return *this; }


//--------------------------------------------------------------------
// CFMtxAOps - what CFMtx43A and CFMtx44A have in common
//
// M is the matrix class itself. It supplies m_vX, m_vY, m_vZ, m_vP, aa[][] and its
// constants.
//--------------------------------------------------------------------

template< class M >
class CFMtxAOps : public CFMtxRotationOps<M> {
public:
	// TRUE is not always 1 here; see fmath_sse.h.
	FINLINE BOOL operator == ( const M &rM ) const { return fmath_sse_EqualResult( _Differences( rM ) ); }
	FINLINE BOOL operator != ( const M &rM ) const { return fmath_sse_NotEqualResult( _Differences( rM ) ); }

	FINLINE M &Set( const M &rM ) { return _Put( rM.m_vX._m, rM.m_vY._m, rM.m_vZ._m, rM.m_vP._m ); }
	FINLINE M &Zero( void ) { return Set( M::m_ZeroMtx ); }
	FINLINE M &Identity( void ) { return Set( M::m_IdentityMtx ); }

	// Scales everything, including the position.
	FINLINE M &Mul( const M &rM, f32 fVal ) {
		const __m128 mVal = _mm_set1_ps( fVal );
		return _Put( _mm_mul_ps( rM.m_vX._m, mVal ), _mm_mul_ps( rM.m_vY._m, mVal ), _mm_mul_ps( rM.m_vZ._m, mVal ), _mm_mul_ps( rM.m_vP._m, mVal ) );
	}
	FINLINE M &Mul( f32 fVal ) { return Mul( _Self(), fVal ); }

	// A quick number to tell matrices apart. Like Fang2's, it only looks at X.
	FINLINE u32 GenKey( void ) const {
		return fmath_FloatBits( _Self().aa[0][0] ) ^ fmath_FloatBits( _Self().aa[0][1] ) ^ fmath_FloatBits( _Self().aa[0][2] ) ^ fmath_FloatBits( _Self().aa[0][3] );
	}

	void ChangeEndian( void ) { for( int i = 0; i < 16; i++ ) { _Self().a[i] = fang_ConvertEndian( _Self().a[i] ); } }

protected:
	// Copies the rows before it writes any, as they may be rows of this matrix.
	FINLINE M &_Put( const __m128 &rX, const __m128 &rY, const __m128 &rZ, const __m128 &rP ) {
		const __m128 mX = rX, mY = rY, mZ = rZ, mP = rP;
		_Self().m_vX._m = mX;
		_Self().m_vY._m = mY;
		_Self().m_vZ._m = mZ;
		_Self().m_vP._m = mP;
		return _Self();
	}

private:
	FINLINE M &_Self( void ) { return static_cast<M &>( *this ); }
	FINLINE const M &_Self( void ) const { return static_cast<const M &>( *this ); }

	FINLINE __m128 _Differences( const M &rM ) const {
		const __m128 mXY = _mm_or_ps( _mm_cmpneq_ps( _Self().m_vX._m, rM.m_vX._m ), _mm_cmpneq_ps( _Self().m_vY._m, rM.m_vY._m ) );
		const __m128 mZP = _mm_or_ps( _mm_cmpneq_ps( _Self().m_vZ._m, rM.m_vZ._m ), _mm_cmpneq_ps( _Self().m_vP._m, rM.m_vP._m ) );
		return _mm_or_ps( mXY, mZP );
	}
};


//--------------------------------------------------------------------
// CFMtx44A
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFMtx44A : public CFMtxAOps<CFMtx44A> {
public:
	union {
		struct { CFVec4A m_vX, m_vY, m_vZ, m_vP; };
		struct { CFVec4A m_vRight, m_vUp, m_vFront, m_vPos; };
		struct { CFMtx44 m44; };
		f32 a[16];
		f32 aa[4][4];
	};

	static const CFMtx44A m_ZeroMtx;
	static const CFMtx44A m_IdentityMtx;

	FINLINE CFMtx44A( void ) {}
	FINLINE CFMtx44A( const CFVec3A &rRight, const CFVec3A &rUp, const CFVec3A &rFront, const CFVec3A &rPos ) { Set( rRight, rUp, rFront, rPos ); }	// Leaves the w's unset
	FINLINE CFMtx44A( const CFVec4A &rRight, const CFVec4A &rUp, const CFVec4A &rFront, const CFVec4A &rPos ) { Set( rRight, rUp, rFront, rPos ); }
	FINLINE CFMtx44A( const CFMtx44A &rM ) { Set( rM ); }
	FINLINE CFMtx44A( f32 f00, f32 f01, f32 f02, f32 f03, f32 f10, f32 f11, f32 f12, f32 f13, f32 f20, f32 f21, f32 f22, f32 f23, f32 f30, f32 f31, f32 f32_, f32 f33 ) {
		Set( f00, f01, f02, f03, f10, f11, f12, f13, f20, f21, f22, f23, f30, f31, f32_, f33 );
	}

	FINLINE CFMtx44A &operator = ( const CFMtx44A &rM ) { return Set( rM ); }

	using CFMtxAOps<CFMtx44A>::Set;
	FINLINE CFMtx44A &Set( const CFMtx33 &rM ) {
		return Set( CFVec4A( rM.m_vX.x, rM.m_vX.y, rM.m_vX.z, 0.0f ), CFVec4A( rM.m_vY.x, rM.m_vY.y, rM.m_vY.z, 0.0f ), CFVec4A( rM.m_vZ.x, rM.m_vZ.y, rM.m_vZ.z, 0.0f ), CFVec4A( 0.0f, 0.0f, 0.0f, 1.0f ) );
	}
	FINLINE CFMtx44A &Set( const CFMtx43 &rM ) { Set( rM.m33 ); m_vP.Set( rM.m_vPos ); return *this; }
	FINLINE CFMtx44A &Set( const CFMtx44 &rM ) { return _Put( _mm_loadu_ps( rM.aa[0] ), _mm_loadu_ps( rM.aa[1] ), _mm_loadu_ps( rM.aa[2] ), _mm_loadu_ps( rM.aa[3] ) ); }
	FINLINE CFMtx44A &Set( const CFVec4A &rRight, const CFVec4A &rUp, const CFVec4A &rFront, const CFVec4A &rPos ) { return _Put( rRight._m, rUp._m, rFront._m, rPos._m ); }
	FINLINE CFMtx44A &Set( f32 f00, f32 f01, f32 f02, f32 f03, f32 f10, f32 f11, f32 f12, f32 f13, f32 f20, f32 f21, f32 f22, f32 f23, f32 f30, f32 f31, f32 f32_, f32 f33 ) {
		return _Put( _mm_setr_ps( f00, f01, f02, f03 ), _mm_setr_ps( f10, f11, f12, f13 ), _mm_setr_ps( f20, f21, f22, f23 ), _mm_setr_ps( f30, f31, f32_, f33 ) );
	}

	// These two leave the fourth column alone.
	FINLINE CFMtx44A &Set( const CFVec3A &rRight, const CFVec3A &rUp, const CFVec3A &rFront, const CFVec3A &rPos ) { m_vX.Set( rRight ); m_vY.Set( rUp ); m_vZ.Set( rFront ); m_vP.Set( rPos ); return *this; }
	FINLINE CFMtx44A &Set( const CFMtx43A &rM );

	// Everything is worked out before the first write, so the destination may also be
	// one of the sources.
	using CFMtxAOps<CFMtx44A>::Mul;
	FINLINE CFMtx44A &Mul( const CFMtx44A &rM1, const CFMtx44A &rM2 ) { return _Put( rM1._MulXYZW( rM2.aa[0] ), rM1._MulXYZW( rM2.aa[1] ), rM1._MulXYZW( rM2.aa[2] ), rM1._MulXYZW( rM2.aa[3] ) ); }
	FINLINE CFMtx44A &Mul( const CFMtx44A &rM ) { return Mul( *this, rM ); }

	// Points move with the position, directions do not. For a CFVec4A point, the
	// position counts w times. (In Fang2, the CFVec4A forms that store to another
	// vector used x and y in place of z and w. Nothing called them.)
	FINLINE CFVec3A &MulPoint( CFVec3A &rRV, const CFVec3A &rV ) const { rRV._m = fmath_sse_ZeroW( fmath_sse_MulPoint( rV.a, m_vX._m, m_vY._m, m_vZ._m, m_vP._m ) ); return rRV; }
	FINLINE CFVec3A &MulDir( CFVec3A &rRV, const CFVec3A &rV ) const { rRV._m = fmath_sse_ZeroW( fmath_sse_MulDir( rV.a, m_vX._m, m_vY._m, m_vZ._m ) ); return rRV; }
	FINLINE CFVec4A &MulPoint( CFVec4A &rRV, const CFVec4A &rV ) const { rRV._m = _MulXYZW( rV.a ); return rRV; }
	FINLINE CFVec4A &MulDir( CFVec4A &rRV, const CFVec4A &rV ) const { rRV._m = fmath_sse_MulDir( rV.a, m_vX._m, m_vY._m, m_vZ._m ); return rRV; }
	FINLINE CFVec3A &MulPoint( CFVec3A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec3A &MulDir( CFVec3A &rV ) const { return MulDir( rV, rV ); }
	FINLINE CFVec4A &MulPoint( CFVec4A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec4A &MulDir( CFVec4A &rV ) const { return MulDir( rV, rV ); }

	CFMtx44A &ReceiveInverse( const CFMtx44A &rM );
	CFMtx44A &Invert( void );

	FINLINE CFMtx44A &ReceiveTranspose( const CFMtx44A &rM ) {
		__m128 mX = rM.m_vX._m, mY = rM.m_vY._m, mZ = rM.m_vZ._m, mP = rM.m_vP._m;
		_MM_TRANSPOSE4_PS( mX, mY, mZ, mP );
		return _Put( mX, mY, mZ, mP );
	}
	FINLINE CFMtx44A &Transpose( void ) { return ReceiveTranspose( *this ); }

	FCLASS_STACKMEM_ALIGN( CFMtx44A );

private:
	FINLINE __m128 _MulXYZW( const f32 *pfXYZW ) const { return fmath_sse_MulXYZW( pfXYZW, m_vX._m, m_vY._m, m_vZ._m, m_vP._m ); }
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFMtx43A
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFMtx43A : public CFMtxAOps<CFMtx43A> {
public:
	union {
		struct { CFVec3A m_vX, m_vY, m_vZ, m_vP; };
		struct { CFVec3A m_vRight, m_vUp, m_vFront, m_vPos; };
		struct { CFMtx44 m44; };
		struct { CFMtx44A m44a; };
		f32 a[16];
		f32 aa[4][4];
	};

	static const CFMtx43A m_ZeroMtx;
	static const CFMtx43A m_IdentityMtx;

	// Scratch matrices, which anyone may use for anything. They start as the identity.
	static CFMtx43A m_Temp;
	static CFMtx43A m_Xlat;
	static CFMtx43A m_RotX;
	static CFMtx43A m_RotY;
	static CFMtx43A m_RotZ;
	static CFMtx43A m_XlatRotX;
	static CFMtx43A m_XlatRotY;
	static CFMtx43A m_XlatRotZ;

	// All of the constructors that take numbers set the fourth column to zero.
	FINLINE CFMtx43A( void ) { m_vX.w = m_vY.w = m_vZ.w = m_vP.w = 0.0f; }
	FINLINE CFMtx43A( const CFVec3A &rRight, const CFVec3A &rUp, const CFVec3A &rFront, const CFVec3A &rPos ) { Set( rRight, rUp, rFront, rPos ); }
	FINLINE CFMtx43A( const CFMtx43A &rM ) { Set( rM ); }
	FINLINE CFMtx43A( f32 f00, f32 f01, f32 f02, f32 f10, f32 f11, f32 f12, f32 f20, f32 f21, f32 f22, f32 f30, f32 f31, f32 f32_ ) {
		Set( CFVec3A( f00, f01, f02 ), CFVec3A( f10, f11, f12 ), CFVec3A( f20, f21, f22 ), CFVec3A( f30, f31, f32_ ) );
	}

	FINLINE CFMtx43A &operator = ( const CFMtx43A &rM ) { return Set( rM ); }

	using CFMtxAOps<CFMtx43A>::Set;
	FINLINE CFMtx43A &Set( const CFVec3A &rRight, const CFVec3A &rUp, const CFVec3A &rFront, const CFVec3A &rPos ) { return _Put( rRight._m, rUp._m, rFront._m, rPos._m ); }

	// These leave the fourth column alone.
	FINLINE CFMtx43A &Set( const CFMtx33 &rM ) { return _SetXYZ( rM, CFVec3( 0.0f, 0.0f, 0.0f ) ); }
	FINLINE CFMtx43A &Set( const CFMtx43 &rM ) { return _SetXYZ( rM.m33, rM.m_vPos ); }
	FINLINE CFMtx43A &Set( f32 f00, f32 f01, f32 f02, f32 f10, f32 f11, f32 f12, f32 f20, f32 f21, f32 f22, f32 f30, f32 f31, f32 f32_ ) {
		return _SetXYZ( CFMtx33( f00, f01, f02, f10, f11, f12, f20, f21, f22 ), CFVec3( f30, f31, f32_ ) );
	}

	// The names with 33 leave the position alone.
	FINLINE CFMtx43A &Identity33( void ) { return _Put( m_IdentityMtx.m_vX._m, m_IdentityMtx.m_vY._m, m_IdentityMtx.m_vZ._m, m_vP._m ); }

	// Everything is worked out before the first write, so the destination may also be
	// one of the sources. RevMul puts the other matrix on the left.
	using CFMtxAOps<CFMtx43A>::Mul;
	FINLINE CFMtx43A &Mul( const CFMtx43A &rM1, const CFMtx43A &rM2 ) { return _Put( rM1._MulDir( rM2.aa[0] ), rM1._MulDir( rM2.aa[1] ), rM1._MulDir( rM2.aa[2] ), rM1._MulPoint( rM2.aa[3] ) ); }
	FINLINE CFMtx43A &Mul( const CFMtx43A &rM ) { return Mul( *this, rM ); }
	FINLINE CFMtx43A &RevMul( const CFMtx43A &rM ) { return Mul( rM, *this ); }

	FINLINE CFMtx43A &Mul33( const CFMtx43A &rM1, const CFMtx43A &rM2 ) { return _Put( rM1._MulDir( rM2.aa[0] ), rM1._MulDir( rM2.aa[1] ), rM1._MulDir( rM2.aa[2] ), m_vP._m ); }
	FINLINE CFMtx43A &Mul33( const CFMtx43A &rM ) { return Mul33( *this, rM ); }
	FINLINE CFMtx43A &RevMul33( const CFMtx43A &rM ) { return Mul33( rM, *this ); }

	FINLINE CFMtx43A &Mul33( const CFMtx43A &rM, f32 fVal ) {
		const __m128 mVal = _mm_set1_ps( fVal );
		return _Put( _mm_mul_ps( rM.m_vX._m, mVal ), _mm_mul_ps( rM.m_vY._m, mVal ), _mm_mul_ps( rM.m_vZ._m, mVal ), m_vP._m );
	}
	FINLINE CFMtx43A &Mul33( f32 fVal ) { return Mul33( *this, fVal ); }

	// Points move with the position, directions do not.
	FINLINE CFVec3A &MulPoint( CFVec3A &rRV, const CFVec3A &rV ) const { rRV._m = _MulPoint( rV.a ); return rRV; }
	FINLINE CFVec3A &MulDir( CFVec3A &rRV, const CFVec3A &rV ) const { rRV._m = _MulDir( rV.a ); return rRV; }
	FINLINE CFVec3A &MulPoint( CFVec3A &rV ) const { return MulPoint( rV, rV ); }
	FINLINE CFVec3A &MulDir( CFVec3A &rV ) const { return MulDir( rV, rV ); }
	FINLINE CFVec3 &MulPoint( CFVec3 &rRV, const CFVec3 &rV ) const { CFVec3A Result; Result._m = _MulPoint( rV.a ); return rRV = Result.v3; }

	// Quick inverses for a matrix that only rotates, moves and scales by the same
	// amount along each axis. The first pair measures the scale if asked to, and takes
	// it as 1 otherwise. The others take the scale squared, or 1 over that.
	FINLINE CFMtx43A &ReceiveAffineInverse( const CFMtx43A &rM, BOOL bProvidedMatrixMayNotHaveUnitScale ) {
		return ReceiveAffineInverse_KnowOOScale2( rM, bProvidedMatrixMayNotHaveUnitScale ? rM.m_vX.InvMagSq() : 1.0f );
	}
	FINLINE CFMtx43A &AffineInvert( BOOL bProvidedMatrixMayNotHaveUnitScale ) { return ReceiveAffineInverse( *this, bProvidedMatrixMayNotHaveUnitScale ); }
	FINLINE CFMtx43A &ReceiveAffineInverse_KnowScale2( const CFMtx43A &rM, f32 fScaleOfSourceMtx2 ) {
		return ReceiveAffineInverse_KnowOOScale2( rM, fScaleOfSourceMtx2 == 1.0f ? 1.0f : fmath_Inv( fScaleOfSourceMtx2 ) );
	}
	FINLINE CFMtx43A &AffineInvert_KnowScale2( f32 fScaleOfSourceMtx2 ) { return ReceiveAffineInverse_KnowScale2( *this, fScaleOfSourceMtx2 ); }
	FINLINE CFMtx43A &ReceiveAffineInverse_KnowOOScale2( const CFMtx43A &rM, f32 fOOScaleOfSourceMtx2 ) {
		const __m128 mPos = rM.m_vP._m;

		// Turning the rotation round is the same as transposing it.
		ReceiveTranspose33( rM );
		if( fOOScaleOfSourceMtx2 != 1.0f ) {
			Mul33( fOOScaleOfSourceMtx2 );
		}

		m_vP._m = _mm_mul_ps( mPos, _mm_set1_ps( -1.0f ) );
		MulDir( m_vP );
		return *this;
	}
	FINLINE CFMtx43A &AffineInvert_KnowOOScale2( f32 fOOScaleOfSourceMtx2 ) { return ReceiveAffineInverse_KnowOOScale2( *this, fOOScaleOfSourceMtx2 ); }

	// The inverse of any matrix that has one. Slower.
	CFMtx43A &ReceiveInverse( const CFMtx43A &rM );
	CFMtx43A &Invert( void );

	FINLINE CFMtx43A &ReceiveTranspose33( const CFMtx43A &rM ) {
		__m128 mX = rM.m_vX._m, mY = rM.m_vY._m, mZ = rM.m_vZ._m, mZero = _mm_setzero_ps();
		_MM_TRANSPOSE4_PS( mX, mY, mZ, mZero );
		return _Put( mX, mY, mZ, m_vP._m );
	}
	FINLINE CFMtx43A &Transpose33( void ) { return ReceiveTranspose33( *this ); }

	// Replaces the axes. Z is applied first, then X, then Y.
	void SetRotationYXZ( f32 fRadiansY, f32 fRadiansX, f32 fRadiansZ );

	// Replace the axes with unit axes whose Z points along a vector. The first two
	// keep X level. The third keeps Y as close as it can to what it was.
	CFMtx43A &UnitMtxFromUnitVec( const CFVec3A *pUnitVecZ );
	CFMtx43A &UnitMtxFromNonUnitVec( const CFVec3A *pVecZ );
	CFMtx43A &UnitMtxFromUnitVecPreserveAxes( const CFVec3A *pUnitVecZ );

	FCLASS_STACKMEM_ALIGN( CFMtx43A );

private:
	FINLINE CFMtx43A &_SetXYZ( const CFMtx33 &rAxes, const CFVec3 &rPos ) { m_vX.Set( rAxes.m_vX ); m_vY.Set( rAxes.m_vY ); m_vZ.Set( rAxes.m_vZ ); m_vP.Set( rPos ); return *this; }
	FINLINE __m128 _MulDir( const f32 *pfXYZ ) const { return fmath_sse_MulDir( pfXYZ, m_vX._m, m_vY._m, m_vZ._m ); }
	FINLINE __m128 _MulPoint( const f32 *pfXYZ ) const { return fmath_sse_MulPoint( pfXYZ, m_vX._m, m_vY._m, m_vZ._m, m_vP._m ); }
} FCLASS_ALIGN_SUFFIX;


FINLINE CFMtx44A &CFMtx44A::Set( const CFMtx43A &rM ) { return Set( rM.m_vX, rM.m_vY, rM.m_vZ, rM.m_vP ); }


// Ready-made rotations, by FmtxRotType_e
extern const CFMtx43A FMath_aRotMtx43A[FMTX_ROTTYPE_COUNT];


#endif
