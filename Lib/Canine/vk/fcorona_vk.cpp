//////////////////////////////////////////////////////////////////////////////////////
// fcorona_vk.cpp - Canine's glow around lights (fdraw.h), for the Vulkan renderer.
//
// A glow is a square that faces the camera, over everything else. It fades out while something is between
// the camera and the light. All numbers are the ones of the original game.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdraw.h"

#include "fcoll.h"
#include "flight.h"
#include "floop.h"
#include "fsh.h"
#include "fworld.h"
#include "fworld_coll.h"


namespace {

// In CFLight::m_nRayCastPhase. The rest of it is the phase in which the light is tested: looking for things in
// the way is slow, so each light has its turn once in 8 frames.
constexpr u8 _VISIBLE = 0x40;

constexpr f32 _FADES_PER_SECOND = 6.0f;
constexpr f32 _MAX_BRIGHTNESS = 0.5f;

// These go with the square of the distance to the camera.
constexpr f32 _SCALE_BY_DISTANCE = 0.00075f;				// Above 1, so that it gets smaller more slowly than the light
constexpr f32 _BRIGHTNESS_BY_DISTANCE = 0.00015f;			// Up to 1. Close to the camera, it is dark
constexpr f32 _BRIGHTNESS_BY_DISTANCE_WORLDSPACE = 0.0005f;

// From this scale on, it gets darker, and is gone 5 later.
constexpr f32 _FAR_SCALE = 15.0f;
constexpr f32 _DARKER_BY_SCALE = 0.2f;


CFCollInfo _CollInfo;

// FALSE stops the search.
BOOL _CollideWithMesh( CFWorldTracker *pTracker, FVisVolume_t *pVolume, const CFVec3 *pPoint_WS, f32 fUnitDistance ) {
	( (CFWorldMesh *)pTracker )->CollideWithMeshTris( &_CollInfo );
	return FColl_nImpactCount == 0;
}

// Whether the camera can see the light: no part of the level or of an object is in the way.
bool _IsInSight( const CFVec3A &Camera_WS, const CFVec3 &Light_WS ) {
	_CollInfo.nCollTestType = FMESH_COLLTESTTYPE_RAY;
	_CollInfo.nStopOnFirstOfCollMask = FCOLL_MASK_NONE;
	_CollInfo.bCullBacksideCollisions = TRUE;
	_CollInfo.nCollMask = FCOLL_MASK_OBSTRUCT_LINE_OF_SIGHT;
	_CollInfo.nResultsLOD = FCOLL_LOD_HIGHEST;
	_CollInfo.nTrackerUserTypeBitsMask = FCOLL_USER_TYPE_BITS_ALL;
	_CollInfo.Ray.Init( &Camera_WS.v3, &Light_WS );

	fcoll_Clear();
	fworld_CollideWithWorldTris( &_CollInfo );
	if( FColl_nImpactCount ) {
		return false;
	}

	CFTrackerCollideRayInfo Objects;
	Objects.StartPoint_WS = _CollInfo.Ray.vStart_WS;
	Objects.EndPoint_WS = _CollInfo.Ray.vEnd_WS;
	Objects.bComputeIntersection = FALSE;
	Objects.bSort = FALSE;
	Objects.bIgnoreCollisionFlag = FALSE;
	Objects.nTrackerTypeBits = FWORLD_TRACKERTYPEBIT_MESH;
	Objects.pCallback = _CollideWithMesh;
	Objects.nTrackerUserTypeBitsMask = FCOLL_USER_TYPE_BITS_ALL;
	Objects.nTrackerSkipCount = 0;
	Objects.ppTrackerSkipList = nullptr;
	fworld_CollideWithTrackers( &Objects );
	return FColl_nImpactCount == 0;
}

// For a light that shines in one direction. This takes the Z of each of the camera's axes, and not its front,
// which looks like a mistake. It is the same in every version of the game, so the lights are made for it.
bool _IsTurnedToCamera( const CFMtx43A &Camera, const CFLight &Light ) {
	if( !( Light.m_nFlags & FLIGHT_FLAG_HASDIR ) ) {
		return true;
	}
	const CFVec3 &Front = Light.m_mtxOrientation_WS.m_vFront;
	return Front.x * Camera.m_vRight.z + Front.y * Camera.m_vUp.z + Front.z * Camera.m_vFront.z > 0.0f;
}

}	// namespace


