//////////////////////////////////////////////////////////////////////////////////////
// menumouse.cpp - PC port: mouse pointer support for the game's menus.
//
// See menumouse.h.
//////////////////////////////////////////////////////////////////////////////////////
#include "fang.h"
#include "menumouse.h"
#include "ftext.h"
#include "fmath.h"
#include "fclib.h"

#if FANG_PLATFORM_WIN
	#include "fkbm.h"
#endif

#define _MAX_TARGETS		256

typedef struct {
	u32 nContext;
	f32 fX0, fY0, fX1, fY1;
	u8 nKind;
	s32 nIndex;
} _Target_t;

static _Target_t _aBuilding[ _MAX_TARGETS ], _aPublished[ _MAX_TARGETS ];
static u32 _nBuilding = 0, _nPublished = 0;
static BOOL _bDrawing = FALSE;

void menumouse_BeginDraw( void ) {
	_nBuilding = 0;
	_bDrawing = TRUE;
}

void menumouse_EndDraw( void ) {
	if( !_bDrawing ) {
		return;
	}
	fang_MemCopy( _aPublished, _aBuilding, _nBuilding * sizeof( _Target_t ) );
	_nPublished = _nBuilding;
	_bDrawing = FALSE;
}

void menumouse_AddRect( u32 nContext, f32 fX0, f32 fY0, f32 fX1, f32 fY1, MenuMouse_Kind_e eKind, s32 nIndex ) {
#if FANG_PLATFORM_WIN
	if( !_bDrawing || _nBuilding >= _MAX_TARGETS || !fkbm_IsInstalled() ) {
		return;
	}
	_Target_t *pTarget = &_aBuilding[ _nBuilding++ ];
	pTarget->nContext = nContext;
	pTarget->fX0 = FMATH_MIN( fX0, fX1 );
	pTarget->fX1 = FMATH_MAX( fX0, fX1 );
	pTarget->fY0 = FMATH_MIN( fY0, fY1 );
	pTarget->fY1 = FMATH_MAX( fY0, fY1 );
	pTarget->nKind = (u8)eKind;
	pTarget->nIndex = nIndex;
#endif
}

BOOL menumouse_AddLetters( u32 nContext, u32 nFirstLetter, MenuMouse_Kind_e eKind, s32 nIndex, f32 fGrowLeft ) {
#if FANG_PLATFORM_WIN
	if( !_bDrawing || !fkbm_IsInstalled() ) {
		return FALSE;
	}
	f32 fX0, fY0, fX1, fY1;
	if( !ftext_GetQueuedLetterBounds( nFirstLetter, ftext_GetQueuedLetterCount(), &fX0, &fY0, &fX1, &fY1 ) ) {
		return FALSE;
	}
	// a little slack so the gaps between rows and letters don't flicker the hover
	f32 fHeight = fY1 - fY0;
	f32 fPad = fHeight * 0.2f;
	menumouse_AddRect( nContext, fX0 - fPad - fGrowLeft * fHeight, fY0 - fPad, fX1 + fPad, fY1 + fPad, eKind, nIndex );
	return TRUE;
#else
	return FALSE;
#endif
}

void menumouse_WidenItemRows( u32 nContext ) {
	f32 fMinX = FMATH_MAX_FLOAT, fMaxX = -FMATH_MAX_FLOAT;
	u32 i, nItems = 0;
	for( i = 0; i < _nBuilding; ++i ) {
		if( _aBuilding[i].nContext == nContext && _aBuilding[i].nKind == MENUMOUSE_ITEM ) {
			fMinX = FMATH_MIN( fMinX, _aBuilding[i].fX0 );
			fMaxX = FMATH_MAX( fMaxX, _aBuilding[i].fX1 );
			++nItems;
		}
	}
	if( nItems < 2 ) {
		return;
	}
	for( i = 0; i < _nBuilding; ++i ) {
		if( _aBuilding[i].nContext == nContext && _aBuilding[i].nKind == MENUMOUSE_ITEM ) {
			_aBuilding[i].fX0 = fMinX;
			_aBuilding[i].fX1 = fMaxX;
		}
	}
}

BOOL menumouse_Poll( u32 nContext, MenuMouse_Input_t *pInput ) {
	fang_MemZero( pInput, sizeof( MenuMouse_Input_t ) );

#if FANG_PLATFORM_WIN
	if( !fkbm_IsInstalled() ) {
		return FALSE;
	}
	fkbm_UseMenuPointer();

	pInput->bMoved = fkbm_HasMenuPointerMoved();
	pInput->bLeftClick = fkbm_WasMenuClicked( 0 );
	pInput->bRightClick = fkbm_WasMenuClicked( 1 );

	f32 fX, fY;
	BOOL bPointer = fkbm_GetMenuPointer( &fX, &fY );

	// buttons win over item rows they overlap
	s32 nBest = -1;
	for( u32 i = 0; i < _nPublished; ++i ) {
		const _Target_t *pTarget = &_aPublished[i];
		if( pTarget->nContext != nContext ) {
			continue;
		}
		if( pTarget->nKind == MENUMOUSE_ITEM ) {
			pInput->bContextHasItems = TRUE;
		}
		if( !bPointer || fX < pTarget->fX0 || fX > pTarget->fX1 || fY < pTarget->fY0 || fY > pTarget->fY1 ) {
			continue;
		}
		if( nBest < 0 || ( _aPublished[nBest].nKind == MENUMOUSE_ITEM && pTarget->nKind != MENUMOUSE_ITEM ) ) {
			nBest = (s32)i;
		} else if( ( _aPublished[nBest].nKind == MENUMOUSE_ITEM ) == ( pTarget->nKind == MENUMOUSE_ITEM ) ) {
			// overlapping targets of the same priority (padded rows, mesh bounds): the nearer centre wins
			f32 fBestDY = FMATH_FABS( fY - ( _aPublished[nBest].fY0 + _aPublished[nBest].fY1 ) * 0.5f );
			f32 fDY = FMATH_FABS( fY - ( pTarget->fY0 + pTarget->fY1 ) * 0.5f );
			if( fDY < fBestDY ) {
				nBest = (s32)i;
			}
		}
	}
	if( nBest >= 0 ) {
		pInput->bOverTarget = TRUE;
		pInput->fPointerX = fX;
		pInput->fPointerY = fY;
		pInput->fTargetX0 = _aPublished[nBest].fX0;
		pInput->fTargetX1 = _aPublished[nBest].fX1;
		pInput->eKind = (MenuMouse_Kind_e)_aPublished[nBest].nKind;
		pInput->nIndex = _aPublished[nBest].nIndex;
	}
	return TRUE;
#else
	return FALSE;
#endif
}
