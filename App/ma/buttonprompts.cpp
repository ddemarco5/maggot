//////////////////////////////////////////////////////////////////////////////////////
// buttonprompts.cpp - PC port: button prompts name the player's keys. See buttonprompts.h.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fclib.h"
#include "fmath.h"
#include <wchar.h>
#include "fpadio.h"
#include "buttonprompts.h"
#if FANG_PLATFORM_WIN
#include "fkbm.h"
#endif

#define _MAX_WATCHED		48
#define _MAX_PHRASE_LEN		160

typedef struct {
	cwchar **ppwszSlot;
	cwchar *pwszTableText;		// what the table put in the slot (never read after it was copied)
	u32 nSets;
	wchar awcOriginal[ _MAX_PHRASE_LEN ];
	wchar awcRewritten[ _MAX_PHRASE_LEN ];
} _Watched_t;

static _Watched_t _aWatched[ _MAX_WATCHED ];
static u32 _nWatched;
static BOOL _bShowingKeys;
static u32 _nBindingsGeneration = (u32)-1;

static BOOL _IsLetter( wchar wc ) {
	return ( wc >= L'A' && wc <= L'Z' ) || ( wc >= L'a' && wc <= L'z' );
}

static BOOL _StartsWith( cwchar *pwsz, cwchar *pwszPrefix ) {
	while( *pwszPrefix ) {
		if( *pwsz++ != *pwszPrefix++ ) {
			return FALSE;
		}
	}
	return TRUE;
}

static cwchar *_KeyName( ButtonPrompt_e eButton, u32 nSets ) {
#if FANG_PLATFORM_WIN
	static const u32 _anPadInputs[ BUTTONPROMPT_COUNT ] = {
		FPADIO_INPUT_CROSS_BOTTOM, FPADIO_INPUT_CROSS_RIGHT, FPADIO_INPUT_CROSS_LEFT, FPADIO_INPUT_CROSS_TOP, FPADIO_INPUT_START,
		FPADIO_INPUT_TRIGGER_LEFT, FPADIO_INPUT_TRIGGER_RIGHT,
	};
	cwchar *pwszName = fkbm_GetPromptKeyName( _anPadInputs[ eButton ], nSets );
	if( !pwszName && eButton == BUTTONPROMPT_START ) {
		// no key is Start in the menus, where A does the same
		pwszName = fkbm_GetPromptKeyName( FPADIO_INPUT_CROSS_BOTTOM, nSets );
	}
	return pwszName;
#else
	return NULL;
#endif
}

// The button named at pwsz, just after "Press ": "A", "START", "Y Button",
// "the B Button". *pnLength gets how many characters name it.
static BOOL _ParseButton( cwchar *pwsz, ButtonPrompt_e *peButton, u32 *pnLength ) {
	static const struct { cwchar *pwszName; ButtonPrompt_e eButton; } _aNames[] = {
		{ L"START", BUTTONPROMPT_START }, { L"Start", BUTTONPROMPT_START },
		{ L"A", BUTTONPROMPT_A }, { L"B", BUTTONPROMPT_B }, { L"X", BUTTONPROMPT_X }, { L"Y", BUTTONPROMPT_Y },
	};
	cwchar *p = pwsz;
	BOOL bThe = _StartsWith( p, L"the " );
	if( bThe ) {
		p += 4;
	}
	for( u32 i = 0; i < sizeof( _aNames ) / sizeof( _aNames[ 0 ] ); ++i ) {
		u32 nLen = fclib_wcslen( _aNames[ i ].pwszName );
		if( !_StartsWith( p, _aNames[ i ].pwszName ) || _IsLetter( p[ nLen ] ) ) {
			continue;
		}
		p += nLen;
		if( _StartsWith( p, L" Button" ) && !_IsLetter( p[ 7 ] ) ) {
			p += 7;
		} else if( bThe ) {
			return FALSE;
		}
		*peButton = _aNames[ i ].eButton;
		*pnLength = (u32)( p - pwsz );
		return TRUE;
	}
	return FALSE;
}

// Copies pwszIn with each "Press <button>" naming its key instead. With
// bNameKeys FALSE, only reports whether there is a button to rename. Returns
// FALSE when nothing was renamed (or it wouldn't fit).
static BOOL _Rewrite( cwchar *pwszIn, wchar *pwszOut, u32 nOutSize, u32 nSets, BOOL bNameKeys ) {
	u32 nOut = 0;
	BOOL bRenamed = FALSE;

	for( cwchar *p = pwszIn; *p; ) {
		ButtonPrompt_e eButton;
		u32 nLength;
		if( ( _StartsWith( p, L"Press " ) || _StartsWith( p, L"press " ) ) && ( p == pwszIn || !_IsLetter( p[ -1 ] ) ) &&
			_ParseButton( p + 6, &eButton, &nLength ) ) {
			if( !bNameKeys ) {
				return TRUE;
			}
			cwchar *pwszKey = _KeyName( eButton, nSets );
			if( pwszKey ) {
				u32 nKeyLen = fclib_wcslen( pwszKey );
				if( nOut + 6 + nKeyLen >= nOutSize ) {
					return FALSE;
				}
				fclib_wcsncpy( pwszOut + nOut, p, 6 );
				nOut += 6;
				fclib_wcsncpy( pwszOut + nOut, pwszKey, nKeyLen );
				nOut += nKeyLen;
				p += 6 + nLength;
				bRenamed = TRUE;
				continue;
			}
		}
		if( bNameKeys ) {
			if( nOut + 1 >= nOutSize ) {
				return FALSE;
			}
			pwszOut[ nOut++ ] = *p;
		}
		++p;
	}
	if( bNameKeys ) {
		pwszOut[ nOut ] = 0;
	}
	return bRenamed;
}

