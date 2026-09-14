//////////////////////////////////////////////////////////////////////////////////////
// framerate60.h - PC port: helpers for per-frame game logic tuned at 60 Hz.
//
// The Xbox game ran at a governed 60 fps and some logic rolls a chance or
// applies a factor once per frame. On a PC running uncapped, those happen far
// more often per second. These convert a per-frame value tuned at 60 fps into
// the equivalent for the frame just simulated (FLoop_fPreviousLoopSecs), so
// the per-second behaviour matches the Xbox at any frame rate.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _FRAMERATE60_H_
#define _FRAMERATE60_H_ 1

#include <math.h>
#include "fang.h"
#include "floop.h"

// A chance that was rolled once per 60 Hz frame.
FINLINE f32 framerate60_Chance( f32 fChancePerFrameAt60Hz ) {
	if( fChancePerFrameAt60Hz <= 0.0f ) {
		return 0.0f;
	}
	if( fChancePerFrameAt60Hz >= 1.0f ) {
		return 1.0f;
	}
	return 1.0f - (f32)pow( (f64)( 1.0f - fChancePerFrameAt60Hz ), (f64)FLoop_fPreviousLoopSecs * 60.0 );
}

// A factor that was multiplied in once per 60 Hz frame (x *= fFactor).
FINLINE f32 framerate60_Factor( f32 fFactorPerFrameAt60Hz ) {
	return (f32)pow( (f64)fFactorPerFrameAt60Hz, (f64)FLoop_fPreviousLoopSecs * 60.0 );
}

#endif
