//////////////////////////////////////////////////////////////////////////////////////
// fdisc_particle.cpp - Canine description of a particle effect (.fpr) as it is on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_particle.h"

#include <cstring>
#include <initializer_list>


const FDiscParticle *fdisc_ReadParticle( const FDiscView &File ) {
	const auto *pParticle = File.Get<FDiscParticle>( 0 );
	if( !pParticle || pParticle->nVersion != FDISC_PARTICLE_VERSION ) {
		return nullptr;
	}

	for( const auto *pszName : { &pParticle->szTexture, &pParticle->szCoronaTexture, &pParticle->szSound } ) {
		if( !std::memchr( *pszName, 0, sizeof( *pszName ) ) ) {
			return nullptr;
		}
	}

	for( const auto *pCurve : { &pParticle->AlphaCurve, &pParticle->ScaleCurve, &pParticle->ColorCurve } ) {
		if( pCurve->nType >= FDISC_PARTICLE_CURVE_TYPES ) {
			return nullptr;
		}
	}

	return pParticle;
}
