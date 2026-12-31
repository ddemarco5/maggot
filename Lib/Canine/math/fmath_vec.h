//////////////////////////////////////////////////////////////////////////////////////
// fmath_vec.h - Canine maths: vectors.
//
//	CFVec2, CFVec3, CFVec4	plain floats, as they are stored in the game's data
//	CFVec3A, CFVec4A		aligned to 16 bytes, and use SSE
//
// CFVec3A has a fourth float, w. It should be zero, because comparing and unitizing
// include it. Functions that only write x, y and z leave it alone.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_VEC_H_
#define _FMATH_VEC_H_ 1

#include "fang.h"
#include "fmath_scalar.h"
#include "fmath_sse.h"


class CFVec3;
class CFVec4;
class CFVec3A;


//--------------------------------------------------------------------
// CFVecOps - what CFVec2, CFVec3 and CFVec4 have in common
//
// V is the vector class itself. It supplies a[], SIZE, Dot() and the operators that
// are used here.
//--------------------------------------------------------------------

template< class V >
class CFVecOps {
public:
	// Mag2 is the length squared, and InvMag is 1 / length.
	FINLINE f32 Mag2( void ) const { return _Self().Dot( _Self() ); }
	FINLINE f32 Mag( void ) const { return fmath_Sqrt( Mag2() ); }
	FINLINE f32 InvMag( void ) const { return fmath_InvSqrt( Mag2() ); }
	FINLINE f32 InvMag2( void ) const { return fmath_Inv( Mag2() ); }

	FINLINE V Unit( void ) const { return _Self() * InvMag(); }
	FINLINE V &Unitize( void ) { return _Self() *= InvMag(); }

	// Store the unit vector and return the length, or 1 / length. The Safe versions
	// store nothing and return -1 if the length is zero.
	FINLINE f32 ExtractUnitAndMag( V &rUnitVec ) const { const f32 fMag = Mag(); rUnitVec = _Self() * fmath_Inv( fMag ); return fMag; }
	FINLINE f32 ExtractUnitAndInvMag( V &rUnitVec ) const { const f32 fInvMag = InvMag(); rUnitVec = _Self() * fInvMag; return fInvMag; }
	FINLINE f32 SafeExtractUnitAndMag( V &rUnitVec ) const { return Mag() > 0.0f ? ExtractUnitAndMag( rUnitVec ) : -1.0f; }
	FINLINE f32 SafeExtractUnitAndInvMag( V &rUnitVec ) const { return SafeExtractUnitAndMag( rUnitVec ) > 0.0f ? fmath_Inv( Mag() ) : -1.0f; }

	// rVec0 at 0, rVec1 at 1
	FINLINE V &ReceiveLerpOf( f32 fUnitLerp, const V &rVec0, const V &rVec1 ) {
		return _Self() = rVec0 * ( 1.0f - fUnitLerp ) + rVec1 * fUnitLerp;
	}

	FINLINE V &operator -= ( const V &v ) { return _Self() = _Self() - v; }
	FINLINE V &operator += ( const V &v ) { return _Self() = _Self() + v; }
	FINLINE V &operator *= ( f32 fS ) { return _Self() = _Self() * fS; }
	FINLINE V &operator /= ( f32 fS ) { return _Self() = _Self() / fS; }

	FINLINE V operator / ( f32 fS ) const { return _Self() * fmath_Inv( fS ); }
	FINLINE BOOL operator != ( const V &v ) const { return !( _Self() == v ); }

	void ChangeEndian( void ) {
		for( int i = 0; i < V::SIZE; i++ ) {
			_Self().a[i] = fang_ConvertEndian( _Self().a[i] );
		}
	}

private:
	FINLINE V &_Self( void ) { return static_cast<V &>( *this ); }
	FINLINE const V &_Self( void ) const { return static_cast<const V &>( *this ); }
};


//--------------------------------------------------------------------
// CFVec2
//--------------------------------------------------------------------

class CFVec2 : public CFVecOps<CFVec2> {
public:
	enum { SIZE = 2 };

	union {
		struct { f32 x, y; };
		f32 a[SIZE];
	};

	static const CFVec2 m_Null;
	static const CFVec2 m_UnitAxisX;
	static const CFVec2 m_UnitAxisY;

	FINLINE CFVec2( void ) {}
	FINLINE CFVec2( f32 fX, f32 fY ) { x = fX; y = fY; }
	FINLINE CFVec2( const CFVec2 &v ) { x = v.x; y = v.y; }
	FINLINE CFVec2( const CFVec3 &v );
	FINLINE CFVec2( const CFVec4 &v );

	FINLINE CFVec2 &Set( f32 fX, f32 fY ) { x = fX; y = fY; return *this; }
	FINLINE CFVec2 &Zero( void ) { return Set( 0.0f, 0.0f ); }
	FINLINE CFVec2 &operator = ( const CFVec2 &v ) { return Set( v.x, v.y ); }
	FINLINE CFVec2 &operator = ( const CFVec3 &v );
	FINLINE CFVec2 &operator = ( const CFVec4 &v );

	using CFVecOps<CFVec2>::operator /;
	FINLINE CFVec2 operator - ( void ) const { return CFVec2( -x, -y ); }
	FINLINE CFVec2 operator + ( f32 fS ) const { return CFVec2( x + fS, y + fS ); }
	FINLINE CFVec2 operator - ( f32 fS ) const { return CFVec2( x - fS, y - fS ); }
	FINLINE CFVec2 operator * ( f32 fS ) const { return CFVec2( x * fS, y * fS ); }
	FINLINE CFVec2 operator + ( const CFVec2 &v ) const { return CFVec2( x + v.x, y + v.y ); }
	FINLINE CFVec2 operator - ( const CFVec2 &v ) const { return CFVec2( x - v.x, y - v.y ); }
	FINLINE CFVec2 operator * ( const CFVec2 &v ) const { return CFVec2( x * v.x, y * v.y ); }
	FINLINE CFVec2 operator / ( const CFVec2 &v ) const { return CFVec2( fmath_Div( x, v.x ), fmath_Div( y, v.y ) ); }
	FINLINE BOOL operator == ( const CFVec2 &v ) const { return x == v.x && y == v.y; }

