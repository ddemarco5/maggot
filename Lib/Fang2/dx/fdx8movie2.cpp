// DEPRECATED: replaced by Lib/Canine/movie. Not built; kept for reference until the
// Canine pivot.
//////////////////////////////////////////////////////////////////////////////////////
// fdx8movie2.cpp - PC/XBox implementation of Fang movie interface.
//
// Author: Russell Foushee   
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2002
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 12/20/02 rfoushee    Created.
//////////////////////////////////////////////////////////////////////////////////////

// Set this define so that our fang types don't get hijacked by bink!
#define RAD_NO_LOWERCASE_TYPES

#include "fmovie2.h"
#include "fres.h"
#include "fdx8.h"
#include "bink.h"
#include "fclib.h"
#include "fdatastreaming.h"

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// LOCAL DEFINES

#define _FMOVIE2_INTERNAL_MEMORY_BYTES ( 2*1024*1024 )

#if FANG_PLATFORM_WIN
#define _USE_STREAMING_MEMORY 0
#elif FANG_PLATFORM_XB
#define _USE_STREAMING_MEMORY 1
#endif


// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// LOCAL STRUCTURES

typedef struct {
	char *pszName;
	char *pszPath;
} _MovieTableEntry_t;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// LOCAL VARIABLES

// Module.
static BOOL _bModuleStarted;
static BOOL _bModuleInstalled;

// Bink Variables
static _MovieTableEntry_t *_apMovieTable = NULL;
static u32 _uNumMovieTableEntries = 0;
static HBINK _hBink; //handle to the bink movie
static BOOL _bMoviePaused; //is the movie paused?
static BOOL _bNextFrameReady;
static u32 _nSkippedFrames;
static u32 _uPlayFlags = FMOVIE2_PLAYFLAGS_NONE;

#if !_USE_STREAMING_MEMORY
//windows management variables
static u32 _nInternalMemoryBase; //the base address to the internal memory
static u32 _nCurrentMemoryHead; //the address to the head of the available memory from the internal chunk
static u32 _nNumMemoryAllocations; //the number of chunks of memory Bink has currently taken.
#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// LOCAL FUNCTIONS

static void* RADLINK _MovieAlloc ( U32 uNumBytes );
static void  RADLINK _MovieFree ( void* pMemToFree );

static BOOL _BuildMovieFilenameTable( cchar *pszBasePath, BOOL bScanSubDirs );
static BOOL _SearchDirectories ( cchar *pszBasePath, BOOL bScanSubDirs, 
							    _MovieTableEntry_t *apTableHead, u32 *puNumTableEntries ); 

#if FANG_PLATFORM_WIN
static BOOL _BltWinFrame( void );
static void _ReleaseMovieTexture( void );
#else
static BOOL _BltXBoxFrame( void );
#endif


// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// PUBLIC INTERFACE FUNCTIONS

BOOL fmovie2_ModuleStartup( void ) {
	FASSERT_MSG( ( ! _bModuleStarted ), "[ FMOVIE2 ] Error: Module already initialized !!!" );

	_bModuleStarted   = TRUE;
	_bModuleInstalled = FALSE;

	if( Fang_ConfigDefs.pszMovie_BasePathName == NULL ) {
		goto _ExitWithError;
	}

	RADSetMemory( _MovieAlloc, _MovieFree ); //comment in if we want to track memory usage

#if !_USE_STREAMING_MEMORY
	_nInternalMemoryBase = 0;
	_nCurrentMemoryHead = 0;
	_nNumMemoryAllocations = 0;
#endif

	_apMovieTable = NULL;
	_uNumMovieTableEntries = 0;

	//BINK VARIABLES (these variables are protected by the Mutex Object)
	_hBink = NULL;
	_bNextFrameReady = FALSE;
	_bMoviePaused = FALSE;
	_nSkippedFrames = 0;

	_apMovieTable = NULL;

	//success
	return TRUE;

	//FAILURE
	_ExitWithError:
	DEVPRINTF( "[ FMOVIE2 ] INFO: System Failed to Startup -- Will continue to run without movie support!\n");
	return TRUE;
} //fmovie2_ModuleStartup


void fmovie2_ModuleShutdown( void ) {

	fmovie2_Uninstall();

	_apMovieTable = NULL;
	_uNumMovieTableEntries = 0;

#if !_USE_STREAMING_MEMORY
	_nInternalMemoryBase = 0;
	_nCurrentMemoryHead = 0;
	_nNumMemoryAllocations = 0;
#endif

	_bModuleStarted = FALSE;

} //fmovie2_ModuleShutdown


