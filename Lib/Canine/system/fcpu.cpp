//////////////////////////////////////////////////////////////////////////////////////
// fcpu.cpp - Canine CPU detection.
//////////////////////////////////////////////////////////////////////////////////////

#include "fcpu.h"

#include <cstring>
#include <intrin.h>

#pragma warning( push )
#pragma warning( disable : 4530 )	// <chrono> brings in stream code that uses exceptions, which are off
#include <chrono>
#pragma warning( pop )


FCpu_Intel_Info_t FCpu_IntelInfo;


namespace {

struct Registers {
	int eax, ebx, ecx, edx;
};

Registers Cpuid( unsigned nLeaf ) {
	int anRegs[4];
	__cpuid( anRegs, (int)nLeaf );
	return { anRegs[0], anRegs[1], anRegs[2], anRegs[3] };
}

// The CPU's marketing name, such as "AMD Ryzen 9 7950X 16-Core Processor".
struct CpuName {
	char sz[49];	// 3 leaves of 16 characters, and a terminator

	CpuName() : sz{} {
		constexpr unsigned nFirstLeaf = 0x80000002, nLastLeaf = 0x80000004;

		if( (unsigned)Cpuid( 0x80000000 ).eax < nLastLeaf ) {
			strcpy_s( sz, "Unnamed CPU" );
			return;
		}

		for( unsigned nLeaf = nFirstLeaf; nLeaf <= nLastLeaf; nLeaf++ ) {
			const Registers Regs = Cpuid( nLeaf );
			std::memcpy( sz + (nLeaf - nFirstLeaf) * sizeof(Regs), &Regs, sizeof(Regs) );
		}
	}
};

// Counts time stamp ticks against the clock for a few milliseconds.
float MeasureTimeStampRate() {
	using Clock = std::chrono::steady_clock;
	constexpr auto Duration = std::chrono::milliseconds( 5 );

	const Clock::time_point Start = Clock::now();
	const unsigned __int64 nStartTicks = __rdtsc();

	Clock::time_point Now;
	do {
		Now = Clock::now();
	} while( Now - Start < Duration );

	const unsigned __int64 nTicks = __rdtsc() - nStartTicks;

	return (float)( (double)nTicks / std::chrono::duration<double>( Now - Start ).count() );
}

}	// namespace


BOOL fcpu_ModuleStartup( void ) {
	const Registers Features = Cpuid( 1 );
	FCpu_Intel_CPUID1_t &CPUID1 = FCpu_IntelInfo.CPUID.CPUID1;

	CPUID1.bTimeStampCounter = (Features.edx >> 4) & 1;
	CPUID1.bSIMDTechnology = (Features.edx >> 25) & 1;

	// The compiler uses SSE2 for ordinary floating point, so this code would not be
	// running if the operating system didn't allow it.
	FCpu_IntelInfo.bSIMDSupportedByOS = CPUID1.bSIMDTechnology;

	FCpu_IntelInfo.fCyclesPerSecond_RDTSC = CPUID1.bTimeStampCounter ? MeasureTimeStampRate() : 0.0f;

	DEVPRINTF( "CPU: %s, time stamp counter at %.0f MHz.\n",
		CpuName().sz, FCpu_IntelInfo.fCyclesPerSecond_RDTSC * 1.0e-6f );

	return TRUE;
}

void fcpu_ModuleShutdown( void ) {
	FCpu_IntelInfo = {};
}
