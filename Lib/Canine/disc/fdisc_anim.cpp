//////////////////////////////////////////////////////////////////////////////////////
// fdisc_anim.cpp - Canine description of animations (.mtx, .cam) as they are on the disc.
//////////////////////////////////////////////////////////////////////////////////////

#include "fdisc_anim.h"

#include <algorithm>
#include <cstring>
#include <span>


namespace {

// The engine finds a moment in an animation by adding or subtracting fSeconds until it
// fits, which would take forever if that is almost 0. The shortest one of the game has 1/30.
constexpr float MIN_SECONDS = 0.001f;

// A type for the values of a key.
template< class T, size_t nCount >
struct Values {
	T an[nCount];
};

class AnimReader {
public:
	AnimReader( const FDiscView &File, FDiscAnim &Anim ) : m_File( File ), m_Anim( Anim ) {}

	bool Read() {
		const auto *pHeader = m_File.Get<FDiscAnimHeader>( 0 );
		if( !pHeader || !( pHeader->fSeconds >= MIN_SECONDS ) || pHeader->nBones == 0 || pHeader->nBones > FDISC_ANIM_MAX_BONES ) {
			return false;
		}

		const auto *pBones = m_File.GetArray<FDiscAnimBone>( pHeader->nBonesOffset, pHeader->nBones );
		if( !pBones || pHeader->nBonesOffset < sizeof( FDiscAnimHeader ) ) {
			return false;
		}

		m_Anim = { pHeader, pBones, pHeader->nBonesOffset + pHeader->nBones * (uint32_t)sizeof( FDiscAnimBone ) };
		return std::ranges::all_of( std::span( pBones, pHeader->nBones ), [&]( const FDiscAnimBone &Bone ) { return CheckBone( Bone ); } );
	}

private:
	const FDiscView &m_File;
	FDiscAnim &m_Anim;

	bool HasFlag( uint32_t nFlag ) const {
		return ( m_Anim.pHeader->nFlags & nFlag ) != 0;
	}

	template< class T >
	bool IsThere( uint32_t nOffset, uint32_t nCount ) const {
		return nOffset >= m_Anim.nDataOffset && m_File.GetArray<T>( nOffset, nCount );
	}

	bool IsNameThere( uint32_t nOffset ) const {
		return IsThere<char>( nOffset, 1 ) && std::memchr( m_File.Get<char>( nOffset ), 0, m_File.GetBytes() - nOffset );
	}

	bool AreTimesThere( uint32_t nOffset, uint32_t nCount ) const {
		if( HasFlag( FDISC_ANIM_8_BIT_TIMES ) ) {
			return IsThere<uint8_t>( nOffset, nCount );
		}
		return HasFlag( FDISC_ANIM_16_BIT_TIMES ) ? IsThere<uint16_t>( nOffset, nCount ) : IsThere<float>( nOffset, nCount );
	}

	bool AreValuesThere( uint32_t nKind, uint32_t nOffset, uint32_t nCount ) const {
		switch( nKind ) {
			case FDISC_ANIM_SCALE:
				return IsThere<float>( nOffset, nCount );

			case FDISC_ANIM_POSITION:
				return HasFlag( FDISC_ANIM_SMALL_POSITIONS ) ? IsThere<Values<int16_t, 3>>( nOffset, nCount )
															 : IsThere<Values<float, 3>>( nOffset, nCount );

			default:
				return HasFlag( FDISC_ANIM_SMALL_ROTATIONS ) ? IsThere<Values<int16_t, 4>>( nOffset, nCount )
															 : IsThere<Values<float, 4>>( nOffset, nCount ) && nOffset % FDISC_ANIM_QUAT_ALIGNMENT == 0;
		}
	}

	bool CheckBone( const FDiscAnimBone &Bone ) const {
		if( !IsNameThere( Bone.nNameOffset ) ) {
			return false;
		}

		for( uint32_t i = 0; i < FDISC_ANIM_KINDS; i++ ) {
			const uint32_t nKeys = Bone.anKeys[i];
			if( nKeys < 2 || ( nKeys > 255 && HasFlag( FDISC_ANIM_FEW_KEYS ) ) ||
				!AreTimesThere( Bone.anTimesOffset[i], nKeys ) || !AreValuesThere( i, Bone.anValuesOffset[i], nKeys ) ) {
				return false;
			}
		}

		return true;
	}
};

}


bool fdisc_ReadAnim( const FDiscView &File, FDiscAnim &Anim ) {
	Anim = {};
	return AnimReader( File, Anim ).Read();
}


const FDiscCamAnim *fdisc_ReadCamAnim( const FDiscView &File ) {
	const auto *pAnim = File.Get<FDiscCamAnim>( 0 );
	if( !pAnim || !std::memchr( pAnim->szName, 0, sizeof( pAnim->szName ) ) || pAnim->nTimesOffset < sizeof( FDiscCamAnim ) ) {
		return nullptr;
	}

	const auto *pTimes = File.GetArray<float>( pAnim->nTimesOffset, pAnim->nTimes );
	if( !pTimes ) {
		return nullptr;
	}

	for( uint32_t i = 0; i < FDISC_CAM_ANIM_KINDS; i++ ) {
		const uint32_t nKeys = pAnim->anKeys[i];
		const auto *pIndices = File.GetArray<uint16_t>( pAnim->anTimeIndicesOffset[i], nKeys );
		if( nKeys < 2 || !pIndices || pAnim->anTimeIndicesOffset[i] < sizeof( FDiscCamAnim ) ||
			!std::ranges::all_of( std::span( pIndices, nKeys ), [&]( uint16_t n ) { return n < pAnim->nTimes; } ) ) {
			return nullptr;
		}

		// The engine blends with the next key for as long as the animation isn't over, so the
		// last one can't be earlier than that.
		if( !( pTimes[ pIndices[nKeys - 1] ] >= pAnim->fSeconds ) ) {
			return nullptr;
		}
	}

	const uint32_t *pnValues = pAnim->anValuesOffset;
	const bool bValuesThere =
		std::ranges::all_of( pAnim->anValuesOffset, []( uint32_t nOffset ) { return nOffset >= sizeof( FDiscCamAnim ); } ) &&
		File.GetArray<float>( pnValues[FDISC_CAM_ANIM_VIEW_ANGLE], pAnim->anKeys[FDISC_CAM_ANIM_VIEW_ANGLE] ) &&
		File.GetArray<Values<float, 3>>( pnValues[FDISC_CAM_ANIM_POSITION], pAnim->anKeys[FDISC_CAM_ANIM_POSITION] ) &&
		File.GetArray<Values<float, 4>>( pnValues[FDISC_CAM_ANIM_ROTATION], pAnim->anKeys[FDISC_CAM_ANIM_ROTATION] ) &&
		pnValues[FDISC_CAM_ANIM_ROTATION] % FDISC_ANIM_QUAT_ALIGNMENT == 0;

	return bValuesThere ? pAnim : nullptr;
}
