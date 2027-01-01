//////////////////////////////////////////////////////////////////////////////////////
// fviewport_vk.cpp - Canine's viewports (fviewport.h), for the Vulkan renderer.
//
// A viewport is a part of the picture and the way the world is projected onto it. The game
// uses them for more than drawing. Aiming, for example, asks where something is on the screen.
// So all of this has to work before anything can be drawn.
//
// Depth is 0 at the near plane and 1 at the far plane, for Vulkan as for Direct3D. The y axis
// of the projected picture points up, as in Direct3D. Vulkan's points down, so fviewport_vk_Apply
// turns it.
//////////////////////////////////////////////////////////////////////////////////////

#include "fviewport.h"

#include "fclib.h"
#include "fres.h"
#include "ftex.h"
#include "fvid.h"
#include "fvk_draw.h"
#include "fvk_frame.h"
#include "fxfm.h"


FViewport_t *FViewport_pDefaultOrtho;


namespace {

// From view space to the picture, where x and y go from -1 to 1:
//	scale * position + offset, and for perspective all of it divided by the view space z
struct Projection_t {
	bool bPerspective;
	f32 fScaleX, fScaleY, fScaleZ;
	f32 fOffsetX, fOffsetY, fOffsetZ;
};

struct Viewport_t {
	FViewport_t Public;			// First, so that a pointer to one is a pointer to the other
	Projection_t Projection;
};

struct Area_t {
	u32 nLeft, nTop, nWidth, nHeight;
};

// Closer to the camera than this, a position is taken to be this far away.
constexpr f32 _MIN_VIEW_Z = 0.0001f;

FViewport_t *_pDefault;			// The one that NULL stands for
FViewport_t *_pActive;


const Projection_t &_GetProjection( const FViewport_t *pViewport ) {
	return ( (const Viewport_t *)pViewport )->Projection;
}


Area_t _GetWholeArea( const FTexDef_t *pTexDef ) {
	if( pTexDef ) {
		return { 0, 0, pTexDef->TexInfo.nTexelsAcross, pTexDef->TexInfo.nTexelsDown };
	}
	return { 0, 0, FVid_Mode.nPixelsAcross, FVid_Mode.nPixelsDown };
}


void _ViewportDestroyed( void *pMemory ) {
	FViewport_t *pViewport = &( (Viewport_t *)pMemory )->Public;
	if( pViewport == _pDefault ) {
		_pDefault = nullptr;
	}
	if( pViewport == _pActive ) {
		_pActive = _pDefault;
	}
}


f32 _GetTan( f32 fAngle ) {
	f32 fSin, fCos;
	fmath_SinCos( fAngle, &fSin, &fCos );
	return fSin / fCos;
}


// The angles were chosen for a 4:3 television. On a wider screen, keep what can be seen from
// top to bottom, and show more at the sides.
f32 _WidenHalfFov( f32 fHalfFovX, const Area_t &Area ) {
	const f32 fTanHalfFovY = _GetTan( fHalfFovX ) * 0.75f;
	return fmath_Atan( fTanHalfFovY * (f32)Area.nWidth / (f32)Area.nHeight, 1.0f );
}

bool _IsWidened( const FTexDef_t *pTexDef, const Area_t &Area ) {
	return Fang_ConfigDefs.bViewport_WidescreenHorPlus && !pTexDef &&
		   Area.nLeft == 0 && Area.nTop == 0 && Area.nWidth == FVid_Mode.nPixelsAcross && Area.nHeight == FVid_Mode.nPixelsDown &&
		   Area.nWidth * 3 > Area.nHeight * 4;
}


void _SetArea( FViewport_t *pViewport, const Area_t &Area ) {
	pViewport->nScreenLeftX = Area.nLeft;
	pViewport->nScreenTopY = Area.nTop;
	pViewport->nWidth = Area.nWidth;
	pViewport->nHeight = Area.nHeight;
	pViewport->nScreenRightX = Area.nLeft + Area.nWidth;
	pViewport->nScreenBottomY = Area.nTop + Area.nHeight;
	pViewport->ScreenCorners.UpperLeft.Set( (f32)pViewport->nScreenLeftX, (f32)pViewport->nScreenTopY );
	pViewport->ScreenCorners.LowerRight.Set( (f32)pViewport->nScreenRightX, (f32)pViewport->nScreenBottomY );

	const f32 fWidth = (f32)Area.nWidth;
	const f32 fHeight = (f32)Area.nHeight;
	pViewport->Res.Set( fWidth, fHeight );
	pViewport->HalfRes.Set( 0.5f * fWidth, 0.5f * fHeight );
	pViewport->OORes.Set( 1.0f / fWidth, 1.0f / fHeight );
	pViewport->OOHalfRes.Set( 2.0f * pViewport->OORes.x, 2.0f * pViewport->OORes.y );
	pViewport->fAspectWOH = fWidth / fHeight;
	pViewport->fAspectHOW = 1.0f / pViewport->fAspectWOH;
	pViewport->fVPtoWindowPixelRatio = (f32)( Area.nWidth * Area.nHeight ) /
									   (f32)( FVid_Win.VidMode.nPixelsAcross * FVid_Win.VidMode.nPixelsDown );
}


// The six planes around what can be seen: unit normals, and a point on each. fviewport.cpp turns
// them into world and model space when they are needed.
void _SetPlanes( FViewport_t *pViewport ) {
	f32 fSinX, fCosX, fSinY, fCosY;
	fmath_SinCos( pViewport->fHalfFOVX, &fSinX, &fCosX );
	fmath_SinCos( pViewport->fHalfFOVY, &fSinY, &fCosY );

	CFVec3 aInward[FVIEWPORT_PLANE_COUNT];
	aInward[FVIEWPORT_PLANE_RIGHT].Set( -fCosX, 0.0f, fSinX );
	aInward[FVIEWPORT_PLANE_LEFT].Set( fCosX, 0.0f, fSinX );
	aInward[FVIEWPORT_PLANE_BOTTOM].Set( 0.0f, fCosY, fSinY );
	aInward[FVIEWPORT_PLANE_TOP].Set( 0.0f, -fCosY, fSinY );
	aInward[FVIEWPORT_PLANE_FAR].Set( 0.0f, 0.0f, -1.0f );
	aInward[FVIEWPORT_PLANE_NEAR].Set( 0.0f, 0.0f, 1.0f );

	CFVec3 aPoint[FVIEWPORT_PLANE_COUNT];
	for( CFVec3 &Point : aPoint ) {
		Point.Set( 0.0f, 0.0f, 0.0f );
	}
	aPoint[FVIEWPORT_PLANE_FAR].z = pViewport->fFarZ;
	aPoint[FVIEWPORT_PLANE_NEAR].z = pViewport->fNearZ;
	if( pViewport->nType == FVIEWPORT_TYPE_ORTHO3D ) {
		aPoint[FVIEWPORT_PLANE_RIGHT].x = pViewport->HalfRes.x;
		aPoint[FVIEWPORT_PLANE_LEFT].x = -pViewport->HalfRes.x;
		aPoint[FVIEWPORT_PLANE_BOTTOM].y = -pViewport->HalfRes.y;
		aPoint[FVIEWPORT_PLANE_TOP].y = pViewport->HalfRes.y;
	} else if( pViewport->nType == FVIEWPORT_TYPE_ORTHO2D ) {
		aPoint[FVIEWPORT_PLANE_RIGHT].x = pViewport->Res.x;
		aPoint[FVIEWPORT_PLANE_TOP].y = pViewport->Res.y;
	}

	for( u32 nPlane = 0; nPlane < FVIEWPORT_PLANE_COUNT; ++nPlane ) {
		for( u32 nSpace = 0; nSpace < FVIEWPORT_SPACE_COUNT; ++nSpace ) {
			pViewport->aaaUnitNorm[FVIEWPORT_DIR_IN][nSpace][nPlane] = aInward[nPlane];
			pViewport->aaaUnitNorm[FVIEWPORT_DIR_OUT][nSpace][nPlane] = -aInward[nPlane];
			pViewport->aaPointOnPlane[nSpace][nPlane] = aPoint[nPlane];
		}
	}

	// Not the keys of now, so the other two spaces are out of date.
	for( u32 nDir = 0; nDir < FVIEWPORT_DIR_COUNT; ++nDir ) {
		pViewport->anNormCalcViewKey[nDir] = FXfm_nViewKey - 1;
		pViewport->anNormCalcModelViewKey[nDir] = FXfm_nModelViewKey - 1;
	}
}


void _InitShared( FViewport_t *pViewport, FViewportType_e nType, f32 fNearZ, f32 fFarZ, const Area_t &Area, FTexDef_t *pTexDef ) {
	FASSERT( fNearZ >= FVIEWPORT_MIN_NEAR_Z );
	FASSERT( fFarZ - fNearZ >= FVIEWPORT_MIN_NEAR_FAR_DELTA );

	pViewport->nType = nType;
	pViewport->pTexDef = pTexDef;
	pViewport->fNearZ = fNearZ;
	pViewport->fFarZ = fFarZ;
	_SetArea( pViewport, Area );
}


// A vertical angle of 0 follows from the horizontal one.
void _InitPersp( FViewport_t *pViewport, f32 fHalfFovX, f32 fHalfFovY, f32 fNearZ, f32 fFarZ, const Area_t &Area, FTexDef_t *pTexDef ) {
	if( !pViewport ) {
		return;
	}
	FASSERT( fHalfFovX >= FVIEWPORT_MIN_HALFFOVX );
	_InitShared( pViewport, FVIEWPORT_TYPE_PERSPECTIVE, fNearZ, fFarZ, Area, pTexDef );

	if( fHalfFovY == 0.0f && _IsWidened( pTexDef, Area ) ) {
		fHalfFovX = _WidenHalfFov( fHalfFovX, Area );
	}

	// Half the size of the near plane
	const f32 fTanX = _GetTan( fHalfFovX );
	const f32 fNearX = fNearZ * fTanX;
	f32 fNearY;
	if( fHalfFovY != 0.0f ) {
		fNearY = fNearZ * _GetTan( fHalfFovY );
	} else {
		fNearY = fNearX * pViewport->fAspectHOW;
		fHalfFovY = fmath_Atan( fNearY, fNearZ );
	}

	pViewport->fHalfFOVX = fHalfFovX;
	pViewport->fFullFOVX = 2.0f * fHalfFovX;
	pViewport->fHalfFOVY = fHalfFovY;
	pViewport->fFullFOVY = 2.0f * fHalfFovY;
	pViewport->fTanHalfFOVX = fTanX;
	pViewport->fTanHalfFOVY = _GetTan( fHalfFovY );
	_SetPlanes( pViewport );

	const f32 fOODepth = 1.0f / ( fFarZ - fNearZ );
	Projection_t &Projection = ( (Viewport_t *)pViewport )->Projection;
	Projection = {};
	Projection.bPerspective = true;
	Projection.fScaleX = 2.0f * fNearZ * ( 1.0f / ( 2.0f * fNearX ) );
	Projection.fScaleY = 2.0f * fNearZ * ( 1.0f / ( 2.0f * fNearY ) );
	Projection.fScaleZ = fFarZ * fOODepth;
	Projection.fOffsetZ = -fFarZ * fNearZ * fOODepth;
}


// The unit is a pixel. 3D has its origin in the middle and y pointing up, and 2D has it at the
// top left and y pointing down.
void _InitOrtho( FViewport_t *pViewport, FViewportType_e nType, f32 fNearZ, f32 fFarZ, const Area_t &Area, FTexDef_t *pTexDef ) {
	if( !pViewport ) {
		return;
	}
	_InitShared( pViewport, nType, fNearZ, fFarZ, Area, pTexDef );
	pViewport->fHalfFOVX = pViewport->fFullFOVX = pViewport->fTanHalfFOVX = 0.0f;
	pViewport->fHalfFOVY = pViewport->fFullFOVY = pViewport->fTanHalfFOVY = 0.0f;
	_SetPlanes( pViewport );

	const bool b2D = ( nType == FVIEWPORT_TYPE_ORTHO2D );
	const f32 fOODepth = 1.0f / ( fFarZ - fNearZ );
	Projection_t &Projection = ( (Viewport_t *)pViewport )->Projection;
	Projection = {};
	Projection.fScaleX = 2.0f * pViewport->OORes.x;
	Projection.fScaleY = ( b2D ? -2.0f : 2.0f ) * pViewport->OORes.y;
	Projection.fScaleZ = fOODepth;
	Projection.fOffsetX = b2D ? -1.0f : 0.0f;
	Projection.fOffsetY = b2D ? 1.0f : 0.0f;
	Projection.fOffsetZ = -fNearZ * fOODepth;
}


// Vulkan rounds a colour to the nearest of the 256 steps. Direct3D 9 was always given the one below.
f32 _RoundColorDown( f32 fUnit ) {
	return (f32)(u32)( 255.0f * fUnit ) / 255.0f;
}

}	// namespace


