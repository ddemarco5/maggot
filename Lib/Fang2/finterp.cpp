//////////////////////////////////////////////////////////////////////////////////////
// finterp.cpp - PC port: draws frames between fixed simulation ticks.
//
// See finterp.h.
//////////////////////////////////////////////////////////////////////////////////////
#include "fang.h"
#include "finterp.h"
#include "floop.h"
#include "fworld.h"
#include "fmesh.h"
#include "fcamera.h"
#include "fmath.h"

#include <unordered_map>

// A pose moving further than this in one tick is a teleport (respawn, checkpoint
// restore, camera cut, reused object), not motion: it is drawn unblended.
#define _TELEPORT_DIST_SQ			( 12.0f * 12.0f )
#define _CAMERA_TELEPORT_DIST_SQ	( 20.0f * 20.0f )
#define _CAMERA_CUT_MIN_DOT			0.0f		// more than 90 degrees in one tick is a cut

//-----------------------------------------------------------------------------------------------------------------

struct _MeshPose_t {
	CFXfm Xfm;
	CFMtx43A *paBones;			// nBones matrices, or NULL
};

struct _MeshRecord_t {
	CFWorldMesh *pWorldMesh;
	FMesh_t *pMesh;				// detects a reused object
	u32 nBones;
	u32 nCur;					// index of the latest pose in aPose
	u32 nStamp, nPrevStamp;		// FLoop_nTickStamp of aPose[nCur] and of the other pose
	_MeshPose_t aPose[2];
	BOOL8 bApplied;
};

struct _CameraRecord_t {
	CFCamera *pCamera;
	CFXfm aFinal[2], aXfm[2];
	u32 nCur;
	u32 nStamp, nPrevStamp;
	BOOL8 bApplied;
};

static std::unordered_map<CFWorldMesh *, _MeshRecord_t *> _Meshes;
static _CameraRecord_t *_paCameras = NULL;
static u32 _nCameras = 0;
static BOOL _bApplied = FALSE;

//-----------------------------------------------------------------------------------------------------------------

BOOL finterp_IsEnabled( void ) {
	return floop_IsFixedTickEnabled() && Fang_ConfigDefs.bLoop_InterpolateTicks;
}

static void _FreeRecord( _MeshRecord_t *pRec ) {
	for( u32 i = 0; i < 2; ++i ) {
		if( pRec->aPose[i].paBones ) {
			fang_Free( pRec->aPose[i].paBones );
		}
	}
	fang_Free( pRec );
}

void finterp_Forget( void ) {
	for( auto &Entry : _Meshes ) {
		_FreeRecord( Entry.second );
	}
	_Meshes.clear();
	_nCameras = 0;
	_bApplied = FALSE;
}

static void _CaptureMesh( CFWorldMesh *pWM, u32 nStamp ) {
	_MeshRecord_t *pRec;
	auto It = _Meshes.find( pWM );
	u32 nBones = ( pWM->GetBoneMtxPalette() && pWM->m_pMesh ) ? pWM->m_pMesh->nBoneCount : 0;

	if( It == _Meshes.end() ) {
		pRec = (_MeshRecord_t *)fang_Malloc( sizeof( _MeshRecord_t ), 16 );
		if( !pRec ) {
			return;
		}
		fang_MemZero( pRec, sizeof( _MeshRecord_t ) );
		pRec->pWorldMesh = pWM;
		_Meshes[ pWM ] = pRec;
	} else {
		pRec = It->second;
	}

	if( pRec->pMesh != pWM->m_pMesh || pRec->nBones != nBones ) {
		// new or reused object: no previous pose
		for( u32 i = 0; i < 2; ++i ) {
			if( pRec->aPose[i].paBones ) {
				fang_Free( pRec->aPose[i].paBones );
				pRec->aPose[i].paBones = NULL;
			}
			if( nBones ) {
				pRec->aPose[i].paBones = (CFMtx43A *)fang_Malloc( nBones * sizeof( CFMtx43A ), 16 );
			}
		}
		pRec->pMesh = pWM->m_pMesh;
		pRec->nBones = ( nBones && pRec->aPose[0].paBones && pRec->aPose[1].paBones ) ? nBones : 0;
		pRec->nStamp = pRec->nPrevStamp = 0;
	}

	pRec->nCur ^= 1;
	pRec->nPrevStamp = pRec->nStamp;
	pRec->nStamp = nStamp;

	_MeshPose_t *pPose = &pRec->aPose[ pRec->nCur ];
	pPose->Xfm = pWM->m_Xfm;
	if( pRec->nBones ) {
		CFMtx43A **ppPalette = pWM->GetBoneMtxPalette();
		for( u32 i = 0; i < pRec->nBones; ++i ) {
			pPose->paBones[i] = *ppPalette[i];
		}
	}
}

