//////////////////////////////////////////////////////////////////////////////////////
// fmovie2.h - Canine movie player.
//
// Plays one movie at a time. The names are Fang2's, so the code that uses them doesn't change.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMOVIE2_H_
#define _FMOVIE2_H_ 1

#include "fang.h"


typedef enum {
	FMOVIE2_NO_ERROR = 0,
	FMOVIE2_ERROR = -1
} FMovie2_Error_e;

typedef enum {
	FMOVIE2_STATUS_UNLOADED,
	FMOVIE2_STATUS_PLAYING,
	FMOVIE2_STATUS_PAUSED
} FMovie2Status_e;

enum {
	FMOVIE2_PLAYFLAGS_NONE						= 0x00,
	FMOVIE2_PLAYFLAGS_LOOPING					= 0x01,
	FMOVIE2_PLAYFLAGS_LOADENTIREMOVIEINTOMEMORY	= 0x02	// Ignored: Windows caches the file
};


extern BOOL fmovie2_ModuleStartup( void );
extern void fmovie2_ModuleShutdown( void );

// What keeps this computer from playing the movies, as a text for the player, or NULL if nothing
// does. They need an FFmpeg that is installed on the computer, because the game doesn't come with it.
// This can be called before fmovie2_ModuleStartup().
extern cchar *fmovie2_GetProblem( void );

// Looks for movies in Fang_ConfigDefs.pszMovie_BasePathName and the folders in it. Without any, or
// without a decoder for them, the game runs without movies, and that is not an error.
extern FMovie2_Error_e fmovie2_Install( void );
extern void fmovie2_Uninstall( void );
extern BOOL fmovie2_IsInstalled( void );

// pszFileName has no folder, and case doesn't matter. If the movie can't be played, the log says
// why and the status stays FMOVIE2_STATUS_UNLOADED. fVolume is from 0 to 1.
extern void fmovie2_Play( cchar *pszFileName, f32 fVolume = 1.0f, cu32 uPlayFlags = FMOVIE2_PLAYFLAGS_NONE );
extern void fmovie2_Pause( BOOL bPause );
extern void fmovie2_Unload( void );
extern FMovie2Status_e fmovie2_GetStatus( void );
extern BOOL fmovie2_MovieExists( cchar *pszFileName );

// Draws the current frame. Call it each time around the game loop while a movie plays. After the
// last frame it unloads the movie, unless the movie loops.
// With bBlockTillNextFrame it waits until the next frame is due. Without, it returns right away, and
// fmovie2_TimeToDraw() says when to call it again.
// FALSE if the frame couldn't be drawn. The movie is unloaded then.
extern BOOL fmovie2_Draw( BOOL bBlockTillNextFrame = TRUE );
extern BOOL fmovie2_TimeToDraw( void );


#endif