	FINLINE f32 Dot( const CFVec2 &v ) const { return x * v.x + y * v.y; }

	// Component by component
	FINLINE CFVec2 &Min( const CFVec2 &v ) { return Set( FMATH_MIN( x, v.x ), FMATH_MIN( y, v.y ) ); }
	FINLINE CFVec2 &Max( const CFVec2 &v ) { return Set( FMATH_MAX( x, v.x ), FMATH_MAX( y, v.y ) ); }

	// From +Y towards +X
	FINLINE CFVec2 &Rotate( f32 fRadians ) { fmath_RotatePair( y, x, fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); return *this; }

	FCLASS_STACKMEM_NOALIGN( CFVec2 );
};


//--------------------------------------------------------------------
// CFVec3
//--------------------------------------------------------------------

class CFVec3 : public CFVecOps<CFVec3> {
public:
	enum { SIZE = 3 };

	union {
		struct { CFVec2 v2; };
		struct { f32 x, y, z; };
		f32 a[SIZE];
	};

	static const CFVec3 m_Null;
	static const CFVec3 m_UnitAxisX;
	static const CFVec3 m_UnitAxisY;
	static const CFVec3 m_UnitAxisZ;

	FINLINE CFVec3( void ) {}
	FINLINE CFVec3( f32 fX, f32 fY, f32 fZ ) { x = fX; y = fY; z = fZ; }
	FINLINE CFVec3( const CFVec2 &v, f32 fZ = 0.0f ) { x = v.x; y = v.y; z = fZ; }
	FINLINE CFVec3( const CFVec3 &v ) { x = v.x; y = v.y; z = v.z; }
	FINLINE CFVec3( const CFVec4 &v );

	FINLINE CFVec3 &Set( f32 fX, f32 fY, f32 fZ ) { x = fX; y = fY; z = fZ; return *this; }
	FINLINE CFVec3 &Zero( void ) { return Set( 0.0f, 0.0f, 0.0f ); }
	FINLINE CFVec3 &operator = ( const CFVec2 &v ) { return Set( v.x, v.y, 0.0f ); }
	FINLINE CFVec3 &operator = ( const CFVec3 &v ) { return Set( v.x, v.y, v.z ); }
	FINLINE CFVec3 &operator = ( const CFVec4 &v );

	using CFVecOps<CFVec3>::operator /;
	FINLINE CFVec3 operator - ( void ) const { return CFVec3( -x, -y, -z ); }
	FINLINE CFVec3 operator + ( f32 fS ) const { return CFVec3( x + fS, y + fS, z + fS ); }
	FINLINE CFVec3 operator - ( f32 fS ) const { return CFVec3( x - fS, y - fS, z - fS ); }
	FINLINE CFVec3 operator * ( f32 fS ) const { return CFVec3( x * fS, y * fS, z * fS ); }
	FINLINE CFVec3 operator + ( const CFVec3 &v ) const { return CFVec3( x + v.x, y + v.y, z + v.z ); }
	FINLINE CFVec3 operator - ( const CFVec3 &v ) const { return CFVec3( x - v.x, y - v.y, z - v.z ); }
	FINLINE CFVec3 operator * ( const CFVec3 &v ) const { return CFVec3( x * v.x, y * v.y, z * v.z ); }
	FINLINE CFVec3 operator / ( const CFVec3 &v ) const { return CFVec3( fmath_Div( x, v.x ), fmath_Div( y, v.y ), fmath_Div( z, v.z ) ); }
	FINLINE BOOL operator == ( const CFVec3 &v ) const { return x == v.x && y == v.y && z == v.z; }

	// The same operators by name, for code that is written for CFVec3A
	FINLINE CFVec3 &Add( const CFVec3 &rV1, const CFVec3 &rV2 ) { return *this = rV1 + rV2; }
	FINLINE CFVec3 &Add( const CFVec3 &rV, f32 fVal ) { return *this = rV + fVal; }
	FINLINE CFVec3 &Add( const CFVec3 &rV ) { return Add( *this, rV ); }
	FINLINE CFVec3 &Add( f32 fVal ) { return Add( *this, fVal ); }
	FINLINE CFVec3 &Sub( const CFVec3 &rV1, const CFVec3 &rV2 ) { return *this = rV1 - rV2; }
	FINLINE CFVec3 &Sub( const CFVec3 &rV, f32 fVal ) { return *this = rV - fVal; }
	FINLINE CFVec3 &Sub( const CFVec3 &rV ) { return Sub( *this, rV ); }
	FINLINE CFVec3 &Sub( f32 fVal ) { return Sub( *this, fVal ); }
	FINLINE CFVec3 &Mul( const CFVec3 &rV1, const CFVec3 &rV2 ) { return *this = rV1 * rV2; }
	FINLINE CFVec3 &Mul( const CFVec3 &rV, f32 fVal ) { return *this = rV * fVal; }
	FINLINE CFVec3 &Mul( const CFVec3 &rV ) { return Mul( *this, rV ); }
	FINLINE CFVec3 &Mul( f32 fVal ) { return Mul( *this, fVal ); }

	FINLINE f32 Dot( const CFVec3 &v ) const { return x * v.x + y * v.y + z * v.z; }
	FINLINE CFVec3 Cross( const CFVec3 &v ) const { return CFVec3( y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x ); }
	FINLINE CFVec3 UnitCross( const CFVec3 &v ) const { return Cross( v ).Unit(); }

	// The length along the ground, ignoring y. Unitizing this way sets y to zero.
	FINLINE f32 MagXZ2( void ) const { return x * x + z * z; }
	FINLINE f32 MagXZ( void ) const { return fmath_Sqrt( MagXZ2() ); }
	FINLINE f32 InvMagXZ( void ) const { return fmath_InvSqrt( MagXZ2() ); }
	FINLINE f32 InvMagXZ2( void ) const { return fmath_Inv( MagXZ2() ); }
	FINLINE CFVec3 UnitXZ( void ) const { const f32 fInvMag = InvMagXZ(); return CFVec3( x * fInvMag, y, z * fInvMag ); }	// Leaves y alone
	FINLINE CFVec3 &UnitizeXZ( void ) { return *this = UnitXZ(); }