static void _Refresh( _Watched_t *pWatched, BOOL bKeys ) {
	if( bKeys && _Rewrite( pWatched->awcOriginal, pWatched->awcRewritten, _MAX_PHRASE_LEN, pWatched->nSets, TRUE ) ) {
		*pWatched->ppwszSlot = pWatched->awcRewritten;
	} else {
		*pWatched->ppwszSlot = pWatched->pwszTableText;
	}
}

// pwszText was just put in the slot by its table.
static void _Adopt( _Watched_t *pWatched, cwchar *pwszText ) {
	pWatched->pwszTableText = pwszText;
	fclib_wcsncpy( pWatched->awcOriginal, pwszText, _MAX_PHRASE_LEN - 1 );
	pWatched->awcOriginal[ _MAX_PHRASE_LEN - 1 ] = 0;
}

void buttonprompts_WatchPhrases( cwchar **papwszPhrases, u32 nCount, u32 nSets ) {
	for( u32 i = 0; i < nCount; ++i ) {
		cwchar **ppwszSlot = &papwszPhrases[ i ];
		cwchar *pwszText = *ppwszSlot;

		u32 j;
		for( j = 0; j < _nWatched && _aWatched[ j ].ppwszSlot != ppwszSlot; ++j );

		if( j < _nWatched ) {
			if( pwszText && pwszText != _aWatched[ j ].awcRewritten ) {
				_Adopt( &_aWatched[ j ], pwszText );
				_aWatched[ j ].nSets = nSets;
				_Refresh( &_aWatched[ j ], _bShowingKeys );
			}
			continue;
		}

		if( !pwszText || !_Rewrite( pwszText, NULL, 0, nSets, FALSE ) ) {
			continue;
		}
		if( _nWatched == _MAX_WATCHED ) {
			DEVPRINTF( "buttonprompts_WatchPhrases(): more than %u prompts - '%ls' keeps its pad button.\n", _MAX_WATCHED, pwszText );
			continue;
		}
		_Watched_t *pWatched = &_aWatched[ _nWatched++ ];
		pWatched->ppwszSlot = ppwszSlot;
		pWatched->nSets = nSets;
		_Adopt( pWatched, pwszText );
		_Refresh( pWatched, _bShowingKeys );
	}
}

void buttonprompts_Work( void ) {
#if FANG_PLATFORM_WIN
	BOOL bKeys = fkbm_IsKeyboardLastUsed();
	u32 nGeneration = fkbm_GetBindingsGeneration();
#else
	BOOL bKeys = FALSE;
	u32 nGeneration = 0;
#endif
	BOOL bAll = ( bKeys != _bShowingKeys ) || ( nGeneration != _nBindingsGeneration );
	_bShowingKeys = bKeys;
	_nBindingsGeneration = nGeneration;

	for( u32 i = 0; i < _nWatched; ++i ) {
		_Watched_t *pWatched = &_aWatched[ i ];
		cwchar *pwszNow = *pWatched->ppwszSlot;
		BOOL bRefresh = bAll;

		if( pwszNow != pWatched->awcRewritten && pwszNow != pWatched->pwszTableText ) {
			// the table was reloaded without telling us
			if( !pwszNow ) {
				continue;
			}
			_Adopt( pWatched, pwszNow );
			bRefresh = TRUE;
		}
		if( bRefresh ) {
			_Refresh( pWatched, bKeys );
		}
	}
}

void buttonprompts_PrintKeyBeside( FTextAreaHandle_t hArea, cwchar *pwszKey, BOOL bAreaColor,
								   void (*pFcnPrint)( const FTextAreaHandle_t, cwchar * ) ) {
	FTextArea_t *pArea = ftext_GetAttributes( hArea );
	if( !pArea || !pwszKey ) {
		return;
	}
	f32 fLeft = pArea->fUpperLeftX, fRight = pArea->fLowerRightX;
	FTextHorzAlign_e eAlign = pArea->oHorzAlign;

	pArea->fLowerRightX = fLeft - 0.008f;
	pArea->fUpperLeftX = FMATH_MAX( pArea->fLowerRightX - 0.2f, 0.0f );
	pArea->oHorzAlign = FTEXT_HORZ_ALIGN_RIGHT;

	wchar wszText[ 32 ];
	_snwprintf( wszText, 31, bAreaColor ? L"%ls" : L"~C" BUTTONPROMPTS_KEY_COLOR L"%ls", pwszKey );
	wszText[ 31 ] = 0;
	if( pFcnPrint ) {
		pFcnPrint( hArea, wszText );
	} else {
		ftext_PrintString( hArea, wszText );
	}

	pArea->fUpperLeftX = fLeft;
	pArea->fLowerRightX = fRight;
	pArea->oHorzAlign = eAlign;
}

cwchar *buttonprompts_GetKeyName( ButtonPrompt_e eButton, u32 nSets ) {
#if FANG_PLATFORM_WIN
	if( eButton < BUTTONPROMPT_COUNT && fkbm_IsKeyboardLastUsed() ) {
		return _KeyName( eButton, nSets );
	}
#endif
	return NULL;
}