BOOL fviewport_vk_WindowCreated( void ) {
	FViewport_pDefaultOrtho = fviewport_Create();
	_pDefault = fviewport_Create();
	if( !FViewport_pDefaultOrtho || !_pDefault ) {
		return FALSE;
	}
	fviewport_InitOrtho2D( FViewport_pDefaultOrtho, 0.1f, 2.0f );
	fviewport_InitPersp( _pDefault, FVIEWPORT_DEFAULT_HALFFOVX, FVIEWPORT_DEFAULT_NEARZ, FVIEWPORT_DEFAULT_FARZ );
	_pActive = _pDefault;
	return TRUE;
}


void fviewport_vk_WindowDestroyed( void ) {
	FViewport_pDefaultOrtho = nullptr;
	_pDefault = nullptr;
	_pActive = nullptr;
}


FViewport_t *fviewport_Create( void ) {
	Viewport_t *pNew = (Viewport_t *)fres_CreateAndAllocAndZero( NULL, NULL, _ViewportDestroyed, sizeof( Viewport_t ), NULL );
	return pNew ? &pNew->Public : nullptr;
}


void fviewport_InitPersp( FViewport_t *pViewport, f32 fHalfFOVX, f32 fNearZ, f32 fFarZ, FTexDef_t *pTexDef ) {
	_InitPersp( pViewport, fHalfFOVX, 0.0f, fNearZ, fFarZ, _GetWholeArea( pTexDef ), pTexDef );
}

