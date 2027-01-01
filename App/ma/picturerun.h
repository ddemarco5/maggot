//////////////////////////////////////////////////////////////////////////////////////
// picturerun.h - PC port: plays a level the same way each time, and saves pictures of it.
//
// Two renderers, or two versions of one, can then be compared with port/picdiff. It is
// started from the command line, in any order:
//
//   ma_win.exe pictures world=wedmmines01 folder=C:\pictures\a
//
//   world=NAME            the level's world file, without the ending
//   folder=PATH           where the pictures go. It is made if it isn't there, but not the ones above it
//   frames=N,N,...        which frames to save, counted from the level's start. There are 60 for
//                         each second. 60,300,600 if not given
//   camera=X,Y,Z,YAW,PITCH  keeps the camera there, with the angles in degrees. Without it, the
//                         camera is wherever the game has it
//   dx9 or vulkan         which renderer to use. Without it, the one in ma_win.ini (see rendererswitch.h)
//
// The time step, the random numbers and the input are always the same: 1/60 second, a fixed
// seed, and nobody touching the controls. Sound is off. The rest, such as the size of the
// picture, comes from ma_win.ini. The game quits after the last picture. Its exit code is 0 if all
// pictures are saved, and 1 if not.
//
// pictures.txt in the folder has the camera's place for each picture, in a form that can be given
// as camera= again.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _PICTURERUN_H_
#define _PICTURERUN_H_ 1

#include "fang.h"

// Returns FALSE if this is a picture run, but something is wrong with it. The problem is then in
// *ppszProblem.
extern BOOL picturerun_ReadCommandLine( s32 nArgs, char **apszArgs, cchar **ppszProblem );

extern BOOL picturerun_IsActive( void );
extern BOOL picturerun_IsDone( void );		// All pictures are saved
extern cchar *picturerun_GetWorldName( void );

// Starts the random numbers over. The game did things in between that depend on the clock.
extern void picturerun_ResetRandom( void );

// The game's loop calls these around each frame. The last one returns FALSE when all pictures are
// saved, or can't be.
extern void picturerun_BeginFrame( void );
extern BOOL picturerun_EndFrame( void );

// Call right before the cameras are updated.
extern void picturerun_HoldCamera( void );

#endif