FMovie2_Error_e fmovie2_Install( void ) {

	FASSERT_MSG( _bModuleStarted,     "[ FMOVIE2 ] Error: System not started !!!" );
	FASSERT_MSG( ! _bModuleInstalled, "[ FMOVIE2 ] Error: System already installed !!!" );

	//set up sound support (if running windows)
	//sound support on XBOX is automatically supported.
#if FANG_PLATFORM_WIN
	//first, set up bink
	if( !BinkSoundUseDirectSound( 0 ) )
	{
		DEVPRINTF( "[ FMOVIE2 ] Error %u: BinkSoundUseDirectSound failed !!!\n", __LINE__ );
		goto _ExitWithError;
	}
#endif

	// Unload all of the default converters and then just load the ones we need.
#if FANG_PLATFORM_XB
	BinkUnloadConverter( BINKCONVERTERSALL );
	BinkLoadConverter( BINKSURFACE32 );
#endif

	//next, scan the directory system for movies
	BOOL bScanSubDirs = TRUE;
	if( ! _BuildMovieFilenameTable ( Fang_ConfigDefs.pszMovie_BasePathName, bScanSubDirs ) ) {
		//not a catastrophic issue, just bail out.
		goto _ExitWithError;
	}

	//check to see if we have any movies to play.  If we don't then don't grab memory!
	if( _uNumMovieTableEntries == 0 )
		return FMOVIE2_NO_ERROR;

#if !_USE_STREAMING_MEMORY
	//grab memory here for parceling out to bink as needed
	//get a resource frame pointer
	FResFrame_t ResFrame;
	ResFrame = fres_GetFrame();
	_nInternalMemoryBase = ( u32 ) fres_Alloc( _FMOVIE2_INTERNAL_MEMORY_BYTES );
	if( _nInternalMemoryBase == 0 ){
		goto _ExitWithError;
	}
	_nCurrentMemoryHead = _nInternalMemoryBase;
#endif


	_bModuleInstalled = TRUE;
	return FMOVIE2_NO_ERROR;

	//FAILURE
	_ExitWithError:
	DEVPRINTF( "[ FMOVIE2 ] INFO: System Failed to Initialize -- Will continue to run without movie support!\n");
    return FMOVIE2_NO_ERROR; //Right now, the movie system failing to install is not catastrophic    
} // fmovie2_Install


void fmovie2_Uninstall( void ) {
	//this routine is responsible for cleaning up the system
	//at uninstall time...

	// PC port: the filename table lives in the resource memory of the run that
	// installed us, which the game releases right after this. Forget it, even
	// if the install itself failed, or the next Run in the same shell session
	// refuses to rebuild it ("Already previously initialized") and looks
	// movies up through freed memory - a crash on the first level with an
	// intro movie.
	_apMovieTable = NULL;
	_uNumMovieTableEntries = 0;

	if( ! _bModuleInstalled )
		return;

	fmovie2_Unload();

#if !_USE_STREAMING_MEMORY
	_nInternalMemoryBase = NULL;
	_nCurrentMemoryHead = NULL;
	_nNumMemoryAllocations = 0;
#endif

	_bModuleInstalled = FALSE;

} // fmovie2_Uninstall



BOOL fmovie2_IsInstalled( void ) {
	return _bModuleInstalled;
} // fmovie2_IsInstalled