void finterp_CaptureTick( void ) {
	if( !finterp_IsEnabled() ) {
		return;
	}
	FASSERT( !_bApplied );

	u32 nStamp = FLoop_nTickStamp;

	for( CFWorldTracker *pTracker = CFWorldTracker::GetFirstTracker(); pTracker; pTracker = CFWorldTracker::GetNextTracker( pTracker ) ) {
		if( pTracker->GetType() == FWORLD_TRACKERTYPE_MESH ) {
			_CaptureMesh( (CFWorldMesh *)pTracker, nStamp );
		}
	}

	// drop objects that left the world
	for( auto It = _Meshes.begin(); It != _Meshes.end(); ) {
		if( It->second->nStamp != nStamp ) {
			_FreeRecord( It->second );
			It = _Meshes.erase( It );
		} else {
			++It;
		}
	}

	// cameras
	u32 nCameras = fcamera_GetCameraCount();
	if( nCameras != _nCameras ) {
		if( _paCameras ) {
			fang_Free( _paCameras );
		}
		_paCameras = nCameras ? (_CameraRecord_t *)fang_Malloc( nCameras * sizeof( _CameraRecord_t ), 16 ) : NULL;
		_nCameras = _paCameras ? nCameras : 0;
		if( _paCameras ) {
			fang_MemZero( _paCameras, _nCameras * sizeof( _CameraRecord_t ) );
		}
	}
	for( u32 i = 0; i < _nCameras; ++i ) {
		_CameraRecord_t *pRec = &_paCameras[i];
		CFCamera *pCamera = fcamera_GetCameraByIndex( i );
		if( pRec->pCamera != pCamera ) {
			pRec->pCamera = pCamera;
			pRec->nStamp = pRec->nPrevStamp = 0;
		}
		if( !pCamera || !pCamera->IsInited() ) {
			continue;
		}
		pRec->nCur ^= 1;
		pRec->nPrevStamp = pRec->nStamp;
		pRec->nStamp = nStamp;
		pRec->aFinal[ pRec->nCur ] = *pCamera->PCPort_GetFinalXfmForInterp();
		pRec->aXfm[ pRec->nCur ] = *pCamera->PCPort_GetXfmForInterp();
	}
}

//-----------------------------------------------------------------------------------------------------------------

// Blends two poses whose axes are scaled by fScale0/fScale1: slerped rotation,
// lerped position and scale. With bUnitAxes the result's axes are left unit
// length (rfDestScale still returns the blended scale).
static void _BlendMtx( CFMtx43A &rDest, f32 &rfDestScale, const CFMtx43A &rM0, f32 fScale0, const CFMtx43A &rM1, f32 fScale1, f32 fAlpha, BOOL bUnitAxes=FALSE ) {
	CFQuatA Q0, Q1, Q;

	// BuildMtx() writes only the 3x3 part: take the w components from a real pose
	rDest = rM1;

	if( fScale0 <= 0.0f || fScale1 <= 0.0f ) {
		rfDestScale = fScale1;
		return;
	}

	Q0.BuildQuat( rM0, 1.0f / fScale0 );
	Q1.BuildQuat( rM1, 1.0f / fScale1 );
	Q.ReceiveSlerpOf( fAlpha, Q0, Q1 );

	rfDestScale = fScale0 + ( fScale1 - fScale0 ) * fAlpha;
	if( bUnitAxes ) {
		Q.BuildMtx( rDest );
	} else {
		Q.BuildMtx( rDest, rfDestScale );
	}
	rDest.m_vPos.Lerp( fAlpha, rM0.m_vPos, rM1.m_vPos );
}

static BOOL _SameMtx( const CFMtx43A &rM0, const CFMtx43A &rM1 ) {
	return !memcmp( &rM0, &rM1, sizeof( CFMtx43A ) );
}

