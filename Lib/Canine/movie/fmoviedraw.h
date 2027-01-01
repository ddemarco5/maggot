//////////////////////////////////////////////////////////////////////////////////////
// fmoviedraw.h - Canine movie drawing.
//
// Only for the movie player. This is the part that depends on the renderer.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMOVIEDRAW_H_
#define _FMOVIEDRAW_H_ 1

#include "fang.h"


// Draws a picture over the whole screen, as large as fits without stretching it. pPixels is
// 0xffRRGGBB, or NULL to draw the last one again.
extern BOOL fmoviedraw_Draw( const u32 *pPixels, u32 nWidth, u32 nHeight );
extern void fmoviedraw_Release( void );


#endif