void fmovie2_Play( cchar *pszFileName, f32 fVolume, cu32 uPlayFlags ) {

	//This routine starts the process to play movies and currently spews 
	//them to the backbuffer.

	_uPlayFlags = uPlayFlags;

	//A future version of this may accept a texture pointer which
	//overrides output to the frame buffer and writes the data to
	//the texture instead. 
#if FANG_PLATFORM_XB
	D3DSurface *pDX8BackBuffer;
#else
	IDirect3DSurface8 *pDX8BackBuffer;
#endif
	D3DSURFACE_DESC BackBufferSurfaceDesc;

	if( !_bModuleInstalled )
		return;

	if( _hBink ) {
		//we have a movie already loaded... Error out!
		DEVPRINTF( "[ FMOVIE2 ] Error : Attempting to Load a new Bink Movie with an Existing Movie still loaded!\n");
		return;
	}

	//search the MovieFilenameTable to see if this movie is in our table...
	_MovieTableEntry_t *pMovieEntry = NULL;
	for( u32 ui=0; ui<_uNumMovieTableEntries; ui++ ) {
		if( !fclib_stricmp( _apMovieTable[ ui ].pszName, pszFileName ) ) {
			//we found a filename match... record off this structure and break out!
			pMovieEntry = &_apMovieTable[ ui ];
			break;
		}
	}

	if( !pMovieEntry ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Couldn't find movie file %s in Movie Filename Table!\n", pszFileName );
		return;
	}

	//if we are here, we found this filename in the movie table, lets construct the filename and load it!
	char szFullMoviePathName[ MAX_PATH ];
	fclib_strcpy( szFullMoviePathName, pMovieEntry->pszPath );
	fclib_strcat( szFullMoviePathName, pMovieEntry->pszName );

	BOOL bFilenameLocalized = ffile_LocalizeFilename( szFullMoviePathName, FALSE ); //DO NOT RENAME FILE, JUST DETERMINE IF IT'S LOCALIZED

#if _USE_STREAMING_MEMORY
	FDS_StreamMgr.LockCache();
#endif

	u32 uFlags = 0;
	if( _uPlayFlags & FMOVIE2_PLAYFLAGS_LOADENTIREMOVIEINTOMEMORY )
		uFlags |= BINKPRELOADALL;

	// Next, check to see if we need to do any localization specific work
	if( bFilenameLocalized ) { 
		// We have to change the Bink track ID to the localized track ID, 
		// which happens to be the same ID as the Language Character itself.  (Spiffy, eh?)
		char cLanguageChar, cAudioLanguageChar;
		U32 nSoundTrack;
		ffile_GetLanguageChars( &cLanguageChar, &cAudioLanguageChar );
		nSoundTrack = (u32) cLanguageChar;
		BinkSetSoundTrack( 1, &nSoundTrack );

		// Next, let bink know that it needs to honor this reqest
		uFlags |= BINKSNDTRACK;
	}

	_hBink = BinkOpen( szFullMoviePathName, uFlags );
	if( !_hBink ) {
		//there was an error loading the bink file.
		DEVPRINTF( "[ FMOVIE2 ] Error : Couldn't load movie file %s\n", szFullMoviePathName );
		DEVPRINTF( "[ FMOVIE2 ] Error (cont) : %s\n", BinkGetError() );

#if _USE_STREAMING_MEMORY
		FDS_StreamMgr.UnlockCache();
#endif

		return;
	}

	//make sure the movie is no larger than the full screen buffer
//	CFTexInst *pFullscreenTex = fsh_GetFullScrTexture();
//	FTexDef_t *pTexDef = pFullscreenTex->GetTexDef();
//	if( ( _hBink->Width > pTexDef->TexInfo.nTexelsAcross) || 
//	    (_hBink->Height > pTexDef->TexInfo.nTexelsDown ) ) {


	//Get the backbuffer for determining attributes and flags
#if FANG_PLATFORM_WIN
	// PC port: the engine's colour buffer, which may be an offscreen render
	// target rather than the device back buffer (see fdx8vid.cpp).
	pDX8BackBuffer = FDX8_pSurfBack;
	pDX8BackBuffer->AddRef();
#else
	if( FAILED( FDX8_pDev->GetBackBuffer( 0, D3DBACKBUFFER_TYPE_MONO, &pDX8BackBuffer ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Could not get DX8 Backbuffer!\n");
		fmovie2_Unload();
		return;
	}
#endif

	if( FAILED( pDX8BackBuffer->GetDesc( &BackBufferSurfaceDesc ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Could not get DX8 Backbuffer Description!\n");
        pDX8BackBuffer->Release();
		fmovie2_Unload();
		return;
	}
    pDX8BackBuffer->Release();

#if !FANG_PLATFORM_WIN
	if( ( _hBink->Width > BackBufferSurfaceDesc.Width ) ||
	    ( _hBink->Height > BackBufferSurfaceDesc.Height ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Movie %s larger than fullscreen texture surface.  Unloading Movie!\n", szFullMoviePathName );
		fmovie2_Unload();
		return;
	}
#endif	// PC port: frames are scaled to fit (see _BltWinFrame), so any size works

	//last thing to do is set the volume (clamp it to valid ranges first)...
	FMATH_CLAMPMIN( fVolume, 0.0f );
	FMATH_CLAMPMAX( fVolume, 1.0f );
	BinkSetVolume( _hBink, 0, (s32) ( fVolume * 32768 ) ); //Bink volume ranges from 0 to 32768

	//SUCCESS!
	_bMoviePaused = FALSE;
	_bNextFrameReady = TRUE; //have the Work() function decompress the first frame of the video
	_nSkippedFrames = 0;
}



void fmovie2_Pause( BOOL bPaused ) {
	if( !_bModuleInstalled )
		return;

	_bMoviePaused = bPaused;

	if( _hBink ) {
		BinkPause( _hBink, _bMoviePaused );	
	}
}

void fmovie2_Unload( void ) {

	if( !_bModuleInstalled )
		return;

	if( _hBink ) {
		BinkClose( _hBink );
		DEVPRINTF( "[ FMOVIE2 ] Info : Unloading Bink Movie -- Num Skipped Frames = %d\n", _nSkippedFrames);
	}

#if _USE_STREAMING_MEMORY
	FDS_StreamMgr.UnlockCache();
#endif

#if FANG_PLATFORM_WIN
	_ReleaseMovieTexture();
#endif
	_hBink = 0;
	_bMoviePaused = FALSE;
	_bNextFrameReady = FALSE;
	_nSkippedFrames = 0;
}


FMovie2Status_e fmovie2_GetStatus( void ) {
	//This routine will tell the App what the status 
	//of the movie system is...
	if( !_bModuleInstalled )
		return FMOVIE2_STATUS_UNLOADED;

	FMovie2Status_e nRetVal = FMOVIE2_STATUS_PLAYING;
	if( !_hBink )
		nRetVal = FMOVIE2_STATUS_UNLOADED;
	else if( _bMoviePaused ) 
		nRetVal = FMOVIE2_STATUS_PAUSED;

	return nRetVal;
}


BOOL fmovie2_MovieExists( cchar* pszFileName ) {
	BOOL bRetVal = FALSE;
	//search the MovieFilenameTable to see if this movie is in our table...
	_MovieTableEntry_t *pMovieEntry = NULL;
	for( u32 ui=0; ui<_uNumMovieTableEntries; ui++ ) {
		if( !fclib_stricmp( _apMovieTable[ ui ].pszName, pszFileName ) ) {
			//we found a filename match...
			bRetVal = TRUE;
			break;
		}
	}
	return bRetVal;
}



BOOL fmovie2_Draw( BOOL bBlockTillNextFrame ) {
	//this routine should get called by the game loop once a frame when movies are playing.
	// a) block until next frame movie frame is ready for display (unless paused or bBlockTillNextFrame == FALSE)
	// b) blit the current frame to the framebuffer
	// c) check to see if the last frame has been displayed.
	//    if so, terminate and unload the current movie, unless FMOVIE2_PLAYFLAGS_LOOPING is set.

	if( !_bModuleInstalled )
		return TRUE;

	BOOL bUnloadMovie = FALSE;
	if( _hBink ) {

		//if we are here, we are ready to decompress the next frame...
		if( _bNextFrameReady && !_bMoviePaused )
			_nSkippedFrames += BinkDoFrame( _hBink );

		//now transfer the current frame image to the frame buffer
#if FANG_PLATFORM_WIN
		if( !_BltWinFrame() ) {
			fmovie2_Unload();
			return FALSE;
		}
#endif
#if FANG_PLATFORM_XB
		if( !_BltXBoxFrame() ) {
			fmovie2_Unload();
			return FALSE;
		}
#endif

		//check to see if we have played our last frame
		//if so, set the unload flag

		if( _bNextFrameReady && !_bMoviePaused ) {
			if ( !(_uPlayFlags & FMOVIE2_PLAYFLAGS_LOOPING ) && ( _hBink->FrameNum == _hBink->Frames ) ) 
				bUnloadMovie = TRUE;
			else
				BinkNextFrame( _hBink );
		}
		BOOL bWaiting = FALSE;
		while( ( bWaiting = BinkWait( _hBink ) ) && !_bMoviePaused && bBlockTillNextFrame ) { };

		_bNextFrameReady = !bWaiting;
	}

	//last thing to do is check to see if we need to unload the movie
	if( bUnloadMovie )
		fmovie2_Unload();

	return TRUE;
}

BOOL fmovie2_TimeToDraw( void ) {
	if( !_bModuleInstalled || !_hBink )
		return FALSE;

	BOOL bWaiting = BinkWait( _hBink );
	
	if( !_bNextFrameReady )
		_bNextFrameReady = !bWaiting;
	
	return _bNextFrameReady;
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// PRIVATE IMPLEMENTATION FUNCTIONS

void* RADLINK _MovieAlloc ( U32 uNumBytes ) {

#if !_USE_STREAMING_MEMORY
	FASSERT( _nInternalMemoryBase != 0 );
	FASSERT( _nCurrentMemoryHead != 0 );

	//make sure we have enough memory to grant this request
	if( ( _nCurrentMemoryHead + uNumBytes ) > ( _nInternalMemoryBase + _FMOVIE2_INTERNAL_MEMORY_BYTES ) ) {
		//too much memory is being requested... we gotta abort this movie and notify !!!
		DEVPRINTF( "[ FMOVIE2 ] _MovieAlloc ERROR -- Requesting %d bytes, only have %d available\n",
			uNumBytes, _nInternalMemoryBase + _FMOVIE2_INTERNAL_MEMORY_BYTES - _nCurrentMemoryHead );
		return ( void* )-1;
	}

	//if we are here, then we need to grant a chunk of memory and update our head 
	void* pMemory = ( void* ) _nCurrentMemoryHead;
	_nCurrentMemoryHead  += uNumBytes;
	_nNumMemoryAllocations++;
#else 
	// I know this cast down below is really kind of a no-no, but Bink has it's 
	// own definition of what a u32 is, and it doesn't jive with fang's version
	// of a u32.  So, I do this to get around the problem
	void* pMemory = FDS_StreamMgr.AllocFromCache( uNumBytes );
#endif

	DEVPRINTF( "[ FMOVIE2 ] _MovieAlloc -- Address %X, %d bytes\n", pMemory, uNumBytes );
	return pMemory; 
}


void RADLINK _MovieFree ( void* pMemToFree ) {
#if !_USE_STREAMING_MEMORY
	//this is a hack memory tracking system which just tracks the NUMBER of memory allocations
	//made and then freed.  When the total number of allocations reaches zero, then
	//the _nCurrentMemoryHead value is reset back to the _nInternalMemoryBase value.
	FASSERT( _nNumMemoryAllocations > 0 );

	_nNumMemoryAllocations--;

	if(_nNumMemoryAllocations == 0)
        _nCurrentMemoryHead = _nInternalMemoryBase;
#endif

	DEVPRINTF( "[ FMOVIE2 ] _MovieFree -- %X\n", pMemToFree );
}


BOOL _BuildMovieFilenameTable( cchar *pszBasePath, BOOL bScanSubDirs ) {
	//This routine will scan the root path (and possibly subdirs) for bink files TWO TIMES.
	//1 - This first scan will return the number of valid files found.
	//2 - next, we will allocate the appropriate memory for the table, and then
	//3 - scan again, this time filling in the table data as we find the valid files...

	FResFrame_t ResFrame;

	//check to make sure table is not already created
	if ( _apMovieTable || _uNumMovieTableEntries ) {
		//we already have scanned for movie entries... too bad!
		DEVPRINTF( "[ FMOVIE2 ] fmovie2_InitMovieFilenameTable -- Already previously initialized Filename Table!" );
		return FALSE;
	}

	//if we are here, we have not yet scanned for movies
	// grab memory frames...
	ResFrame = fres_GetFrame();

	//make the first scan
    BOOL bSuccess = _SearchDirectories( pszBasePath, bScanSubDirs, NULL, &_uNumMovieTableEntries ); 
	if( !bSuccess ) { // we had a scan error, return FALSE
		return FALSE;
	}

	if( _uNumMovieTableEntries == 0 ) { //no movies found, just return out
		return TRUE;
	}

	//next, allocate the Table memory and zero out
	_apMovieTable = ( _MovieTableEntry_t* ) fres_AllocAndZero( sizeof( _MovieTableEntry_t ) * _uNumMovieTableEntries );
	if( _apMovieTable == NULL ) {
		DEVPRINTF( "[ FMOVIE2 ] fmovie2_InitMovieFilenameTable -- Not enough memory to create Filename Table!" );
		fres_ReleaseFrame( ResFrame );
		return FALSE;
	}

	//now, do a second scan, this time filling in the information in the table as we go
	bSuccess = _SearchDirectories( pszBasePath, bScanSubDirs, _apMovieTable, &_uNumMovieTableEntries );
	if( !bSuccess ) {
		fres_ReleaseFrame ( ResFrame );
		return FALSE;
	}

	return TRUE;
}



BOOL _SearchDirectories ( cchar *pszBasePath, BOOL bScanSubDirs, 
						  _MovieTableEntry_t *apTableHead, u32 *puNumTableEntries ) 
{ 
	//this routine will scan the base directory (and possibly subdirectories)
	//for bink files.  If valid apTableHead and puNumTableEntries variables are
	//passed in, then this routine will also allocate memory and fill out the table
	//entries for tables as the search progresses.

	*puNumTableEntries = 0;
	WIN32_FIND_DATAA FindData;
	HANDLE hFind;
	char szSearchBasePath[ MAX_PATH ];
	
	//first, copy the base path into the search base path local variable
	fclib_strcpy( szSearchBasePath, pszBasePath );
	//next, check to see if it has a trailing backslash (for search purposes)
	u32 uSearchBasePathLength = fclib_strlen( szSearchBasePath );
	if( szSearchBasePath[ uSearchBasePathLength - 1 ] != '\\' )
		fclib_strcat( szSearchBasePath, "\\" );

	//now, append the wildcard character to the search string as well
	fclib_strcat( szSearchBasePath, "*" );

	//now, start the directory search
	hFind = FindFirstFileA( szSearchBasePath, &FindData );
    if( INVALID_HANDLE_VALUE == hFind ) {
		//no files found
		return TRUE;
    }
    else {
        do {
			if( bScanSubDirs && ( FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) ) {
				//we found a directory, make sure it's not the '.' or the ".." directory...
				if( fclib_strcmp( FindData.cFileName, "." ) && fclib_strcmp( FindData.cFileName, ".." ) ) {
					//recursively call this routine and search this directory
					char szSubDirFullPath[ MAX_PATH ];
					u32 uSubDirNumTableEntries = 0;

					//construct the full path for this subdirectory
					fclib_strcpy( szSubDirFullPath, szSearchBasePath );
					char* pszTrailingStar = &szSubDirFullPath[ fclib_strlen( szSubDirFullPath ) - 1 ];
					//now append the subdirectory name on top of the trailing star search wildcard
					fclib_strcpy( pszTrailingStar, FindData.cFileName );

					_MovieTableEntry_t *apSubDirTableHead = NULL;
					if( apTableHead )
						apSubDirTableHead = &apTableHead[ *puNumTableEntries ];
					_SearchDirectories( szSubDirFullPath, bScanSubDirs, apSubDirTableHead, &uSubDirNumTableEntries );
					*puNumTableEntries += uSubDirNumTableEntries;
				}
			}
			if( !( FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) ) {
				//this is a valid filename.  We COULD check the final 4
				//characters in the filename (the extention) for a .BIK
				//ending if it's desired... 
				//Right now, just add the filename to the list and make an 
				//internal rule that only Bink files can be in the directories 
				//we search.
				if( apTableHead ) {
					//memory needs to be allocated to store the filename in...
					u32 uFilenameLengthPlusNull = fclib_strlen( FindData.cFileName ) + 1;
					char* pszFileName = ( char* ) fres_Alloc( uFilenameLengthPlusNull );
					if( !pszFileName ) { //error allocating memory...
						DEVPRINTF( "[ FMOVIE2 ] _SearchDirectories -- Not enough memory to create Filename string!" );
				        FindClose( hFind );
						return FALSE;
					}
					fclib_strcpy ( pszFileName, FindData.cFileName );
					apTableHead[ *puNumTableEntries ].pszName = pszFileName;

					//now, construct the BASE PATH.  Put a null character in that
					//final trailing backslash for the next bit of work
					u32 uBasePathLengthPlusNull = fclib_strlen( szSearchBasePath );
					char* pszBasePath = ( char* ) fres_Alloc( uBasePathLengthPlusNull );
					if( !pszBasePath ) { //error allocating memory...
						DEVPRINTF( "[ FMOVIE2 ] _SearchDirectories -- Not enough memory to create BasePath string!" );
				        FindClose( hFind );
						return FALSE;
					}
					fclib_strncpy ( pszBasePath, szSearchBasePath, uBasePathLengthPlusNull );
					pszBasePath[ uBasePathLengthPlusNull - 1] = 0; //append the trailing null over the '*' char
					apTableHead[ *puNumTableEntries ].pszPath = pszBasePath;
				}
                //lastly, increment the number of table entries...
				(*puNumTableEntries)++;
			}
        } while( FindNextFileA( hFind, &FindData ) );

        // Close the find handle.
        FindClose( hFind );
    }

	return TRUE;
}



#if FANG_PLATFORM_WIN
// PC port: the Xbox build locked the back buffer and copied each Bink frame,
// unscaled, into its centre. On a PC that shows a 640x480 cutscene as a small
// window in a 1080p screen, and a lockable back buffer rules out multisampled
// anti-aliasing. Frames are decoded into a texture instead and drawn as a
// quad scaled to fit the screen with the movie's aspect ratio. All device
// state is captured and restored around the draw, so the engine's render
// state caches stay valid.

static IDirect3DTexture9 *_pMovieTexture;
static u32 _uMovieTextureWidth, _uMovieTextureHeight;

static void _ReleaseMovieTexture( void ) {
	if( _pMovieTexture ) {
		_pMovieTexture->Release();
		_pMovieTexture = NULL;
	}
	_uMovieTextureWidth = _uMovieTextureHeight = 0;
}

BOOL _BltWinFrame( void ) {

	//NOTE: THIS ROUTINE ASSUMES THE DATA MUTEX HAS ALREADY BEEN TAKEN!

	if( !_pMovieTexture || _uMovieTextureWidth != _hBink->Width || _uMovieTextureHeight != _hBink->Height ) {
		_ReleaseMovieTexture();
		if( FAILED( FDX8_pDev->CreateTexture( _hBink->Width, _hBink->Height, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &_pMovieTexture ) ) ) {
			DEVPRINTF( "[ FMOVIE2 ] Error : Could not create a %ux%u movie texture!\n", _hBink->Width, _hBink->Height );
			_pMovieTexture = NULL;
			return FALSE;
		}
		_uMovieTextureWidth = _hBink->Width;
		_uMovieTextureHeight = _hBink->Height;
	}

	D3DLOCKED_RECT LockedRect;
	if( FAILED( _pMovieTexture->LockRect( 0, &LockedRect, NULL, 0 ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Failed Lock of movie texture!\n" );
		return FALSE;
	}
	BinkCopyToBuffer( _hBink,
					  LockedRect.pBits,
					  LockedRect.Pitch,
					  _hBink->Height,
					  0, 0,
					  BINKSURFACE32 | BINKCOPYALL );
	_pMovieTexture->UnlockRect( 0 );

	// Fit the movie to the engine's colour buffer (FDX8_pSurfBack, which may be
	// an offscreen render target), keeping its aspect ratio.
	D3DSURFACE_DESC BackBufferSurfaceDesc;
	if( FAILED( FDX8_pSurfBack->GetDesc( &BackBufferSurfaceDesc ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Could not get DX8 Backbuffer Description!\n");
		return FALSE;
	}

	f32 fScreenW = (f32)BackBufferSurfaceDesc.Width, fScreenH = (f32)BackBufferSurfaceDesc.Height;
	f32 fScale = FMATH_MIN( fScreenW / (f32)_hBink->Width, fScreenH / (f32)_hBink->Height );
	f32 fW = (f32)_hBink->Width * fScale, fH = (f32)_hBink->Height * fScale;
	f32 fX0 = ( ( fScreenW - fW ) * 0.5f ) - 0.5f, fY0 = ( ( fScreenH - fH ) * 0.5f ) - 0.5f;	// -0.5: texel centres on pixel centres
	f32 fX1 = fX0 + fW, fY1 = fY0 + fH;

	struct _MovieVertex_t { f32 x, y, z, rhw, u, v; };
	_MovieVertex_t aVerts[ 4 ] = {
		{ fX0, fY0, 0.0f, 1.0f, 0.0f, 0.0f },
		{ fX1, fY0, 0.0f, 1.0f, 1.0f, 0.0f },
		{ fX0, fY1, 0.0f, 1.0f, 0.0f, 1.0f },
		{ fX1, fY1, 0.0f, 1.0f, 1.0f, 1.0f },
	};

	IDirect3DStateBlock9 *pSavedState = NULL;
	if( FAILED( FDX8_pDev->CreateStateBlock( D3DSBT_ALL, &pSavedState ) ) ) {
		pSavedState = NULL;
	}

	FDX8_pDev->SetVertexShader( (IDirect3DVertexShader9 *)NULL );
	FDX8_pDev->SetPixelShader( (IDirect3DPixelShader9 *)NULL );
	FDX8_pDev->SetFVF( D3DFVF_XYZRHW | D3DFVF_TEX1 );
	FDX8_pDev->SetRenderState( D3DRS_ZENABLE, D3DZB_FALSE );
	FDX8_pDev->SetRenderState( D3DRS_ZWRITEENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_CULLMODE, D3DCULL_NONE );
	FDX8_pDev->SetRenderState( D3DRS_ALPHABLENDENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_ALPHATESTENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_FOGENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_LIGHTING, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_STENCILENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_CLIPPLANEENABLE, 0 );
	FDX8_pDev->SetRenderState( D3DRS_SCISSORTESTENABLE, FALSE );
	FDX8_pDev->SetRenderState( D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA );
	FDX8_pDev->SetTexture( 0, _pMovieTexture );
	FDX8_pDev->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1 );
	FDX8_pDev->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
	FDX8_pDev->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_DISABLE );
	FDX8_pDev->SetTextureStageState( 0, D3DTSS_TEXCOORDINDEX, 0 );
	FDX8_pDev->SetTextureStageState( 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE );
	FDX8_pDev->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
	FDX8_pDev->SetSamplerState( 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR );
	FDX8_pDev->SetSamplerState( 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR );
	FDX8_pDev->SetSamplerState( 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE );
	FDX8_pDev->SetSamplerState( 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP );
	FDX8_pDev->SetSamplerState( 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP );

	D3DVIEWPORT9 oViewport = { 0, 0, BackBufferSurfaceDesc.Width, BackBufferSurfaceDesc.Height, 0.0f, 1.0f };
	FDX8_pDev->SetViewport( &oViewport );

	FDX8_pDev->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, aVerts, sizeof( aVerts[ 0 ] ) );

	if( pSavedState ) {
		pSavedState->Apply();
		pSavedState->Release();
	}

	return TRUE;
}
#endif


#if FANG_PLATFORM_XB
BOOL _BltXBoxFrame( void ) {

	//This routine will lock the XBox Back Buffer and then copy
	//the new frame to the XBox Back Buffer

	//NOTE: THIS ROUTINE ASSUMES THE DATA MUTEX HAS ALREADY BEEN TAKEN!

	D3DSurface *pDX8BackBuffer;
	D3DLOCKED_RECT LockedRect;
	DWORD dwBinkSurfaceType;
	D3DSURFACE_DESC BackBufferSurfaceDesc;

	//Get the backbuffer for determining attributes and flags,
	//as well as Blt'ing on to.
	if( FAILED( FDX8_pDev->GetBackBuffer( 0, D3DBACKBUFFER_TYPE_MONO, &pDX8BackBuffer ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Could not get DX8 Backbuffer!\n");
		return FALSE;
	}
	dwBinkSurfaceType = BinkDX8SurfaceType( pDX8BackBuffer );
	if( FAILED( pDX8BackBuffer->GetDesc( &BackBufferSurfaceDesc ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Could not get DX8 Backbuffer Description!\n");
        pDX8BackBuffer->Release();
		return FALSE;
	}

	//now, figure out the center position of the movie...
	u32 uX = ( BackBufferSurfaceDesc.Width - _hBink->Width ) / 2;
	u32 uY = ( BackBufferSurfaceDesc.Height - _hBink->Height ) / 2;

	if( FAILED ( pDX8BackBuffer->LockRect( &LockedRect, NULL, D3DLOCK_TILED ) ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Failed Lock of Backbuffer!\n");
        pDX8BackBuffer->Release();
		return TRUE;
	}

	BinkCopyToBuffer( _hBink,
					  LockedRect.pBits,
					  LockedRect.Pitch,
					  _hBink->Height,
					  uX,uY,
					  BINKSURFACE32 | BINKCOPYALL );

	if( FAILED( pDX8BackBuffer->UnlockRect() ) ) {
		DEVPRINTF( "[ FMOVIE2 ] Error : Failed Unlock of Backbuffer!\n");
        pDX8BackBuffer->Release();
		return FALSE;
	}

	pDX8BackBuffer->Release(); //decrement our reference count to the back buffer
	return TRUE;
}
#endif