	// Component by component
	FINLINE CFVec3 &Min( const CFVec3 &v ) { return Set( FMATH_MIN( x, v.x ), FMATH_MIN( y, v.y ), FMATH_MIN( z, v.z ) ); }
	FINLINE CFVec3 &Max( const CFVec3 &v ) { return Set( FMATH_MAX( x, v.x ), FMATH_MAX( y, v.y ), FMATH_MAX( z, v.z ) ); }

	FINLINE void RotateX( f32 fRadians ) { fmath_RotatePair( y, z, fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); }
	FINLINE void RotateY( f32 fRadians ) { fmath_RotatePair( z, x, fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); }

	// Bounces off a surface with the unit normal rNormal
	FINLINE CFVec3 &ReceiveReflection( const CFVec3 &rV, const CFVec3 &rNormal ) { return *this = rV + rNormal * ( -2.0f * rV.Dot( rNormal ) ); }
	FINLINE CFVec3 &Reflect( const CFVec3 &rNormal ) { return ReceiveReflection( *this, rNormal ); }

	FCLASS_STACKMEM_NOALIGN( CFVec3 );
};


//--------------------------------------------------------------------
// CFVec4
//--------------------------------------------------------------------

class CFVec4 : public CFVecOps<CFVec4> {
public:
	enum { SIZE = 4 };

	union {
		struct { CFVec2 v2; };
		struct { CFVec3 v3; };
		struct { f32 x, y, z, w; };
		f32 a[SIZE];
	};

	static const CFVec4 m_Null;
	static const CFVec4 m_UnitAxisX;
	static const CFVec4 m_UnitAxisY;
	static const CFVec4 m_UnitAxisZ;
	static const CFVec4 m_UnitAxisQ;	// w

	FINLINE CFVec4( void ) {}
	FINLINE CFVec4( f32 fX, f32 fY, f32 fZ, f32 fW ) { x = fX; y = fY; z = fZ; w = fW; }
	FINLINE CFVec4( const CFVec2 &v, f32 fZ = 0.0f, f32 fW = 0.0f ) { x = v.x; y = v.y; z = fZ; w = fW; }
	FINLINE CFVec4( const CFVec3 &v, f32 fW = 0.0f ) { x = v.x; y = v.y; z = v.z; w = fW; }
	FINLINE CFVec4( const CFVec4 &v ) { x = v.x; y = v.y; z = v.z; w = v.w; }

	FINLINE CFVec4 &Set( f32 fX, f32 fY, f32 fZ, f32 fW ) { x = fX; y = fY; z = fZ; w = fW; return *this; }
	FINLINE CFVec4 &Zero( void ) { return Set( 0.0f, 0.0f, 0.0f, 0.0f ); }
	FINLINE CFVec4 &operator = ( const CFVec2 &v ) { return Set( v.x, v.y, 0.0f, 0.0f ); }
	FINLINE CFVec4 &operator = ( const CFVec3 &v ) { return Set( v.x, v.y, v.z, 0.0f ); }
	FINLINE CFVec4 &operator = ( const CFVec4 &v ) { return Set( v.x, v.y, v.z, v.w ); }

	using CFVecOps<CFVec4>::operator /;
	using CFVecOps<CFVec4>::operator *=;
	FINLINE CFVec4 operator - ( void ) const { return CFVec4( -x, -y, -z, -w ); }
	FINLINE CFVec4 operator + ( f32 fS ) const { return CFVec4( x + fS, y + fS, z + fS, w + fS ); }
	FINLINE CFVec4 operator - ( f32 fS ) const { return CFVec4( x - fS, y - fS, z - fS, w - fS ); }
	FINLINE CFVec4 operator * ( f32 fS ) const { return CFVec4( x * fS, y * fS, z * fS, w * fS ); }
	FINLINE CFVec4 operator + ( const CFVec4 &v ) const { return CFVec4( x + v.x, y + v.y, z + v.z, w + v.w ); }
	FINLINE CFVec4 operator - ( const CFVec4 &v ) const { return CFVec4( x - v.x, y - v.y, z - v.z, w - v.w ); }
	FINLINE CFVec4 operator * ( const CFVec4 &v ) const { return CFVec4( x * v.x, y * v.y, z * v.z, w * v.w ); }
	FINLINE CFVec4 operator / ( const CFVec4 &v ) const { return CFVec4( fmath_Div( x, v.x ), fmath_Div( y, v.y ), fmath_Div( z, v.z ), fmath_Div( w, v.w ) ); }
	FINLINE CFVec4 &operator *= ( const CFVec4 &v ) { return *this = *this * v; }
	FINLINE BOOL operator == ( const CFVec4 &v ) const { return x == v.x && y == v.y && z == v.z && w == v.w; }

	FINLINE f32 Dot( const CFVec4 &v ) const { return x * v.x + y * v.y + z * v.z + w * v.w; }

	FCLASS_STACKMEM_NOALIGN( CFVec4 );
};


FINLINE CFVec2::CFVec2( const CFVec3 &v ) { x = v.x; y = v.y; }
FINLINE CFVec2::CFVec2( const CFVec4 &v ) { x = v.x; y = v.y; }
FINLINE CFVec3::CFVec3( const CFVec4 &v ) { x = v.x; y = v.y; z = v.z; }

FINLINE CFVec2 &CFVec2::operator = ( const CFVec3 &v ) { return Set( v.x, v.y ); }
FINLINE CFVec2 &CFVec2::operator = ( const CFVec4 &v ) { return Set( v.x, v.y ); }
FINLINE CFVec3 &CFVec3::operator = ( const CFVec4 &v ) { return Set( v.x, v.y, v.z ); }


//--------------------------------------------------------------------
// CFVecAOps - what CFVec3A and CFVec4A have in common
//
// V is the vector class itself. It supplies _m, x, y, z, MagSq(), its constants and
// SafeMagSq(), the length squared below which the Safe functions give up.
//
// Most functions come in two forms. One stores the result for its arguments in this
// vector. The other leaves out the first argument, and uses this vector for it.
//--------------------------------------------------------------------

template< class V >
class CFVecAOps {
public:
	// TRUE is not always 1 here; see fmath_sse.h.
	FINLINE BOOL operator == ( const V &rV ) const { return fmath_sse_EqualResult( _mm_cmpneq_ps( _M(), rV._m ) ); }
	FINLINE BOOL operator != ( const V &rV ) const { return fmath_sse_NotEqualResult( _mm_cmpneq_ps( _M(), rV._m ) ); }