// nFlags was never used.
void fdraw_RenderCorona( const CFMtx43A *pCamera, CFLight *pLight, f32 fCamDistSq, u32 nFlags, u32 nPhase ) {
	const CFVec3 &Pos_WS = pLight->m_spInfluence_WS.m_Pos;
	if( nPhase == ( pLight->m_nRayCastPhase & ( _VISIBLE - 1u ) ) ) {
		if( _IsInSight( pCamera->m_vPos, Pos_WS ) && _IsTurnedToCamera( *pCamera, *pLight ) ) {
			pLight->m_nRayCastPhase |= _VISIBLE;
			pLight->m_fFadeDelta = _FADES_PER_SECOND;
		} else {
			pLight->m_nRayCastPhase &= ~_VISIBLE;
			pLight->m_fFadeDelta = -_FADES_PER_SECOND;
		}
	}

	pLight->m_fFade += pLight->m_fFadeDelta * FLoop_fPreviousLoopSecs;
	FMATH_CLAMP( pLight->m_fFade, 0.0f, 1.0f );
	if( !( pLight->m_nRayCastPhase & _VISIBLE ) && pLight->m_fFade == 0.0f ) {
		return;
	}

	const bool bWorldSpace = ( pLight->m_nFlags & FLIGHT_FLAG_CORONA_WORLDSPACE ) != 0;
	pLight->ComputeColor();
	CFColorRGBA Color = pLight->m_ScaledColor;
	Color.ColorRGB *= pLight->m_fFade * _MAX_BRIGHTNESS;
	Color.ColorRGB *= FMATH_MIN( 1.0f, fCamDistSq * ( bWorldSpace ? _BRIGHTNESS_BY_DISTANCE_WORLDSPACE : _BRIGHTNESS_BY_DISTANCE ) );

	// It has its full size long before its full brightness.
	const f32 fNearScale = FMATH_MIN( 1.0f, pLight->m_fFade * 3.0f ) * pLight->m_fCoronaScale;
	const f32 fFarScale = fCamDistSq * _SCALE_BY_DISTANCE * fNearScale;
	f32 fScale;
	if( bWorldSpace && pLight->m_fDeltaScale != 1.0f ) {
		// From 0, which keeps its size in the level, to 1, which is like the other lights
		fScale = ( 1.0f - pLight->m_fDeltaScale ) * fNearScale + pLight->m_fDeltaScale * fFarScale;
	} else {
		fScale = FMATH_MAX( 1.0f, fFarScale );
		if( fScale > _FAR_SCALE ) {
			Color.ColorRGB *= 1.0f - FMATH_MIN( 1.0f, ( fScale - _FAR_SCALE ) * _DARKER_BY_SCALE );
		}
	}

	fdraw_Color_SetFunc( FDRAW_COLORFUNC_DIFFUSETEX_AI );
	fdraw_SetTexture( pLight->m_pCoronaTex ? pLight->m_pCoronaTex : (CFTexInst *)fsh_GetAttenMap() );
	fdraw_Alpha_SetBlendOp( FDRAW_BLENDOP_SRC_PLUS_DST );
	fdraw_Depth_SetTest( FDRAW_DEPTHTEST_ALWAYS );
	fdraw_Depth_EnableWriting( FALSE );

	const CFVec3 Right = pCamera->m_vRight.v3, Up = pCamera->m_vUp.v3;
	const CFVec3 aCorners[4] = {
		( Right * -1.0f - Up ) * fScale + Pos_WS,
		( Right - Up ) * fScale + Pos_WS,
		( Right + Up ) * fScale + Pos_WS,
		( Up - Right ) * fScale + Pos_WS,
	};
	fdraw_TexQuad( &aCorners[0], &aCorners[1], &aCorners[2], &aCorners[3], &Color );
}