void fviewport_InitPersp( FViewport_t *pViewport, f32 fHalfFOVX, f32 fNearZ, f32 fFarZ,
						  u32 nScreenLeftX, u32 nScreenTopY, u32 nWidth, u32 nHeight, FTexDef_t *pTexDef ) {
	_InitPersp( pViewport, fHalfFOVX, 0.0f, fNearZ, fFarZ, { nScreenLeftX, nScreenTopY, nWidth, nHeight }, pTexDef );
}

void fviewport_InitPersp( FViewport_t *pViewport, f32 fHalfFOVX, f32 fHalfFOVY, f32 fNearZ, f32 fFarZ, FTexDef_t *pTexDef ) {
	_InitPersp( pViewport, fHalfFOVX, fHalfFOVY, fNearZ, fFarZ, _GetWholeArea( pTexDef ), pTexDef );
}

void fviewport_InitPersp( FViewport_t *pViewport, f32 fHalfFOVX, f32 fHalfFOVY, f32 fNearZ, f32 fFarZ,
						  u32 nScreenLeftX, u32 nScreenTopY, u32 nWidth, u32 nHeight, FTexDef_t *pTexDef ) {
	_InitPersp( pViewport, fHalfFOVX, fHalfFOVY, fNearZ, fFarZ, { nScreenLeftX, nScreenTopY, nWidth, nHeight }, pTexDef );
}


