//////////////////////////////////////////////////////////////////////////////////////
// fparticleload.cpp - Canine loading of particle effects: from the file to the engine's struct.
//
// TODO: Port the rest of Lib/Fang2/fparticle.cpp to Canine, which is the particle system
// itself. Its _ResLoadCreate calls this file, and then loads the texture, looks up the
// sound and adds the effect to the list.
//////////////////////////////////////////////////////////////////////////////////////

#include "fparticleload.h"

#include <cstddef>
#include <cstring>

#include "fdisc_particle.h"
#include "fres.h"


// Checks fdisc_particle.h.
#define SAME( Type, Field, DiscType, DiscField )	\
	static_assert( offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_particle.h is wrong" )
#define SAME_SIZE( Type, DiscType )	\
	static_assert( sizeof(Type) == sizeof(DiscType), "fdisc_particle.h is wrong" )

static_assert( FPARTICLE_FILE_VERSION == FDISC_PARTICLE_VERSION, "fdisc_particle.h is wrong" );
static_assert( FPARTICLE_ANIM_FUNC_TYPE_COUNT == FDISC_PARTICLE_CURVE_TYPES, "fdisc_particle.h is wrong" );

SAME_SIZE( FParticleKeyFrame_t, FDiscParticleValues );

SAME( FParticleAnimFunc_t, fInUnitPercent, FDiscParticleCurve, fStart );
SAME( FParticleAnimFunc_t, fOutUnitPercent, FDiscParticleCurve, fEnd );
SAME( FParticleAnimFunc_t, nFuncType, FDiscParticleCurve, nType );
SAME( FParticleAnimFunc_t, Lookup, FDiscParticleCurve, afParameter );
SAME_SIZE( FParticleAnimFunc_t, FDiscParticleCurve );


namespace {

template< class T, class TDisc >
void Copy( T &To, const TDisc &From ) {
	static_assert( sizeof(To) == sizeof(From), "not the same data" );
	std::memcpy( (void *)&To, &From, sizeof(To) );
}

}


FParticleDef_t *fparticleload_Build( const FDiscView &File, cchar *pszResName ) {
	const FDiscParticle *pDisc = fdisc_ReadParticle( File );
	if( !pDisc ) {
		DEVPRINTF( "fparticleload_Build(): '%s' is damaged, or not version %u.\n", pszResName, (u32)FDISC_PARTICLE_VERSION );
		return NULL;
	}

	FParticleDef_t *pDef = (FParticleDef_t *)fres_AlignedAllocAndZero( sizeof( FParticleDef_t ), alignof( FParticleDef_t ) );
	if( !pDef ) {
		DEVPRINTF( "fparticleload_Build(): Not enough memory for '%s'.\n", pszResName );
		return NULL;
	}

	Copy( pDef->nVersion, pDisc->nVersion );
	Copy( pDef->nFlags, pDisc->nFlags );
	Copy( pDef->Min, pDisc->Min );
	Copy( pDef->Max, pDisc->Max );
	Copy( pDef->szTextureName, pDisc->szTexture );
	Copy( pDef->AnimAlphaInfo, pDisc->AlphaCurve );
	Copy( pDef->AnimScaleInfo, pDisc->ScaleCurve );
	Copy( pDef->AnimColorInfo, pDisc->ColorCurve );
	Copy( pDef->nLightMotifIndex, pDisc->nLightMotif );
	Copy( pDef->szCoronaTextureName, pDisc->szCoronaTexture );
	Copy( pDef->fCoronaScale, pDisc->fCoronaScale );
	Copy( pDef->nFlags2, pDisc->nMoreFlags );
	Copy( pDef->szSoundFxName, pDisc->szSound );
	Copy( pDef->fSecsBetweenLightSamples, pDisc->fLightSampleSeconds );
	Copy( pDef->SampledLightScale, pDisc->afSampledLightScale );

	return pDef;
}
