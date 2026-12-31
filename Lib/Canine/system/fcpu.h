//////////////////////////////////////////////////////////////////////////////////////
// fcpu.h - Canine CPU detection.
//
// The names are Fang2's, so the code that uses them doesn't change. Only the fields
// that something reads are here.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FCPU_H_
#define _FCPU_H_ 1

#include "fang.h"


typedef struct {
	BOOL bTimeStampCounter;			// The CPU has the RDTSC instruction
	BOOL bSIMDTechnology;			// The CPU has SSE
} FCpu_Intel_CPUID1_t;

typedef struct {
	FCpu_Intel_CPUID1_t CPUID1;
} FCpu_Intel_CPUID_t;

typedef struct {
	FCpu_Intel_CPUID_t CPUID;
	BOOL bSIMDSupportedByOS;		// SSE can be used under this operating system
	float fCyclesPerSecond_RDTSC;	// Rate of the time stamp counter in Hz, or 0 without one
} FCpu_Intel_Info_t;


extern FCpu_Intel_Info_t FCpu_IntelInfo;	// Any x86 CPU, not only Intel's


extern BOOL fcpu_ModuleStartup( void );
extern void fcpu_ModuleShutdown( void );


#endif