void fviewport_InitOrtho3D( FViewport_t *pViewport, f32 fNearZ, f32 fFarZ, FTexDef_t *pTexDef ) {
	_InitOrtho( pViewport, FVIEWPORT_TYPE_ORTHO3D, fNearZ, fFarZ, _GetWholeArea( pTexDef ), pTexDef );
}

void fviewport_InitOrtho3D( FViewport_t *pViewport, f32 fNearZ, f32 fFarZ,
							u32 nScreenLeftX, u32 nScreenTopY, u32 nWidth, u32 nHeight, FTexDef_t *pTexDef ) {
	_InitOrtho( pViewport, FVIEWPORT_TYPE_ORTHO3D, fNearZ, fFarZ, { nScreenLeftX, nScreenTopY, nWidth, nHeight }, pTexDef );
}

void fviewport_InitOrtho2D( FViewport_t *pViewport, f32 fNearZ, f32 fFarZ, FTexDef_t *pTexDef ) {
	_InitOrtho( pViewport, FVIEWPORT_TYPE_ORTHO2D, fNearZ, fFarZ, _GetWholeArea( pTexDef ), pTexDef );
}


FViewport_t *fviewport_SetActive( FViewport_t *pViewport ) {
	FViewport_t *pPrevious = fviewport_GetActive();
	_pActive = pViewport ? pViewport : _pDefault;
	return pPrevious;
}


