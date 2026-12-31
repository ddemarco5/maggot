//////////////////////////////////////////////////////////////////////////////////////
// fmath_geo.h - Canine maths: rays, spheres and other shapes.
//
// _WS in a name means world space.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_GEO_H_
#define _FMATH_GEO_H_ 1

#include "fang.h"
#include "fmath_scalar.h"
#include "fmath_vec.h"
#include "fmath_mtx.h"


// Splits a vector into a unit vector and a length. If it is shorter than about 0.003,
// everything is set to zero.
FINLINE void fmath_SplitLength( const CFVec3A &rVec, CFVec3A &rUnit, f32 &rfLength, f32 &rfLengthSq ) {
	const f32 fLengthSq = rVec.MagSq();
	if( fLengthSq < 0.00001f ) {
		rfLength = rfLengthSq = 0.0f;
		rUnit.Zero();
	} else {
		rfLength = fmath_Sqrt( fLengthSq );
		rfLengthSq = fLengthSq;
		rUnit.Mul( rVec, fmath_Inv( rfLength ) );
	}
}


//--------------------------------------------------------------------
// CFRay - a line from a start to an end
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFRay {
public:
	CFVec3A vStart_WS;
	CFVec3A vEnd_WS;
	CFVec3A vNormal_WS;		// Unit vector from the start to the end
	f32 fLengthSq;
	f32 fLength;

	FINLINE void Init( const CFVec3A *pStart, const CFVec3A *pEnd ) {
		vStart_WS = *pStart;
		vEnd_WS = *pEnd;

		CFVec3A vDelta;
		vDelta.Sub( vEnd_WS, vStart_WS );
		fmath_SplitLength( vDelta, vNormal_WS, fLength, fLengthSq );
	}
	FINLINE void Init( const CFVec3 *pStart, const CFVec3 *pEnd ) {
		const CFVec3A vStart( *pStart ), vEnd( *pEnd );
		Init( &vStart, &vEnd );
	}
	FINLINE void Init( f32 fStartX, f32 fStartY, f32 fStartZ, f32 fEndX, f32 fEndY, f32 fEndZ ) {
		const CFVec3A vStart( fStartX, fStartY, fStartZ ), vEnd( fEndX, fEndY, fEndZ );
		Init( &vStart, &vEnd );
	}

	FCLASS_STACKMEM_ALIGN( CFRay );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFCylinder
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFCylinder {
public:
	CFVec3A vStart_WS;
	CFVec3A vEnd_WS;
	CFVec3A vCenterPoint_WS;
	CFVec3A vNormal_WS;			// Unit vector from the start to the end

	CFMtx43A mtxOrient;			// From a space where the cylinder starts at the origin and points along +Y
	CFMtx43A mtxInvOrient;		// The inverse

	f32 fHeight;
	f32 fRadius;
	f32 fRadiusSq;
	BOOL bVertical;				// Whether the start and end are exactly above each other

	void Init( const CFVec3A *pStart, const CFVec3A *pEnd, f32 fCylRadius );
	FINLINE void Init( const CFVec3 *pStart, const CFVec3 *pEnd, f32 fCylRadius ) {
		const CFVec3A vStart( *pStart ), vEnd( *pEnd );
		Init( &vStart, &vEnd, fCylRadius );
	}
	FINLINE void Init( f32 fStartX, f32 fStartY, f32 fStartZ, f32 fEndX, f32 fEndY, f32 fEndZ, f32 fCylRadius ) {
		const CFVec3A vStart( fStartX, fStartY, fStartZ ), vEnd( fEndX, fEndY, fEndZ );
		Init( &vStart, &vEnd, fCylRadius );
	}

	FCLASS_STACKMEM_ALIGN( CFCylinder );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFCapsule - everything within a radius of the line between two points
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFCapsule {
public:
	CFVec3A m_vPoint1;
	CFVec3A m_vPoint2;
	f32 m_fRadius;

	FCLASS_STACKMEM_ALIGN( CFCapsule );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFCone - goes on forever
//--------------------------------------------------------------------

class CFCone {
public:
	CFVec3 m_Vertex;
	CFVec3 m_UnitDir;
	f32 m_fAngle;			// Between m_UnitDir and the surface. At least 0, and below PI/2

	FCLASS_STACKMEM_NOALIGN( CFCone );
};


//--------------------------------------------------------------------
// CFSphere and CFSphereA
//--------------------------------------------------------------------

// Whether the line from rPoint1 to rPoint2 touches a sphere. If so, and if they are
// not NULL, stores the first point that does, and how far along it is from 0 to 1.
extern BOOL fmath_SphereTouchesLine( const CFVec3 &rCenter, f32 fRadius, const CFVec3 &rPoint1, const CFVec3 &rPoint2, CFVec3 *pTouchPoint, f32 *pfUnitDist );

// Makes a sphere around a triangle. It is not always the smallest one.
extern void fmath_SphereAroundTriangle( CFVec3 &rCenter, f32 &rfRadius, const CFVec3 &rPoint1, const CFVec3 &rPoint2, const CFVec3 &rPoint3 );


class CFSphere {
public:
	f32 m_fRadius;
	CFVec3 m_Pos;

	FINLINE CFSphere( void ) {}
	FINLINE CFSphere( const CFVec3 &rCenter, f32 fRadius ) { Set( rCenter, fRadius ); }

	FINLINE void Set( const CFVec3 &rCenter, f32 fRadius ) { m_Pos = rCenter; m_fRadius = fRadius; }
	FINLINE void Zero( void ) { m_Pos.Zero(); m_fRadius = 0.0f; }

	FINLINE BOOL operator == ( const CFSphere &s ) const { return m_fRadius == s.m_fRadius && m_Pos == s.m_Pos; }
	FINLINE BOOL operator != ( const CFSphere &s ) const { return !( *this == s ); }
	FINLINE BOOL AreEqual_XZ( const CFSphere &s ) const { return m_fRadius == s.m_fRadius && m_Pos.x == s.m_Pos.x && m_Pos.z == s.m_Pos.z; }

	FINLINE BOOL IsIntersecting( const CFSphere &s ) const { return ( m_Pos - s.m_Pos ).Mag2() < FMATH_SQUARE( m_fRadius + s.m_fRadius ); }
	FINLINE BOOL IsIntersecting( const CFVec3 &rPoint ) const { return ( m_Pos - rPoint ).Mag2() < FMATH_SQUARE( m_fRadius ); }
	FINLINE BOOL IsIntersecting( const CFVec3 &rPoint1, const CFVec3 &rPoint2, CFVec3 *pIntersectionPoint = NULL, f32 *pfUnitDistFromStartToIntersection = NULL ) const {
		return fmath_SphereTouchesLine( m_Pos, m_fRadius, rPoint1, rPoint2, pIntersectionPoint, pfUnitDistFromStartToIntersection );
	}
	BOOL IsIntersecting( const CFCapsule *pCapsule ) const;
	BOOL IsIntersecting( const CFCone &rCone ) const;

	FINLINE void BuildLooseTriangleBound( const CFVec3 &rPoint1, const CFVec3 &rPoint2, const CFVec3 &rPoint3 ) {
		fmath_SphereAroundTriangle( m_Pos, m_fRadius, rPoint1, rPoint2, rPoint3 );
	}
	FINLINE void BuildFromMinMaxBox( const CFVec3 &rMin, const CFVec3 &rMax ) {
		const CFVec3 vHalfDiagonal = ( rMax - rMin ) * 0.5f;
		Set( vHalfDiagonal + rMin, vHalfDiagonal.Mag() );
	}

	void ChangeEndian( void ) { m_fRadius = fang_ConvertEndian( m_fRadius ); m_Pos.ChangeEndian(); }

	FCLASS_STACKMEM_NOALIGN( CFSphere );
};


FCLASS_ALIGN_PREFIX class CFSphereA {
public:
	CFVec3A m_Pos;
	f32 m_fRadius;

	FINLINE CFSphereA( void ) {}
	FINLINE CFSphereA( const CFVec3A &rCenter, f32 fRadius ) { Set( rCenter, fRadius ); }

	FINLINE void Set( const CFVec3A &rCenter, f32 fRadius ) { m_Pos = rCenter; m_fRadius = fRadius; }
	FINLINE void Zero( void ) { m_Pos.Zero(); m_fRadius = 0.0f; }

	FINLINE BOOL operator == ( const CFSphereA &s ) const { return m_fRadius == s.m_fRadius && m_Pos == s.m_Pos; }
	FINLINE BOOL operator != ( const CFSphereA &s ) const { return !( *this == s ); }
	FINLINE BOOL AreEqual_XZ( const CFSphereA &s ) const { return m_fRadius == s.m_fRadius && m_Pos.x == s.m_Pos.x && m_Pos.z == s.m_Pos.z; }

	FINLINE BOOL IsIntersecting( const CFSphereA &s ) const { return m_Pos.DistSq( s.m_Pos ) < FMATH_SQUARE( m_fRadius + s.m_fRadius ); }
	FINLINE BOOL IsIntersecting( const CFVec3A &rPoint ) const { return m_Pos.DistSq( rPoint ) < FMATH_SQUARE( m_fRadius ); }
	FINLINE BOOL IsIntersecting( const CFVec3A &rPoint1, const CFVec3A &rPoint2, CFVec3A *pIntersectionPoint = NULL, f32 *pfUnitDistFromStartToIntersection = NULL ) const {
		CFVec3 vTouch;
		if( !fmath_SphereTouchesLine( m_Pos.v3, m_fRadius, rPoint1.v3, rPoint2.v3, &vTouch, pfUnitDistFromStartToIntersection ) ) {
			return FALSE;
		}
		if( pIntersectionPoint ) {
			*pIntersectionPoint = CFVec3A( vTouch );
		}
		return TRUE;
	}

	FINLINE void BuildLooseTriangleBound( const CFVec3A &rPoint1, const CFVec3A &rPoint2, const CFVec3A &rPoint3 ) {
		fmath_SphereAroundTriangle( m_Pos.v3, m_fRadius, rPoint1.v3, rPoint2.v3, rPoint3.v3 );
	}
	FINLINE void BuildFromMinMaxBox( const CFVec3A &rMin, const CFVec3A &rMax ) {
		CFVec3A vHalfDiagonal;
		vHalfDiagonal.Sub( rMax, rMin ).Mul( 0.5f );
		m_fRadius = vHalfDiagonal.Mag();
		m_Pos.Add( vHalfDiagonal, rMin );
	}

	void ChangeEndian( void ) { m_Pos.ChangeEndian(); m_fRadius = fang_ConvertEndian( m_fRadius ); }

	FCLASS_STACKMEM_ALIGN( CFSphereA );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFProjSphere - a sphere that moves in a straight line
//--------------------------------------------------------------------

FCLASS_ALIGN_PREFIX class CFProjSphere {
public:
	CFVec3A m_vCenterStart_WS;
	CFVec3A m_vCenterHalfway_WS;
	CFVec3A m_vCenterEnd_WS;
	CFVec3A m_vMoveDelta_WS;		// From the start to the end
	CFVec3A m_vMoveNormal_WS;		// The same, as a unit vector

	f32 m_fRadius;
	f32 m_fRadiusSq;
	f32 m_fMoveDistance;
	f32 m_fMoveDistanceSq;

	FINLINE void Init( const CFVec3A *pStart, const CFVec3A *pEnd, f32 fSphereRadius ) {
		m_vCenterStart_WS = *pStart;
		m_vCenterEnd_WS = *pEnd;
		m_fRadius = fSphereRadius;
		m_fRadiusSq = FMATH_SQUARE( fSphereRadius );

		m_vMoveDelta_WS.Sub( m_vCenterEnd_WS, m_vCenterStart_WS );
		fmath_SplitLength( m_vMoveDelta_WS, m_vMoveNormal_WS, m_fMoveDistance, m_fMoveDistanceSq );
		m_vCenterHalfway_WS.Mul( m_vMoveNormal_WS, 0.5f * m_fMoveDistance ).Add( m_vCenterStart_WS );
	}
	FINLINE void Init( const CFVec3 *pStart, const CFVec3 *pEnd, f32 fSphereRadius ) {
		const CFVec3A vStart( *pStart ), vEnd( *pEnd );
		Init( &vStart, &vEnd, fSphereRadius );
	}
	FINLINE void Init( f32 fStartX, f32 fStartY, f32 fStartZ, f32 fEndX, f32 fEndY, f32 fEndZ, f32 fSphereRadius ) {
		const CFVec3A vStart( fStartX, fStartY, fStartZ ), vEnd( fEndX, fEndY, fEndZ );
		Init( &vStart, &vEnd, fSphereRadius );
	}

	// Moves the end along the same line, to this far from the start.
	FINLINE void ModifyMoveDistance( f32 fNewDistance ) {
		if( fNewDistance != m_fMoveDistance ) {
			m_fMoveDistance = fNewDistance;
			m_fMoveDistanceSq = FMATH_SQUARE( fNewDistance );
			m_vMoveDelta_WS.Mul( m_vMoveNormal_WS, fNewDistance );
			m_vCenterEnd_WS.Add( m_vCenterStart_WS, m_vMoveDelta_WS );
			m_vCenterHalfway_WS.Mul( m_vMoveDelta_WS, 0.5f ).Add( m_vCenterStart_WS );
		}
	}

	FCLASS_STACKMEM_ALIGN( CFProjSphere );
} FCLASS_ALIGN_SUFFIX;


//--------------------------------------------------------------------
// CFRect2D
//--------------------------------------------------------------------

class CFRect2D {
public:
	CFVec2 UpperLeft;
	CFVec2 LowerRight;

	FINLINE CFRect2D( void ) {}
	FINLINE CFRect2D( const CFVec2 &UpperLeftVec, const CFVec2 &LowerRightVec ) { UpperLeft = UpperLeftVec; LowerRight = LowerRightVec; }

	FINLINE CFRect2D &Zero( void ) { UpperLeft.Zero(); LowerRight.Zero(); return *this; }

	FCLASS_STACKMEM_NOALIGN( CFRect2D );
};


#endif
