//////////////////////////////////////////////////////////////////////////////////////
// rendererswitch.h - Starts the game's other program, if that one has the renderer to use.
//
// There is one program for each renderer:
//
//   ma_win.exe        vulkan
//   ma_win_dx9.exe    dx9
//
// Either one can be started. The word "vulkan" or "dx9" on the command line says which renderer to use.
// Without it, RENDERER under [VIDEO] in ma_win.ini does. If that isn't there either, it's dx9.
//
// TODO: vulkan, once it draws everything (step 5p in docs/PORT_PLAN.md).
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _RENDERERSWITCH_H_
#define _RENDERERSWITCH_H_ 1

#include "fang.h"

// Returns TRUE if this program has to end, because the other one was started or can't be. Then
// *pnExitCode is the exit code for this one. With bWait, it is the other one's, after that has ended.
// pszCommandLine is without the name of the program.
extern BOOL rendererswitch_StartOther( cchar *pszCommandLine, BOOL bWait, int *pnExitCode );

// Whether an argument on the command line names a renderer
extern BOOL rendererswitch_IsRenderer( cchar *pszArgument );

#endif
