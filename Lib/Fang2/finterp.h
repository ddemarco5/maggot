//////////////////////////////////////////////////////////////////////////////////////
// finterp.h - PC port: draws frames between fixed simulation ticks.
//
// With a fixed tick (floop.h) the game simulates at 60 Hz whatever the display
// rate. To draw faster than that without stepping, every world mesh (its xfm and
// bone palette) and every camera is recorded after each tick, and before a
// frame is drawn each is set to its pose between the last two ticks by
// FLoop_fTickAlpha (the image trails the simulation by one tick). The simulated
// pose is written back after drawing, so game logic never sees the blended one.
//
// Anything drawn from positions computed during work (particles, tracers, HUD)
// still moves once per tick. Queues filled during work and cleared by drawing
// must persist between draws - see FLoop_nTickStamp and ftext_SaveTickText().
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _FINTERP_H_
#define _FINTERP_H_ 1

#include "fang.h"

// TRUE when frames are drawn between ticks (fixed tick on and Fang_ConfigDefs.bLoop_InterpolateTicks).
extern BOOL finterp_IsEnabled( void );

// Call after each simulated tick.
extern void finterp_CaptureTick( void );

// Call around drawing a frame.
extern void finterp_ApplyForDraw( f32 fUnitAlpha );
extern void finterp_RestoreAfterDraw( void );

// Drops all records (level loads, loop handler switches).
extern void finterp_Forget( void );

#endif