FViewport_t *fviewport_GetActive( void ) {
	return ( _pActive != _pDefault ) ? _pActive : nullptr;
}


// TODO: Render targets (step 5j in docs/PORT_PLAN.md).
void fviewport_Clear( u32 nClearFlags, f32 fUnitRed, f32 fUnitGreen, f32 fUnitBlue, f32 fDepthValue, u32 nStencilValue ) {
	FASSERT( _pActive );
	if( _pActive->pTexDef ) {
		FVK_NOT_DRAWN_YET();
		return;
	}

	FVkClear_t Clear = {};
	Clear.bColor = ( nClearFlags & FVIEWPORT_CLEARFLAG_COLOR ) != 0;
	Clear.bDepth = ( nClearFlags & FVIEWPORT_CLEARFLAG_DEPTH ) != 0;
	Clear.bStencil = ( nClearFlags & FVIEWPORT_CLEARFLAG_STENCIL ) != 0;
	Clear.Color = { { _RoundColorDown( fUnitRed ), _RoundColorDown( fUnitGreen ), _RoundColorDown( fUnitBlue ), 0.0f } };
	Clear.DepthStencil = { FMATH_MAX( 0.0f, FMATH_MIN( 1.0f, fDepthValue ) ), nStencilValue & 0xff };

	const VkRect2D Area = { { (s32)_pActive->nScreenLeftX, (s32)_pActive->nScreenTopY }, { _pActive->nWidth, _pActive->nHeight } };
	fvk_frame_Clear( Clear, Area );
}


void fviewport_vk_GetToPicture( const CFMtx43A &ToView, f32 (&aafToPicture)[4][4] ) {
	FASSERT( _pActive );
	const Projection_t &Projection = _GetProjection( _pActive );
	for( u32 i = 0; i < 4; ++i ) {
		const f32 *pfFrom = ToView.aa[i];
		const f32 fW = ( i == 3 ) ? 1.0f : 0.0f;		// The last one is a position, and the others are directions
		aafToPicture[i][0] = pfFrom[0] * Projection.fScaleX + fW * Projection.fOffsetX;
		aafToPicture[i][1] = pfFrom[1] * Projection.fScaleY + fW * Projection.fOffsetY;
		aafToPicture[i][2] = pfFrom[2] * Projection.fScaleZ + fW * Projection.fOffsetZ;
		aafToPicture[i][3] = Projection.bPerspective ? pfFrom[2] : fW;
	}
}


// TODO: Render targets (step 5j in docs/PORT_PLAN.md).
bool fviewport_vk_Apply( VkCommandBuffer hCommands ) {
	FASSERT( _pActive );
	if( _pActive->pTexDef ) {
		FVK_NOT_DRAWN_YET();
		return false;
	}
	if( !_pActive->nWidth || !_pActive->nHeight ) {
		return false;
	}

	// The middle of a pixel is at a whole number in Direct3D 9, and half a pixel further in Vulkan. The
	// negative height turns the y axis.
	VkViewport Viewport = {};
	Viewport.x = (f32)_pActive->nScreenLeftX + 0.5f;
	Viewport.y = (f32)_pActive->nScreenBottomY + 0.5f;
	Viewport.width = (f32)_pActive->nWidth;
	Viewport.height = -(f32)_pActive->nHeight;
	Viewport.maxDepth = 1.0f;
	vkCmdSetViewport( hCommands, 0, 1, &Viewport );

	const VkRect2D Area = { { (s32)_pActive->nScreenLeftX, (s32)_pActive->nScreenTopY }, { _pActive->nWidth, _pActive->nHeight } };
	vkCmdSetScissor( hCommands, 0, 1, &Area );
	return true;
}


