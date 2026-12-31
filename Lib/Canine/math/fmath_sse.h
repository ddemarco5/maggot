//////////////////////////////////////////////////////////////////////////////////////
// fmath_sse.h - Canine maths: the SSE building blocks the other fmath files use.
//
// Internal to the maths module; include fmath.h instead.
//
// Where the order of the additions matters, it is the order Fang2 used, so that the
// results stay the same to the last bit.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_SSE_H_
#define _FMATH_SSE_H_ 1

#include "fang.h"

#include <emmintrin.h>


// x*x + y*y + z*z + w*w, in all four components.
FINLINE __m128 fmath_sse_MagSqSplat( __m128 m ) {
	const __m128 mSquares = _mm_mul_ps( m, m );
	const __m128 mPairs = _mm_add_ps( mSquares, _mm_shuffle_ps( mSquares, mSquares, 0x4e ) );	// x*x + z*z, y*y + w*w
	return _mm_add_ps( mPairs, _mm_shuffle_ps( mPairs, mPairs, 0xb1 ) );
}

// Sets w to zero.
FINLINE __m128 fmath_sse_ZeroW( __m128 m ) { return _mm_and_ps( m, _mm_castsi128_ps( _mm_set_epi32( 0, -1, -1, -1 ) ) ); }

// Flips the sign of w.
FINLINE __m128 fmath_sse_NegateW( __m128 m ) { return _mm_xor_ps( m, _mm_castsi128_ps( _mm_set_epi32( (int)0x80000000, 0, 0, 0 ) ) ); }

// xyzw = ( -1, -1, -1, 1 )
FINLINE __m128 fmath_sse_NegOnesW1( void ) { return _mm_set_ps( 1.0f, -1.0f, -1.0f, -1.0f ); }

// The Fang2 comparisons returned 0 for false but not always 1 for true, and a
// BOOL is an int, so callers can see the difference. These keep the values.
FINLINE BOOL fmath_sse_EqualResult( __m128 mNotEqualMask ) { return _mm_movemask_ps( mNotEqualMask ) ? 0 : -1; }
FINLINE BOOL fmath_sse_NotEqualResult( __m128 mNotEqualMask ) { return _mm_movemask_ps( mNotEqualMask ); }


//--------------------------------------------------------------------
// Vector times matrix
//--------------------------------------------------------------------

// x*X + y*Y + z*Z
FINLINE __m128 fmath_sse_MulDir( const f32 *pfXYZ, const __m128 &mX, const __m128 &mY, const __m128 &mZ ) {
	__m128 mResult = _mm_mul_ps( _mm_set1_ps( pfXYZ[0] ), mX );
	mResult = _mm_add_ps( mResult, _mm_mul_ps( _mm_set1_ps( pfXYZ[1] ), mY ) );
	return _mm_add_ps( mResult, _mm_mul_ps( _mm_set1_ps( pfXYZ[2] ), mZ ) );
}

// x*X + P + y*Y + z*Z
FINLINE __m128 fmath_sse_MulPoint( const f32 *pfXYZ, const __m128 &mX, const __m128 &mY, const __m128 &mZ, const __m128 &mP ) {
	__m128 mResult = _mm_add_ps( _mm_mul_ps( _mm_set1_ps( pfXYZ[0] ), mX ), mP );
	mResult = _mm_add_ps( mResult, _mm_mul_ps( _mm_set1_ps( pfXYZ[1] ), mY ) );
	return _mm_add_ps( mResult, _mm_mul_ps( _mm_set1_ps( pfXYZ[2] ), mZ ) );
}

// x*X + y*Y + z*Z + w*P
FINLINE __m128 fmath_sse_MulXYZW( const f32 *pfXYZW, const __m128 &mX, const __m128 &mY, const __m128 &mZ, const __m128 &mP ) {
	return _mm_add_ps( fmath_sse_MulDir( pfXYZW, mX, mY, mZ ), _mm_mul_ps( _mm_set1_ps( pfXYZW[3] ), mP ) );
}


//--------------------------------------------------------------------
// Quaternions
//--------------------------------------------------------------------

// Q1 * Q2
FINLINE __m128 fmath_sse_QuatMul( const __m128 &mQ1, const __m128 &mQ2 ) {
	// x = w1*x2 + x1*w2 + y1*z2 - z1*y2
	// y = w1*y2 + y1*w2 + z1*x2 - x1*z2
	// z = w1*z2 + z1*w2 + x1*y2 - y1*x2
	// w = w1*w2 - x1*x2 - y1*y2 - z1*z2
	__m128 mResult = _mm_mul_ps( _mm_shuffle_ps( mQ1, mQ1, 0xff ), mQ2 );
	mResult = _mm_add_ps( mResult, _mm_mul_ps( fmath_sse_NegateW( _mm_shuffle_ps( mQ1, mQ1, 0x24 ) ), _mm_shuffle_ps( mQ2, mQ2, 0x3f ) ) );
	mResult = _mm_add_ps( mResult, _mm_mul_ps( fmath_sse_NegateW( _mm_shuffle_ps( mQ1, mQ1, 0x49 ) ), _mm_shuffle_ps( mQ2, mQ2, 0x52 ) ) );
	return _mm_sub_ps( mResult, _mm_mul_ps( _mm_shuffle_ps( mQ1, mQ1, 0x92 ), _mm_shuffle_ps( mQ2, mQ2, 0x89 ) ) );
}

// Rotates V by unit quaternion Q: Q * V * Q'. The w component of the result is
// meaningless, so callers have to replace it.
FINLINE __m128 fmath_sse_QuatRotate( const __m128 &mQ, const __m128 &mV ) {
	// T = Q * V, with V.w taken as 0
	__m128 mT = _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0x3f ), _mm_shuffle_ps( mV, mV, 0x24 ) );
	mT = _mm_add_ps( mT, _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0x49 ), _mm_shuffle_ps( mV, mV, 0x52 ) ) );
	mT = _mm_sub_ps( mT, _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0x92 ), fmath_sse_NegateW( _mm_shuffle_ps( mV, mV, 0x89 ) ) ) );

	// T * Q'
	__m128 mResult = _mm_mul_ps( _mm_shuffle_ps( mT, mT, 0xff ), mQ );
	mResult = _mm_add_ps( mResult, _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0xff ), mT ) );
	mResult = _mm_sub_ps( mResult, _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0x52 ), _mm_shuffle_ps( mT, mT, 0x09 ) ) );
	return _mm_add_ps( mResult, _mm_mul_ps( _mm_shuffle_ps( mQ, mQ, 0x89 ), _mm_shuffle_ps( mT, mT, 0x12 ) ) );
}


#endif
