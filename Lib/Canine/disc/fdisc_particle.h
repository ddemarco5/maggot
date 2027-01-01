//////////////////////////////////////////////////////////////////////////////////////
// fdisc_particle.h - Canine description of a particle effect (.fpr) as it is on the disc.
//
// The file is a single struct. Min and Max are two whole sets of values, for the effect at
// its weakest and its strongest. Everything in between is a mix of the two.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_PARTICLE_H_
#define _FDISC_PARTICLE_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_PARTICLE_VERSION = 8,
	FDISC_PARTICLE_CURVE_TYPES = 6
};

struct FDiscParticleValues {
	float afValue[89];					// The same floats, in the same order, as the engine's struct
};

// How a value changes over the life of a particle.
struct FDiscParticleCurve {
	float fStart;						// Part of the life before the change starts, 0 to 1
	float fEnd;							// And when it has ended
	uint32_t nType;
	float afParameter[25];				// The meaning depends on the type. Most use one or two
};

struct FDiscParticle {
	uint32_t nVersion;
	uint32_t nFlags;
	FDiscParticleValues Min;
	FDiscParticleValues Max;
	char szTexture[16];
	uint32_t nMemoryTexture;			// Only used in memory
	FDiscParticleCurve AlphaCurve;
	FDiscParticleCurve ScaleCurve;
	FDiscParticleCurve ColorCurve;
	uint32_t nLightMotif;
	char szCoronaTexture[16];
	float fCoronaScale;
	uint32_t nMoreFlags;
	char szSound[16];
	float fLightSampleSeconds;
	float afSampledLightScale[3];
	uint32_t anMemoryList[7];			// Only used in memory
};

static_assert( offsetof( FDiscParticle, szTexture ) == 720, "wrong disc layout" );
static_assert( offsetof( FDiscParticle, AlphaCurve ) == 740, "wrong disc layout" );
static_assert( offsetof( FDiscParticle, nLightMotif ) == 1076, "wrong disc layout" );
static_assert( offsetof( FDiscParticle, anMemoryList ) == 1136, "wrong disc layout" );
static_assert( sizeof( FDiscParticle ) == 1164, "wrong disc layout" );


// Returns NULL if the file is too short, is another version, has a name without an end, or
// has a curve of an unknown type.
extern const FDiscParticle *fdisc_ReadParticle( const FDiscView &File );

#endif