	FINLINE V &Zero( void ) { return _Put( _mm_setzero_ps() ); }

	// Component by component
	FINLINE V &Add( const V &rV1, const V &rV2 ) { return _Put( _mm_add_ps( rV1._m, rV2._m ) ); }
	FINLINE V &Add( const V &rV ) { return Add( _Self(), rV ); }
	FINLINE V &Sub( const V &rV1, const V &rV2 ) { return _Put( _mm_sub_ps( rV1._m, rV2._m ) ); }
	FINLINE V &Sub( const V &rV ) { return Sub( _Self(), rV ); }
	FINLINE V &Mul( const V &rV1, const V &rV2 ) { return _Put( _mm_mul_ps( rV1._m, rV2._m ) ); }
	FINLINE V &Mul( const V &rV ) { return Mul( _Self(), rV ); }

	// rV - this
	FINLINE V &RevSub( const V &rV ) { return Sub( rV, _Self() ); }

	FINLINE V &ReceiveNegative( const V &rV ) { return Mul( rV, V::m_NegOnes ); }
	FINLINE V &Negate( void ) { return ReceiveNegative( _Self() ); }

	FINLINE V &Min( const V &rV1, const V &rV2 ) { return _Put( _mm_min_ps( rV1._m, rV2._m ) ); }
	FINLINE V &Max( const V &rV1, const V &rV2 ) { return _Put( _mm_max_ps( rV1._m, rV2._m ) ); }

	FINLINE V &ClampMin( const V &rTestV, const V &rMinV ) { return Max( rTestV, rMinV ); }
	FINLINE V &ClampMax( const V &rTestV, const V &rMaxV ) { return Min( rTestV, rMaxV ); }
	FINLINE V &Clamp( const V &rTestV, const V &rMinV, const V &rMaxV ) { return _Put( _mm_max_ps( _mm_min_ps( rTestV._m, rMaxV._m ), rMinV._m ) ); }
	FINLINE V &Clamp0( const V &rTestV ) { return ClampMin( rTestV, V::m_Null ); }
	FINLINE V &Clamp1( const V &rTestV ) { return ClampMax( rTestV, V::m_Ones ); }
	FINLINE V &Clamp01( const V &rTestV ) { return Clamp( rTestV, V::m_Null, V::m_Ones ); }
	FINLINE V &ClampNeg1( const V &rTestV ) { return ClampMin( rTestV, V::m_NegOnes ); }
	FINLINE V &ClampNeg1Pos1( const V &rTestV ) { return Clamp( rTestV, V::m_NegOnes, V::m_Ones ); }

	FINLINE V &ClampMin( const V &rMinV ) { return ClampMin( _Self(), rMinV ); }
	FINLINE V &ClampMax( const V &rMaxV ) { return ClampMax( _Self(), rMaxV ); }
	FINLINE V &Clamp( const V &rMinV, const V &rMaxV ) { return Clamp( _Self(), rMinV, rMaxV ); }
	FINLINE V &Clamp0( void ) { return Clamp0( _Self() ); }
	FINLINE V &Clamp1( void ) { return Clamp1( _Self() ); }
	FINLINE V &Clamp01( void ) { return Clamp01( _Self() ); }
	FINLINE V &ClampNeg1( void ) { return ClampNeg1( _Self() ); }
	FINLINE V &ClampNeg1Pos1( void ) { return ClampNeg1Pos1( _Self() ); }

	// rV1 at 0, rV2 at 1
	FINLINE V &Lerp( f32 fUnitVal, const V &rV1, const V &rV2 ) {
		return _Put( _mm_add_ps( _mm_mul_ps( _mm_sub_ps( rV2._m, rV1._m ), _mm_set1_ps( fUnitVal ) ), rV1._m ) );
	}

	// Lengths and distances. Sq is the square, and Inv is 1 over the result.
	FINLINE f32 Mag( void ) const { return fmath_Sqrt( _Self().MagSq() ); }
	FINLINE f32 InvMag( void ) const { return fmath_InvSqrt( _Self().MagSq() ); }
	FINLINE f32 InvMagSq( void ) const { return fmath_Inv( _Self().MagSq() ); }
	FINLINE f32 Dist( const V &rV ) const { return _To( rV ).Mag(); }
	FINLINE f32 DistSq( const V &rV ) const { return _To( rV ).MagSq(); }

	// The unit vector in the direction of rV
	FINLINE V &ReceiveUnit( const V &rV ) {
		_Put( _mm_mul_ps( rV._m, _mm_rsqrt_ps( fmath_sse_MagSqSplat( rV._m ) ) ) );
		FMATH_CLASS_DEBUG_FCHECK( _Self() );
		return _Self();
	}
	FINLINE V &Unitize( void ) { return ReceiveUnit( _Self() ); }

	// Store the unit vector and return the length of rV, or 1 / length. The Safe
	// versions store nothing and return -1 if rV is too short.
	FINLINE f32 UnitAndInvMag( const V &rV ) { return _PutScaled( rV, rV.UnitScale() ); }
	FINLINE f32 UnitAndMag( const V &rV ) { return fmath_Inv( UnitAndInvMag( rV ) ); }
	FINLINE f32 SafeUnitAndInvMag( const V &rV ) { const f32 fMagSq = rV.MagSq(); return fMagSq > V::SafeMagSq() ? _PutScaled( rV, fmath_InvSqrt( fMagSq ) ) : -1.0f; }
	FINLINE f32 SafeUnitAndMag( const V &rV ) { const f32 fInvMag = SafeUnitAndInvMag( rV ); return fInvMag < 0.0f ? fInvMag : fmath_Inv( fInvMag ); }

	// The same along the ground, ignoring y
	FINLINE f32 MagSqXZ( void ) const { return _Self().x * _Self().x + _Self().z * _Self().z; }
	FINLINE f32 MagXZ( void ) const { return fmath_Sqrt( MagSqXZ() ); }
	FINLINE f32 InvMagXZ( void ) const { return fmath_InvSqrt( MagSqXZ() ); }
	FINLINE f32 InvMagSqXZ( void ) const { return fmath_Inv( MagSqXZ() ); }
	FINLINE f32 DistXZ( const V &rV ) const { return _To( rV ).MagXZ(); }
	FINLINE f32 DistSqXZ( const V &rV ) const { return _To( rV ).MagSqXZ(); }

