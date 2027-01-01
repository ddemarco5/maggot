//////////////////////////////////////////////////////////////////////////////////////
// fvk.h - What the files of Canine's Vulkan renderer share. Only they include this.
//
// The renderer defines the functions that the engine and the game call: those of fvid.h,
// fviewport.h, ftex.h, fdraw.h and so on, and of frenderback.h.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_H_
#define _FVK_H_ 1

#include "fang.h"


// For a function that should change the picture and doesn't do it yet. Its name is logged the
// first time it is called, so the log of a level shows what the level is missing.
// TODO: Goes when nothing uses it any more (step 5p in docs/PORT_PLAN.md).
#define FVK_NOT_DRAWN_YET()						\
	do {										\
		static bool _bLogged;					\
		if( !_bLogged ) {						\
			_bLogged = true;					\
			fvk_LogNotDrawn( __FUNCTION__ );	\
		}										\
	} while( 0 )

extern void fvk_LogNotDrawn( cchar *pszFunction );


// The window was made, and FVid_Mode is set. Or it is about to go, and the resources that
// were made since then are already released.
extern BOOL fviewport_vk_WindowCreated( void );
extern void fviewport_vk_WindowDestroyed( void );
extern BOOL ftex_vk_WindowCreated( void );
extern void ftex_vk_WindowDestroyed( void );

// Tells fdraw.cpp what the graphics card can do. It ignores any state that isn't in there.
extern void fdraw_vk_WindowCreated( void );

// Makes the textures that come with the engine.
extern BOOL fsh_vk_WindowCreated( void );

// Registers the loader for meshes.
extern BOOL fmesh_vk_ModuleStartup( void );
extern void fmesh_vk_WindowCreated( void );

#endif
