//////////////////////////////////////////////////////////////////////////////////////
// fmath_geo.cpp - Canine maths: the shape functions too big to inline.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmath.h"

#include <algorithm>


void CFCylinder::Init( const CFVec3A *pStart, const CFVec3A *pEnd, f32 fCylRadius ) {
	vStart_WS = *pStart;
	vEnd_WS = *pEnd;
	FASSERT( vStart_WS != vEnd_WS );

	fRadius = fCylRadius;
	fRadiusSq = FMATH_SQUARE( fCylRadius );
	bVertical = vStart_WS.x == vEnd_WS.x && vStart_WS.z == vEnd_WS.z;

	CFVec3A vDelta;
	f32 fHeightSq;
	vDelta.Sub( vEnd_WS, vStart_WS );
	fmath_SplitLength( vDelta, vNormal_WS, fHeight, fHeightSq );
	vCenterPoint_WS.Mul( vNormal_WS, 0.5f * fHeight ).Add( vStart_WS );

	// Any axes will do, as long as Y runs along the cylinder.
	CFMtx43A Axes;
	Axes.UnitMtxFromUnitVec( &vNormal_WS );
	mtxOrient.Set( Axes.m_vX, Axes.m_vZ, CFVec3A().ReceiveNegative( Axes.m_vY ), vStart_WS );
	mtxInvOrient.ReceiveInverse( mtxOrient );
}


BOOL fmath_SphereTouchesLine( const CFVec3 &rCenter, f32 fRadius, const CFVec3 &rPoint1, const CFVec3 &rPoint2, CFVec3 *pTouchPoint, f32 *pfUnitDist ) {
	const f32 fRadiusSq = FMATH_SQUARE( fRadius );
	const CFVec3 vToCenter = rCenter - rPoint1;
	const f32 fToCenterSq = vToCenter.Mag2();

	f32 fUnitDist = 0.0f;
	CFVec3 vTouch = rPoint1;

	if( !( fToCenterSq < fRadiusSq ) ) {
		// The line starts outside, so it has to go in somewhere. Measure along it in
		// units of its own length.
		const CFVec3 vLine = rPoint2 - rPoint1;
		const f32 fAlong = vToCenter.Dot( vLine );
		const BOOL bEndsInside = ( rCenter - rPoint2 ).Mag2() < fRadiusSq;

		if( !bEndsInside && ( fAlong <= 0.0f || ( rCenter - rPoint2 ).Dot( vLine ) >= 0.0f ) ) {
			// The centre is behind the start or past the end.
			return FALSE;
		}

		// Pythagoras: from the point nearest to the centre, how far back is the surface?
		const f32 fInvLineSq = vLine.InvMag2();
		const f32 fNearest = fAlong * fInvLineSq;
		const f32 fDepthSq = fRadiusSq - ( fToCenterSq - fAlong * fAlong * fInvLineSq );

		if( bEndsInside && fDepthSq < 0.0f ) {
			// Only possible through rounding, when the end is barely inside
			fUnitDist = 1.0f;
			vTouch = rPoint2;
		} else if( !bEndsInside && fDepthSq <= 0.0f ) {
			return FALSE;
		} else {
			fUnitDist = fNearest - fmath_Sqrt( fDepthSq * fInvLineSq );
			vTouch = rPoint1 + vLine * fUnitDist;
		}
	}

	if( pTouchPoint ) {
		*pTouchPoint = vTouch;
	}
	if( pfUnitDist ) {
		*pfUnitDist = fUnitDist;
	}
	return TRUE;
}


void fmath_SphereAroundTriangle( CFVec3 &rCenter, f32 &rfRadius, const CFVec3 &rPoint1, const CFVec3 &rPoint2, const CFVec3 &rPoint3 ) {
	// Start with a sphere that has the longest side as its diameter.
	struct Side { const CFVec3 &rFrom, &rTo, &rOpposite; };
	const Side aSides[3] = { { rPoint2, rPoint3, rPoint1 }, { rPoint1, rPoint3, rPoint2 }, { rPoint1, rPoint2, rPoint3 } };

	const Side &rLongest = *std::max_element( aSides, aSides + 3, []( const Side &a, const Side &b ) {
		return ( a.rTo - a.rFrom ).Mag2() < ( b.rTo - b.rFrom ).Mag2();
	} );

	const CFVec3 vSide = rLongest.rTo - rLongest.rFrom;
	const CFVec3 vCenter = rLongest.rFrom + vSide * 0.5f;

	// Then make it large enough for the other point, and a little more for safety.
	const f32 fRadius = std::max( 0.5f * vSide.Mag(), ( rLongest.rOpposite - vCenter ).Mag() );

	rCenter = vCenter;
	rfRadius = 1.00001f * fRadius;
}


BOOL CFSphere::IsIntersecting( const CFCapsule *pCapsule ) const {
	FASSERT( pCapsule );

	// The same as a point touching a capsule with both radii added up
	const f32 fRadiusSq = FMATH_SQUARE( m_fRadius + pCapsule->m_fRadius );
	const CFVec3 vFrom1 = m_Pos - pCapsule->m_vPoint1.v3, vFrom2 = m_Pos - pCapsule->m_vPoint2.v3;

	if( vFrom1.Mag2() <= fRadiusSq || vFrom2.Mag2() <= fRadiusSq ) {
		return TRUE;
	}

	// Rules out anything outside the ball with the capsule's points at its ends. A
	// capsule that is thicker than it is long reaches further than that, so this
	// misses some spheres that touch its side. Fang2 did the same.
	if( vFrom1.Dot( vFrom2 ) >= 0.0f ) {
		return FALSE;
	}

	// The cross product is the length of the line times the distance to it.
	const CFVec3 vLine = pCapsule->m_vPoint2.v3 - pCapsule->m_vPoint1.v3;
	return vLine.Cross( vFrom1 ).Mag2() < fRadiusSq * vLine.Mag2();
}


BOOL CFSphere::IsIntersecting( const CFCone &rCone ) const {
	FASSERT( rCone.m_fAngle >= 0.0f && rCone.m_fAngle < FMATH_HALF_PI );

	const CFVec3 vFromVertex = m_Pos - rCone.m_Vertex;
	const f32 fAhead = vFromVertex.Dot( rCone.m_UnitDir );
	if( fAhead < -m_fRadius ) {
		return FALSE;
	}

	// In the plane through the axis and the centre, the surface is a line at m_fAngle
	// to the axis. This is the distance to it, negative on the inside.
	const f32 fFromAxis = ( vFromVertex - rCone.m_UnitDir * fAhead ).Mag();
	return fFromAxis * fmath_Cos( rCone.m_fAngle ) - fAhead * fmath_Sin( rCone.m_fAngle ) < m_fRadius;
}
