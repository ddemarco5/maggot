//////////////////////////////////////////////////////////////////////////////////////
// fdx8movie2_none.cpp - Movie system that plays nothing.
//
// PC port: stands in for fdx8movie2.cpp in 64-bit builds, because Bink only exists
// as 32-bit. It behaves like the real one does when it finds no movies, which the
// game already copes with. Goes when Canine plays movies with FFmpeg.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "fmovie2.h"


BOOL fmovie2_ModuleStartup( void ) {
	return TRUE;
}

void fmovie2_ModuleShutdown( void ) {
}

FMovie2_Error_e fmovie2_Install( void ) {
	DEVPRINTF( "[ FMOVIE2 ] INFO: This build has no movie support.\n" );
	return FMOVIE2_NO_ERROR;
}

void fmovie2_Uninstall( void ) {
}

BOOL fmovie2_IsInstalled( void ) {
	return FALSE;
}

void fmovie2_Play( cchar *pszFileName, f32 fVolume, cu32 uPlayFlags ) {
}

void fmovie2_Pause( BOOL bPause ) {
}

void fmovie2_Unload( void ) {
}

FMovie2Status_e fmovie2_GetStatus( void ) {
	return FMOVIE2_STATUS_UNLOADED;
}

BOOL fmovie2_MovieExists( cchar *pszFileName ) {
	return FALSE;
}

BOOL fmovie2_Draw( BOOL bBlockTillNextFrame ) {
	return TRUE;
}

BOOL fmovie2_TimeToDraw( void ) {
	return FALSE;
}