void finterp_ApplyForDraw( f32 fUnitAlpha ) {
	if( !finterp_IsEnabled() || _bApplied ) {
		return;
	}
	FMATH_CLAMP_UNIT_FLOAT( fUnitAlpha );
	u32 nStamp = FLoop_nTickStamp;

	for( auto &Entry : _Meshes ) {
		_MeshRecord_t *pRec = Entry.second;
		pRec->bApplied = FALSE;

		if( pRec->nStamp != nStamp || pRec->nPrevStamp != ( nStamp - 1 ) || fUnitAlpha >= 1.0f ) {
			continue;
		}
		CFWorldMesh *pWM = pRec->pWorldMesh;
		if( pWM->m_pMesh != pRec->pMesh ) {
			continue;
		}

		const _MeshPose_t *pPrev = &pRec->aPose[ pRec->nCur ^ 1 ];
		const _MeshPose_t *pCur = &pRec->aPose[ pRec->nCur ];

		if( pPrev->Xfm.m_MtxF.m_vPos.DistSq( pCur->Xfm.m_MtxF.m_vPos ) > _TELEPORT_DIST_SQ ) {
			continue;
		}

		BOOL bXfmMoved = !_SameMtx( pPrev->Xfm.m_MtxF, pCur->Xfm.m_MtxF ) || ( pPrev->Xfm.m_fScaleF != pCur->Xfm.m_fScaleF );
		if( bXfmMoved ) {
			CFMtx43A Mtx;
			f32 fScale;
			_BlendMtx( Mtx, fScale, pPrev->Xfm.m_MtxF, pPrev->Xfm.m_fScaleF, pCur->Xfm.m_MtxF, pCur->Xfm.m_fScaleF, fUnitAlpha, TRUE );
			pWM->m_Xfm.BuildFromMtx( Mtx, fScale );	// wants unit axes, applies the scale
			pRec->bApplied = TRUE;
		}

		if( pRec->nBones && pWM->GetBoneMtxPalette() ) {
			CFMtx43A **ppPalette = pWM->GetBoneMtxPalette();
			for( u32 i = 0; i < pRec->nBones; ++i ) {
				const CFMtx43A &rB0 = pPrev->paBones[i];
				const CFMtx43A &rB1 = pCur->paBones[i];
				if( _SameMtx( rB0, rB1 ) ) {
					continue;
				}
				f32 fScale0 = rB0.m_vRight.Mag();
				f32 fScale1 = rB1.m_vRight.Mag();
				f32 fScale;
				_BlendMtx( *ppPalette[i], fScale, rB0, fScale0, rB1, fScale1, fUnitAlpha );
				pRec->bApplied = TRUE;
			}
		}
	}

	for( u32 i = 0; i < _nCameras; ++i ) {
		_CameraRecord_t *pRec = &_paCameras[i];
		pRec->bApplied = FALSE;
		if( !pRec->pCamera || pRec->nStamp != nStamp || pRec->nPrevStamp != ( nStamp - 1 ) || fUnitAlpha >= 1.0f ) {
			continue;
		}

		const CFXfm &rPrevFinal = pRec->aFinal[ pRec->nCur ^ 1 ];
		const CFXfm &rCurFinal = pRec->aFinal[ pRec->nCur ];
		// MtxR is the camera's pose in the world
		if( rPrevFinal.m_MtxR.m_vPos.DistSq( rCurFinal.m_MtxR.m_vPos ) > _CAMERA_TELEPORT_DIST_SQ ||
			rPrevFinal.m_MtxR.m_vFront.Dot( rCurFinal.m_MtxR.m_vFront ) < _CAMERA_CUT_MIN_DOT ) {
			continue;
		}

		for( u32 nXfm = 0; nXfm < 2; ++nXfm ) {
			const CFXfm &rPrev = nXfm ? pRec->aXfm[ pRec->nCur ^ 1 ] : rPrevFinal;
			const CFXfm &rCur = nXfm ? pRec->aXfm[ pRec->nCur ] : rCurFinal;
			if( _SameMtx( rPrev.m_MtxR, rCur.m_MtxR ) ) {
				continue;
			}
			CFMtx43A Pose;
			f32 fScale;
			_BlendMtx( Pose, fScale, rPrev.m_MtxR, 1.0f, rCur.m_MtxR, 1.0f, fUnitAlpha );
			CFXfm *pDest = nXfm ? pRec->pCamera->PCPort_GetXfmForInterp() : pRec->pCamera->PCPort_GetFinalXfmForInterp();
			pDest->BuildFromInvMtx( Pose );
			pRec->bApplied = TRUE;
		}
		if( pRec->bApplied ) {
			pRec->pCamera->InvalidateCacheKeys();
		}
	}

	_bApplied = TRUE;
}

void finterp_RestoreAfterDraw( void ) {
	if( !_bApplied ) {
		return;
	}
	_bApplied = FALSE;

	for( auto &Entry : _Meshes ) {
		_MeshRecord_t *pRec = Entry.second;
		if( !pRec->bApplied ) {
			continue;
		}
		pRec->bApplied = FALSE;

		CFWorldMesh *pWM = pRec->pWorldMesh;
		const _MeshPose_t *pCur = &pRec->aPose[ pRec->nCur ];
		pWM->m_Xfm = pCur->Xfm;	// exactly as simulated
		if( pRec->nBones && pWM->GetBoneMtxPalette() ) {
			CFMtx43A **ppPalette = pWM->GetBoneMtxPalette();
			for( u32 i = 0; i < pRec->nBones; ++i ) {
				*ppPalette[i] = pCur->paBones[i];
			}
		}
	}

	for( u32 i = 0; i < _nCameras; ++i ) {
		_CameraRecord_t *pRec = &_paCameras[i];
		if( !pRec->bApplied ) {
			continue;
		}
		pRec->bApplied = FALSE;
		*pRec->pCamera->PCPort_GetFinalXfmForInterp() = pRec->aFinal[ pRec->nCur ];
		*pRec->pCamera->PCPort_GetXfmForInterp() = pRec->aXfm[ pRec->nCur ];
		pRec->pCamera->InvalidateCacheKeys();
	}
}
