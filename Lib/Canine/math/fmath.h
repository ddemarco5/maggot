//////////////////////////////////////////////////////////////////////////////////////
// fmath.h - Canine maths. This is the header to include; it brings in all the others.
//
//	fmath_scalar.h	constants, macros, functions on plain numbers
//	fmath_sse.h		the SSE steps behind the aligned classes (internal)
//	fmath_vec.h		CFVec2, CFVec3, CFVec4 and the aligned CFVec3A, CFVec4A
//	fmath_mtx.h		CFMtx33, CFMtx43, CFMtx44 and the aligned CFMtx43A, CFMtx44A
//	fmath_quat.h	CFQuat and the aligned CFQuatA, CFTQuatA
//	fmath_geo.h		rays, spheres and other shapes
//	fmath_random.h	random numbers, directions and points
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMATH_H_
#define _FMATH_H_ 1

#include "fang.h"

#include "fmath_scalar.h"
#include "fmath_vec.h"
#include "fmath_mtx.h"
#include "fmath_quat.h"
#include "fmath_geo.h"
#include "fmath_random.h"


extern BOOL fmath_ModuleStartup( void );
extern void fmath_ModuleShutdown( void );


#endif