	// These four keep the y and w of rV,
	FINLINE f32 UnitAndInvMagXZ( const V &rV ) { return _PutScaledXZ( rV, rV.InvMagXZ() ); }
	FINLINE f32 UnitAndMagXZ( const V &rV ) { return fmath_Inv( UnitAndInvMagXZ( rV ) ); }
	FINLINE f32 SafeUnitAndInvMagXZ( const V &rV ) { return rV.MagSqXZ() > 0.0f ? UnitAndInvMagXZ( rV ) : -1.0f; }
	FINLINE f32 SafeUnitAndMagXZ( const V &rV ) { return rV.MagSqXZ() > 0.0f ? UnitAndMagXZ( rV ) : -1.0f; }

	// this one keeps its own,
	FINLINE V &UnitizeXZ( void ) { _PutScaledXZ( _Self(), InvMagXZ() ); return _Self(); }

	// and this one sets them to zero.
	FINLINE V &ReceiveUnitXZ( const V &rV ) {
		const f32 fInvMag = rV.InvMagXZ();
		return _Put( _mm_set_ps( 0.0f, rV.z * fInvMag, 0.0f, rV.x * fInvMag ) );
	}

	// Rotations about an axis, which leave w alone. RotateX turns +Y towards +Z,
	// RotateY turns +Z towards +X, and RotateZ turns +X towards +Y.
	FINLINE V &RotateX( f32 fSin, f32 fCos ) { fmath_RotatePair( _Self().y, _Self().z, fSin, fCos ); return _Self(); }
	FINLINE V &RotateY( f32 fSin, f32 fCos ) { fmath_RotatePair( _Self().z, _Self().x, fSin, fCos ); return _Self(); }
	FINLINE V &RotateZ( f32 fSin, f32 fCos ) { fmath_RotatePair( _Self().x, _Self().y, fSin, fCos ); return _Self(); }
	FINLINE V &RotateX( f32 fRadians ) { return RotateX( fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); }
	FINLINE V &RotateY( f32 fRadians ) { return RotateY( fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); }
	FINLINE V &RotateZ( f32 fRadians ) { return RotateZ( fmath_Sin( fRadians ), fmath_Cos( fRadians ) ); }
	FINLINE V &ReceiveRotationX( const V &rV, f32 fSin, f32 fCos ) { return _PutXYZ( rV ).RotateX( fSin, fCos ); }
	FINLINE V &ReceiveRotationY( const V &rV, f32 fSin, f32 fCos ) { return _PutXYZ( rV ).RotateY( fSin, fCos ); }
	FINLINE V &ReceiveRotationZ( const V &rV, f32 fSin, f32 fCos ) { return _PutXYZ( rV ).RotateZ( fSin, fCos ); }
	FINLINE V &ReceiveRotationX( const V &rV, f32 fRadians ) { return _PutXYZ( rV ).RotateX( fRadians ); }
	FINLINE V &ReceiveRotationY( const V &rV, f32 fRadians ) { return _PutXYZ( rV ).RotateY( fRadians ); }
	FINLINE V &ReceiveRotationZ( const V &rV, f32 fRadians ) { return _PutXYZ( rV ).RotateZ( fRadians ); }

	void ChangeEndian( void ) {
		for( int i = 0; i < 4; i++ ) {
			_Self().a[i] = fang_ConvertEndian( _Self().a[i] );
		}
	}

private:
	FINLINE V &_Self( void ) { return static_cast<V &>( *this ); }
	FINLINE const V &_Self( void ) const { return static_cast<const V &>( *this ); }

	FINLINE const __m128 &_M( void ) const { return _Self()._m; }
	FINLINE V &_Put( __m128 m ) { _Self()._m = m; return _Self(); }
	FINLINE V &_PutXYZ( const V &rV ) { return _Self().Set( rV.x, rV.y, rV.z ); }
	FINLINE V _To( const V &rV ) const { V Delta; Delta.Sub( rV, _Self() ); return Delta; }

	// These two return fScale.
	FINLINE f32 _PutScaled( const V &rV, f32 fScale ) {
		_Put( _mm_mul_ps( rV._m, _mm_set1_ps( fScale ) ) );
		FMATH_CLASS_DEBUG_FCHECK( _Self() );
		return fScale;
	}

	FINLINE f32 _PutScaledXZ( const V &rV, f32 fScale ) {
		_Put( rV._m );
		_Self().x *= fScale;
		_Self().z *= fScale;
		return fScale;
	}
};