// Returns the distance from the camera, along its z axis. In the result, x and y are from -1 to 1
// if the point is on the screen.
f32 fviewport_ComputeUnitOrtho3DScreenPoint_WS( const FViewport_t *pViewport, const CFMtx43A *pCamMtx, const CFVec3A *pPoint_WS, CFVec3A *pPoint_SS ) {
	const Projection_t &Projection = _GetProjection( pViewport );
	CFVec3A Point_VS;
	pCamMtx->MulPoint( Point_VS, *pPoint_WS );

	pPoint_SS->x = Point_VS.x * Projection.fScaleX + Projection.fOffsetX;
	pPoint_SS->y = Point_VS.y * Projection.fScaleY + Projection.fOffsetY;
	pPoint_SS->z = Point_VS.z * Projection.fScaleZ + Projection.fOffsetZ;
	if( Projection.bPerspective ) {
		pPoint_SS->Mul( 1.0f / Point_VS.z );
	}
	return Point_VS.z;
}


// As a part of half the picture's width. An orthographic viewport returns the radius as it is,
// and -1 is for a sphere that is behind the camera.
f32 fviewport_ComputeScreenRadius_WS( const FViewport_t *pViewport, const CFMtx43A *pCamMtx, const CFSphere *pSphere_WS ) {
	const Projection_t &Projection = _GetProjection( pViewport );
	const f32 fRadius = pSphere_WS->m_fRadius;
	const f32 fViewZ = pCamMtx->m44.MultPoint( pSphere_WS->m_Pos ).z;

	if( fViewZ < -fRadius ) {
		return -1.0f;
	}
	if( !Projection.bPerspective ) {
		return fRadius;
	}
	return ( fViewZ > _MIN_VIEW_Z ) ? ( fRadius * Projection.fScaleX ) / fViewZ : 1.0f;
}


// Returns FALSE if the middle of the sphere is behind the camera. The result is then the place where
// it would be if the camera could see backwards. Its z is the distance from the camera, along
// the camera's z axis.
BOOL fviewport_ComputeScreenPointAndSize_WS( const FViewport_t *pViewport, const CFMtx43A *pCamMtx, const CFSphere *pSphere_WS, CFSphere *pResult_SS ) {
	const Projection_t &Projection = _GetProjection( pViewport );
	const CFVec3 Point_VS = pCamMtx->m44.MultPoint( pSphere_WS->m_Pos );
	const bool bInFront = Point_VS.z > 0.0f;

	pResult_SS->m_Pos.x = Point_VS.x * Projection.fScaleX + Projection.fOffsetX;
	pResult_SS->m_Pos.y = Point_VS.y * Projection.fScaleY + Projection.fOffsetY;
	pResult_SS->m_Pos.z = Point_VS.z;
	pResult_SS->m_fRadius = pSphere_WS->m_fRadius;

	f32 fOODistance = 1.0f;
	if( Projection.bPerspective ) {
		const f32 fDistance = FMATH_FABS( Point_VS.z );
		if( fDistance > _MIN_VIEW_Z ) {
			fOODistance = 1.0f / fDistance;
		} else {
			fOODistance = ( Point_VS.z >= 0.0f ) ? 10000.0f : -10000.0f;
		}
		pResult_SS->m_fRadius *= Projection.fScaleX;
	}
	pResult_SS->m_Pos.x *= fOODistance;
	pResult_SS->m_Pos.y *= fOODistance;
	pResult_SS->m_fRadius *= bInFront ? fOODistance : -fOODistance;
	return bInFront;
}