//--------------------------------------------------------------------
// CFVec4A
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFVec4A : public CFVecAOps<CFVec4A> {
private:
	typedef CFVecAOps<CFVec4A> _Ops;

public:
	union {
		__m128 _m;
		struct { f32 x, y, z, w; };
		struct { CFVec2 v2; };
		struct { CFVec3 v3; };
		struct { CFVec4 v4; };
		f32 a[4];
	};

	static const CFVec4A m_Null;
	static const CFVec4A m_NullW1;
	static const CFVec4A m_Ones;
	static const CFVec4A m_NegOnes;
	static const CFVec4A m_NegOnesW0;
	static const CFVec4A m_NegOnesW1;
	static const CFVec4A m_UnitAxisX;
	static const CFVec4A m_UnitAxisY;
	static const CFVec4A m_UnitAxisZ;
	static const CFVec4A m_UnitAxisW;
	static const CFVec4A m_HalfVec;
	static const CFVec4A m_NegHalfVec;
	static const CFVec4A m_DoubleVec;
	static const CFVec4A m_NegDoubleVec;

	FINLINE CFVec4A( void ) {}
	FINLINE CFVec4A( const CFVec4A &rV ) { _m = rV._m; }
	FINLINE CFVec4A( f32 fVal ) { _m = _mm_set1_ps( fVal ); }
	FINLINE CFVec4A( f32 fX, f32 fY, f32 fZ ) { x = fX; y = fY; z = fZ; }	// Leaves w unset
	FINLINE CFVec4A( f32 fX, f32 fY, f32 fZ, f32 fW ) { _m = _mm_setr_ps( fX, fY, fZ, fW ); }
	FINLINE CFVec4A( const f32 *pfArray4 ) { _m = _mm_loadu_ps( pfArray4 ); }
	FINLINE CFVec4A( u32 nBitMaskX, u32 nBitMaskY, u32 nBitMaskZ, u32 nBitMaskW ) { SetBitMask( nBitMaskX, nBitMaskY, nBitMaskZ, nBitMaskW ); }

	FINLINE CFVec4A &operator = ( const CFVec4A &rV ) { _m = rV._m; return *this; }

	// The ones that take less than four components leave the others alone.
	FINLINE CFVec4A &Set( const CFVec2 &rV ) { x = rV.x; y = rV.y; return *this; }
	FINLINE CFVec4A &Set( const CFVec3 &rV ) { return Set( rV.x, rV.y, rV.z ); }
	FINLINE CFVec4A &Set( const CFVec3A &rV );
	FINLINE CFVec4A &Set( const CFVec4 &rV ) { _m = _mm_loadu_ps( rV.a ); return *this; }
	FINLINE CFVec4A &Set( const CFVec4A &rV ) { _m = rV._m; return *this; }
	FINLINE CFVec4A &Set( f32 fVal ) { _m = _mm_set1_ps( fVal ); return *this; }
	FINLINE CFVec4A &Set( f32 fX, f32 fY, f32 fZ ) { x = fX; y = fY; z = fZ; return *this; }
	FINLINE CFVec4A &Set( f32 fX, f32 fY, f32 fZ, f32 fW ) { x = fX; y = fY; z = fZ; w = fW; return *this; }
	FINLINE CFVec4A &Set( const f32 *pfArray4 ) { _m = _mm_loadu_ps( pfArray4 ); return *this; }
	FINLINE CFVec4A &SetBitMask( u32 nBitMaskX, u32 nBitMaskY, u32 nBitMaskZ, u32 nBitMaskW ) {
		_m = _mm_castsi128_ps( _mm_setr_epi32( (int)nBitMaskX, (int)nBitMaskY, (int)nBitMaskZ, (int)nBitMaskW ) );
		return *this;
	}
	FINLINE CFVec4A &ZeroW1( void ) { return Set( m_UnitAxisW ); }

	// With one number for all components
	using _Ops::Add;
	using _Ops::Sub;
	using _Ops::RevSub;
	using _Ops::Mul;
	FINLINE CFVec4A &Add( const CFVec4A &rV, f32 fVal ) { _m = _mm_add_ps( rV._m, _mm_set1_ps( fVal ) ); return *this; }
	FINLINE CFVec4A &Add( f32 fVal ) { return Add( *this, fVal ); }
	FINLINE CFVec4A &Sub( const CFVec4A &rV, f32 fVal ) { _m = _mm_sub_ps( _mm_set1_ps( fVal ), rV._m ); return *this; }	// fVal - rV, as in Fang2 but unlike CFVec3A!
	FINLINE CFVec4A &Sub( f32 fVal ) { _m = _mm_sub_ps( _m, _mm_set1_ps( fVal ) ); return *this; }							// this - fVal
	FINLINE CFVec4A &RevSub( f32 fVal ) { _m = _mm_sub_ps( _mm_set1_ps( fVal ), _m ); return *this; }						// fVal - this
	FINLINE CFVec4A &Mul( const CFVec4A &rV, f32 fVal ) { _m = _mm_mul_ps( rV._m, _mm_set1_ps( fVal ) ); return *this; }
	FINLINE CFVec4A &Mul( f32 fVal ) { return Mul( *this, fVal ); }

	// Fast, approximate division
	FINLINE CFVec4A &ReceiveInverse( const CFVec4A &rV ) { return _PutChecked( _mm_rcp_ps( rV._m ) ); }
	FINLINE CFVec4A &Invert( void ) { return ReceiveInverse( *this ); }
	FINLINE CFVec4A &SetToInverse( f32 fVal ) { return _PutChecked( _mm_rcp_ps( _mm_set1_ps( fVal ) ) ); }
	FINLINE CFVec4A &Div( const CFVec4A &rV1, const CFVec4A &rV2 ) { return _PutChecked( _mm_mul_ps( rV1._m, _mm_rcp_ps( rV2._m ) ) ); }
	FINLINE CFVec4A &Div( const CFVec4A &rV ) { return Div( *this, rV ); }
	FINLINE CFVec4A &Div( const CFVec4A &rV, f32 fVal ) { return _PutChecked( _mm_mul_ps( rV._m, _mm_rcp_ps( _mm_set1_ps( fVal ) ) ) ); }
	FINLINE CFVec4A &Div( f32 fVal ) { return Div( *this, fVal ); }

	FINLINE f32 Dot( const CFVec4A &rV ) const { return x * rV.x + y * rV.y + z * rV.z + w * rV.w; }
	FINLINE f32 MagSq( void ) const { return Dot( *this ); }
	FINLINE f32 UnitScale( void ) const { return _mm_cvtss_f32( _mm_rsqrt_ss( fmath_sse_MagSqSplat( _m ) ) ); }
	static FINLINE f32 SafeMagSq( void ) { return 0.0f; }

	// The cross product of x, y and z. Sets w to zero.
	FINLINE CFVec4A &Cross( const CFVec4A &rV1, const CFVec4A &rV2 ) { return Set( CFVec4( rV1.v3.Cross( rV2.v3 ), 0.0f ) ); }
	FINLINE CFVec4A &Cross( const CFVec4A &rV ) { return Cross( *this, rV ); }
	FINLINE CFVec4A &UnitCross( const CFVec4A &rV1, const CFVec4A &rV2 ) { return Cross( rV1, rV2 ).Unitize(); }
	FINLINE CFVec4A &UnitCross( const CFVec4A &rV ) { return Cross( *this, rV ).Unitize(); }
	FINLINE CFVec4A &Cross( const CFVec3A &rV1, const CFVec3A &rV2 );
	FINLINE CFVec4A &Cross( const CFVec3A &rV );
	FINLINE CFVec4A &UnitCross( const CFVec3A &rV1, const CFVec3A &rV2 );
	FINLINE CFVec4A &UnitCross( const CFVec3A &rV );

	// A quick number to tell vectors apart
	FINLINE u32 GenKey( void ) const { return fmath_FloatBits( x ) ^ fmath_FloatBits( y ) ^ fmath_FloatBits( z ) ^ fmath_FloatBits( w ); }

	// Returns the first bad component's result, or OK.
	FMathFcheckResult_e FCheck( void ) const;

	FCLASS_STACKMEM_ALIGN( CFVec4A );

private:
	FINLINE CFVec4A &_PutChecked( __m128 m ) { _m = m; FMATH_CLASS_DEBUG_FCHECK( *this ); return *this; }
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFVec3A
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFVec3A : public CFVecAOps<CFVec3A> {
private:
	typedef CFVecAOps<CFVec3A> _Ops;

public:
	union {
		__m128 _m;
		struct { f32 x, y, z, w; };
		struct { CFVec2 v2; };
		struct { CFVec3 v3; };
		struct { CFVec4A v4a; };
		f32 a[4];
	};

	static const CFVec3A m_Null;
	static const CFVec3A m_Ones;
	static const CFVec3A m_NegOnes;
	static const CFVec3A m_UnitAxisX;
	static const CFVec3A m_UnitAxisY;
	static const CFVec3A m_UnitAxisZ;
	static const CFVec3A m_HalfVec;
	static const CFVec3A m_NegHalfVec;
	static const CFVec3A m_DoubleVec;
	static const CFVec3A m_NegDoubleVec;

	// All of the constructors set w to zero.
	FINLINE CFVec3A( void ) { w = 0.0f; }
	FINLINE CFVec3A( const CFVec3 &rV ) { _m = _mm_setr_ps( rV.x, rV.y, rV.z, 0.0f ); }
	FINLINE CFVec3A( const CFVec3A &rV ) { _m = rV._m; }
	FINLINE CFVec3A( f32 fVal ) { _m = _mm_setr_ps( fVal, fVal, fVal, 0.0f ); }
	FINLINE CFVec3A( f32 fX, f32 fY, f32 fZ ) { _m = _mm_setr_ps( fX, fY, fZ, 0.0f ); }
	FINLINE CFVec3A( const f32 *pfArray3 ) { _m = _mm_setr_ps( pfArray3[0], pfArray3[1], pfArray3[2], 0.0f ); }
	FINLINE CFVec3A( u32 nBitMaskX, u32 nBitMaskY, u32 nBitMaskZ ) { w = 0.0f; SetBitMask( nBitMaskX, nBitMaskY, nBitMaskZ ); }

	FINLINE CFVec3A &operator = ( const CFVec3A &rV ) { _m = rV._m; return *this; }

	FINLINE f32 GetY( void ) { return y; }

	FINLINE CFVec3A &Set( const CFVec3A &rV ) { _m = rV._m; return *this; }
	FINLINE CFVec3A &Set( const CFVec4A &rV ) { _m = fmath_sse_ZeroW( rV._m ); return *this; }

	// These leave w alone.
	FINLINE CFVec3A &Set( const CFVec2 &rV ) { x = rV.x; y = rV.y; return *this; }
	FINLINE CFVec3A &Set( const CFVec3 &rV ) { return Set( rV.x, rV.y, rV.z ); }
	FINLINE CFVec3A &Set( const CFVec4 &rV ) { return Set( rV.x, rV.y, rV.z ); }
	FINLINE CFVec3A &Set( f32 fVal ) { return Set( fVal, fVal, fVal ); }
	FINLINE CFVec3A &Set( f32 fX, f32 fY, f32 fZ ) { x = fX; y = fY; z = fZ; return *this; }
	FINLINE CFVec3A &Set( const f32 *pfArray3 ) { return Set( pfArray3[0], pfArray3[1], pfArray3[2] ); }
	FINLINE CFVec3A &SetBitMask( u32 nBitMaskX, u32 nBitMaskY, u32 nBitMaskZ ) {
		_m = _mm_castsi128_ps( _mm_setr_epi32( (int)nBitMaskX, (int)nBitMaskY, (int)nBitMaskZ, (int)fmath_FloatBits( w ) ) );
		return *this;
	}

	// A unit vector in a random direction
	CFVec3A &SetUnitRandom( void );

	// With one number for x, y and z. These leave w alone.
	using _Ops::Add;
	using _Ops::Sub;
	using _Ops::RevSub;
	using _Ops::Mul;
	FINLINE CFVec3A &Add( const CFVec3A &rV, f32 fVal ) { return Set( rV.x + fVal, rV.y + fVal, rV.z + fVal ); }
	FINLINE CFVec3A &Add( f32 fVal ) { return Add( *this, fVal ); }
	FINLINE CFVec3A &Sub( const CFVec3A &rV, f32 fVal ) { return Set( rV.x - fVal, rV.y - fVal, rV.z - fVal ); }
	FINLINE CFVec3A &Sub( f32 fVal ) { return Sub( *this, fVal ); }
	FINLINE CFVec3A &RevSub( f32 fVal ) { return Set( fVal - x, fVal - y, fVal - z ); }
	FINLINE CFVec3A &Mul( const CFVec3A &rV, f32 fVal ) { return Set( rV.x * fVal, rV.y * fVal, rV.z * fVal ); }
	FINLINE CFVec3A &Mul( f32 fVal ) { return Mul( *this, fVal ); }

	// Fast, approximate division
	FINLINE CFVec3A &ReceiveInverse( const CFVec3A &rV ) { return _PutChecked( fmath_sse_ZeroW( _InvXYZ( rV ) ) ); }
	FINLINE CFVec3A &Invert( void ) { return ReceiveInverse( *this ); }
	FINLINE CFVec3A &SetToInverse( f32 fVal ) { return _PutChecked( fmath_sse_ZeroW( _mm_rcp_ps( _mm_set1_ps( fVal ) ) ) ); }
	FINLINE CFVec3A &Div( const CFVec3A &rV1, const CFVec3A &rV2 ) { return _PutChecked( _mm_mul_ps( rV1._m, _InvXYZ( rV2 ) ) ); }
	FINLINE CFVec3A &Div( const CFVec3A &rV ) { return Div( *this, rV ); }
	FINLINE CFVec3A &Div( const CFVec3A &rV, f32 fVal ) { Mul( rV, fmath_Inv( fVal ) ); FMATH_CLASS_DEBUG_FCHECK( *this ); return *this; }
	FINLINE CFVec3A &Div( f32 fVal ) { return Div( *this, fVal ); }

	FINLINE f32 Dot( const CFVec3A &rV ) const { return x * rV.x + y * rV.y + z * rV.z; }
	FINLINE f32 MagSq( void ) const { return Dot( *this ); }
	FINLINE f32 UnitScale( void ) const { return InvMag(); }
	static FINLINE f32 SafeMagSq( void ) { return FMATH_POS_EPSILON; }
	FINLINE f32 InvDist( const CFVec3A &rV ) const { return fmath_InvSqrt( DistSq( rV ) ); }
	FINLINE f32 InvDistSq( const CFVec3A &rV ) const { return fmath_Inv( DistSq( rV ) ); }

	// Leaves w alone.
	FINLINE CFVec3A &Cross( const CFVec3A &rV1, const CFVec3A &rV2 ) { return Set( rV1.v3.Cross( rV2.v3 ) ); }
	FINLINE CFVec3A &Cross( const CFVec3A &rV ) { return Cross( *this, rV ); }
	FINLINE CFVec3A &UnitCross( const CFVec3A &rV1, const CFVec3A &rV2 ) { return Cross( rV1, rV2 ).Unitize(); }
	FINLINE CFVec3A &UnitCross( const CFVec3A &rV ) { return Cross( *this, rV ).Unitize(); }
	FINLINE CFVec3A &Cross( const CFVec4A &rV1, const CFVec4A &rV2 ) { return Set( rV1.v3.Cross( rV2.v3 ) ); }
	FINLINE CFVec3A &Cross( const CFVec4A &rV ) { return Cross( v4a, rV ); }
	FINLINE CFVec3A &UnitCross( const CFVec4A &rV1, const CFVec4A &rV2 ) { return Cross( rV1, rV2 ).Unitize(); }
	FINLINE CFVec3A &UnitCross( const CFVec4A &rV ) { return Cross( v4a, rV ).Unitize(); }

	// The cross products with +Y: rV x Y and Y x rV
	FINLINE CFVec3A &CrossVecWithY( const CFVec3A &rV ) { return Set( -rV.z, 0.0f, rV.x ); }
	FINLINE CFVec3A &CrossYWithVec( const CFVec3A &rV ) { return Set( rV.z, 0.0f, -rV.x ); }
	FINLINE CFVec3A &UnitCrossVecWithY( const CFVec3A &rV ) { return CrossVecWithY( rV ).Unitize(); }
	FINLINE CFVec3A &UnitCrossYWithVec( const CFVec3A &rV ) { return CrossYWithVec( rV ).Unitize(); }

	// From this vector at 0 to rV at 1
	using _Ops::Lerp;
	FINLINE CFVec3A &Lerp( f32 fUnitVal, const CFVec3A &rV ) { return Lerp( fUnitVal, *this, rV ); }

	// Bounces off a surface with the unit normal rNormal
	FINLINE CFVec3A &ReceiveReflection( const CFVec3A &rV, const CFVec3A &rNormal ) { return _AddAlong( rV, rNormal, -2.0f * rV.Dot( rNormal ) ); }
	FINLINE CFVec3A &Reflect( const CFVec3A &rNormal ) { return ReceiveReflection( *this, rNormal ); }

	// The part of rV that lies in the plane with the unit normal rNormal
	FINLINE CFVec3A &ReceivePlanarProjection( const CFVec3A &rV, const CFVec3A &rNormal ) { return _AddAlong( rV, rNormal, -rV.Dot( rNormal ) ); }
	FINLINE CFVec3A &PlanarProjection( const CFVec3A &rNormal ) { return ReceivePlanarProjection( *this, rNormal ); }

	// Whether this unit vector is close enough to the unit vector vCenter, in pitch
	// and in yaw about vUp. Takes the cosines of the largest angles.
	BOOL InYawPitchRange( const CFVec3A &vCenter, const CFVec3A &vUp, f32 fYawCos, f32 fPitchCos );

	// A quick number to tell vectors apart
	FINLINE u32 GenKey( void ) const { return fmath_FloatBits( x ) ^ fmath_FloatBits( y ) ^ fmath_FloatBits( z ); }

	// Returns the first bad component's result, or OK. Asserts that w is zero.
	FMathFcheckResult_e FCheck( void ) const;

	FCLASS_STACKMEM_ALIGN( CFVec3A );

private:
	FINLINE CFVec3A &_PutChecked( __m128 m ) { _m = m; FMATH_CLASS_DEBUG_FCHECK( *this ); return *this; }

	// 1/x, 1/y, 1/z. Works out 1/1 for w, which is zero, to avoid an infinity.
	static FINLINE __m128 _InvXYZ( const CFVec3A &rV ) { return _mm_rcp_ps( _mm_or_ps( rV._m, _mm_setr_ps( 0.0f, 0.0f, 0.0f, 1.0f ) ) ); }

	// rV + rNormal*fDist
	FINLINE CFVec3A &_AddAlong( const CFVec3A &rV, const CFVec3A &rNormal, f32 fDist ) {
		_m = _mm_add_ps( rV._m, _mm_mul_ps( rNormal._m, _mm_set1_ps( fDist ) ) );
		return *this;
	}
} FCLASS_ALIGN_SUFFIX;


FINLINE CFVec4A &CFVec4A::Set( const CFVec3A &rV ) { return Set( rV.x, rV.y, rV.z ); }

FINLINE CFVec4A &CFVec4A::Cross( const CFVec3A &rV1, const CFVec3A &rV2 ) { return Cross( rV1.v4a, rV2.v4a ); }
FINLINE CFVec4A &CFVec4A::Cross( const CFVec3A &rV ) { return Cross( rV.v4a ); }
FINLINE CFVec4A &CFVec4A::UnitCross( const CFVec3A &rV1, const CFVec3A &rV2 ) { return UnitCross( rV1.v4a, rV2.v4a ); }
FINLINE CFVec4A &CFVec4A::UnitCross( const CFVec3A &rV ) { return UnitCross( rV.v4a ); }


#endif
