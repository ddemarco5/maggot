//////////////////////////////////////////////////////////////////////////////////////
// fanimload.cpp - Canine loading of animations: from the file to the structs of the engine.
//
// TODO: Port the rest of Lib/Fang2/fanim.cpp, dx/fdx8anim.cpp and fcamanim.cpp to Canine,
// which play the animations and combine them. Their _ResLoadCreate functions call this
// file, and have nothing else left to do but name the animation.
//////////////////////////////////////////////////////////////////////////////////////

#include "fanimload.h"

#include <cstddef>
#include <cstring>

#include "fdata.h"
#include "fdisc_anim.h"
#include "fheap.h"
#include "fres.h"


// Checks fdisc_anim.h. The keys are the same in memory as in the file. The structs with
// pointers are only the same when those have 4 bytes.
#define SAME_IN_32_BIT( Type, Field, DiscType, DiscField )	\
	static_assert( sizeof(void *) != 4 || offsetof( Type, Field ) == offsetof( DiscType, DiscField ), "fdisc_anim.h is wrong" )
#define SAME_SIZE_IN_32_BIT( Type, DiscType )	\
	static_assert( sizeof(void *) != 4 || sizeof(Type) == sizeof(DiscType), "fdisc_anim.h is wrong" )

static_assert( FDATA_MAX_BONE_COUNT == FDISC_ANIM_MAX_BONES, "fdisc_anim.h is wrong" );
static_assert( (int)FANIM_BONEFLAGS_COMP_TRANSLATION == FDISC_ANIM_SMALL_POSITIONS, "fdisc_anim.h is wrong" );
static_assert( (int)FANIM_BONEFLAGS_COMP_ORIENTATION == FDISC_ANIM_SMALL_ROTATIONS, "fdisc_anim.h is wrong" );
static_assert( (int)FANIM_BONEFLAGS_8BIT_SECS == FDISC_ANIM_8_BIT_TIMES, "fdisc_anim.h is wrong" );
static_assert( (int)FANIM_BONEFLAGS_16BIT_SECS == FDISC_ANIM_16_BIT_TIMES, "fdisc_anim.h is wrong" );
static_assert( (int)FANIM_BONEFLAGS_8BIT_FRAMECOUNT == FDISC_ANIM_FEW_KEYS, "fdisc_anim.h is wrong" );

SAME_IN_32_BIT( FAnim_t, nFlags, FDiscAnimHeader, nFlags );
SAME_IN_32_BIT( FAnim_t, nBoneCount, FDiscAnimHeader, nBones );
SAME_IN_32_BIT( FAnim_t, fTotalSeconds, FDiscAnimHeader, fSeconds );
SAME_IN_32_BIT( FAnim_t, fOOTotalSeconds, FDiscAnimHeader, fOneOverSeconds );
SAME_IN_32_BIT( FAnim_t, pBoneArray, FDiscAnimHeader, nBonesOffset );
SAME_SIZE_IN_32_BIT( FAnim_t, FDiscAnimHeader );

SAME_IN_32_BIT( FAnimBone_t, nSKeyCount, FDiscAnimBone, anKeys[FDISC_ANIM_SCALE] );
SAME_IN_32_BIT( FAnimBone_t, nTKeyCount, FDiscAnimBone, anKeys[FDISC_ANIM_POSITION] );
SAME_IN_32_BIT( FAnimBone_t, nOKeyCount, FDiscAnimBone, anKeys[FDISC_ANIM_ROTATION] );
SAME_IN_32_BIT( FAnimBone_t, paSKeyUnitTime, FDiscAnimBone, anTimesOffset[FDISC_ANIM_SCALE] );
SAME_IN_32_BIT( FAnimBone_t, paTKeyUnitTime, FDiscAnimBone, anTimesOffset[FDISC_ANIM_POSITION] );
SAME_IN_32_BIT( FAnimBone_t, paOKeyUnitTime, FDiscAnimBone, anTimesOffset[FDISC_ANIM_ROTATION] );
SAME_IN_32_BIT( FAnimBone_t, paSKeyData, FDiscAnimBone, anValuesOffset[FDISC_ANIM_SCALE] );
SAME_IN_32_BIT( FAnimBone_t, paTKeyData, FDiscAnimBone, anValuesOffset[FDISC_ANIM_POSITION] );
SAME_IN_32_BIT( FAnimBone_t, paOKeyData, FDiscAnimBone, anValuesOffset[FDISC_ANIM_ROTATION] );
SAME_SIZE_IN_32_BIT( FAnimBone_t, FDiscAnimBone );

static_assert( sizeof( FAnimSKey_t ) == 4, "fdisc_anim.h is wrong" );
static_assert( sizeof( FAnimTKey_t ) == 12 && sizeof( FAnimCTKey_t ) == 6, "fdisc_anim.h is wrong" );
static_assert( sizeof( FAnimOKey_t ) == 16 && sizeof( FAnimCOKey_t ) == 8, "fdisc_anim.h is wrong" );
static_assert( alignof( FAnimOKey_t ) <= FDISC_ANIM_QUAT_ALIGNMENT, "fdisc_anim.h is wrong" );

SAME_IN_32_BIT( FCamAnim_t, fTotalSeconds, FDiscCamAnim, fSeconds );
SAME_IN_32_BIT( FCamAnim_t, fOOTotalSeconds, FDiscCamAnim, fOneOverSeconds );
SAME_IN_32_BIT( FCamAnim_t, nFlags, FDiscCamAnim, nFlags );
SAME_IN_32_BIT( FCamAnim_t, nFKeyCount, FDiscCamAnim, anKeys[FDISC_CAM_ANIM_VIEW_ANGLE] );
SAME_IN_32_BIT( FCamAnim_t, nTKeyCount, FDiscCamAnim, anKeys[FDISC_CAM_ANIM_POSITION] );
SAME_IN_32_BIT( FCamAnim_t, nOKeyCount, FDiscCamAnim, anKeys[FDISC_CAM_ANIM_ROTATION] );
SAME_IN_32_BIT( FCamAnim_t, nTotalKeyTimes, FDiscCamAnim, nTimes );
SAME_IN_32_BIT( FCamAnim_t, paKeyTimes, FDiscCamAnim, nTimesOffset );
SAME_IN_32_BIT( FCamAnim_t, paFKeyTimeIdx, FDiscCamAnim, anTimeIndicesOffset[FDISC_CAM_ANIM_VIEW_ANGLE] );
SAME_IN_32_BIT( FCamAnim_t, paTKeyTimeIdx, FDiscCamAnim, anTimeIndicesOffset[FDISC_CAM_ANIM_POSITION] );
SAME_IN_32_BIT( FCamAnim_t, paOKeyTimeIdx, FDiscCamAnim, anTimeIndicesOffset[FDISC_CAM_ANIM_ROTATION] );
SAME_IN_32_BIT( FCamAnim_t, paFKeyData, FDiscCamAnim, anValuesOffset[FDISC_CAM_ANIM_VIEW_ANGLE] );
SAME_IN_32_BIT( FCamAnim_t, paTKeyData, FDiscCamAnim, anValuesOffset[FDISC_CAM_ANIM_POSITION] );
SAME_IN_32_BIT( FCamAnim_t, paOKeyData, FDiscCamAnim, anValuesOffset[FDISC_CAM_ANIM_ROTATION] );
SAME_SIZE_IN_32_BIT( FCamAnim_t, FDiscCamAnim );

static_assert( sizeof( FCamAnimKeyTime_t ) == 4 && sizeof( FCamAnimKeyTimeIdx_t ) == 2, "fdisc_anim.h is wrong" );
static_assert( sizeof( FCamAnimFKey_t ) == 4 && sizeof( FCamAnimTKey_t ) == 12 && sizeof( FCamAnimOKey_t ) == 16, "fdisc_anim.h is wrong" );
static_assert( alignof( FCamAnimOKey_t ) <= FDISC_ANIM_QUAT_ALIGNMENT, "fdisc_anim.h is wrong" );


namespace {

// One block of resource memory, with room for the engine's structs at the start. After that
// comes a copy of the file from nDataOffset on, which has all the lists. They stay aligned
// as they are in the file.
class Block {
public:
	Block( const FDiscView &File, u32 nStructBytes, u32 nDataOffset ) : m_nDataOffset( nDataOffset ) {
		const u32 nDataBytes = (u32)File.GetBytes() - nDataOffset;
		const u32 nDataStart = FMATH_BYTE_ALIGN_UP( nStructBytes, FDISC_ANIM_QUAT_ALIGNMENT ) + nDataOffset % FDISC_ANIM_QUAT_ALIGNMENT;

		m_pMemory = (u8 *)fres_AlignedAlloc( nDataStart + nDataBytes, FDISC_ANIM_QUAT_ALIGNMENT );
		if( m_pMemory ) {
			m_pData = m_pMemory + nDataStart;
			std::memset( m_pMemory, 0, nDataStart );
			std::memcpy( m_pData, File.GetArray<u8>( nDataOffset, nDataBytes ), nDataBytes );
		}
	}

	// NULL if there wasn't enough memory.
	void *GetStructs() const { return m_pMemory; }

	// What's at nOffset in the file.
	template< class T >
	T *At( u32 nOffset ) const { return (T *)( m_pData + ( nOffset - m_nDataOffset ) ); }

private:
	u8 *m_pMemory;
	u8 *m_pData = nullptr;
	u32 m_nDataOffset;
};

}


FAnim_t *fanimload_Build( const FDiscView &File, cchar *pszResName ) {
	FDiscAnim Disc;
	if( !fdisc_ReadAnim( File, Disc ) ) {
		DEVPRINTF( "fanimload_Build(): '%s' is damaged.\n", pszResName );
		return NULL;
	}

	const FDiscAnimHeader &Header = *Disc.pHeader;
	const u32 nBonesStart = FMATH_BYTE_ALIGN_UP( (u32)sizeof( FAnim_t ), (u32)alignof( FAnimBone_t ) );
	const Block Memory( File, nBonesStart + Header.nBones * (u32)sizeof( FAnimBone_t ), Disc.nDataOffset );

	FAnim_t *pAnim = (FAnim_t *)Memory.GetStructs();
	if( !pAnim ) {
		DEVPRINTF( "fanimload_Build(): Not enough memory for '%s'.\n", pszResName );
		return NULL;
	}

	std::memcpy( pAnim->szName, Header.szName, sizeof( pAnim->szName ) - 1 );
	pAnim->nFlags = Header.nFlags;
	pAnim->nBoneCount = Header.nBones;
	pAnim->fTotalSeconds = Header.fSeconds;
	pAnim->fOOTotalSeconds = Header.fOneOverSeconds;
	pAnim->pBoneArray = (FAnimBone_t *)( (u8 *)pAnim + nBonesStart );

	for( u32 i = 0; i < Header.nBones; i++ ) {
		const FDiscAnimBone &From = Disc.pBones[i];
		FAnimBone_t &To = pAnim->pBoneArray[i];

		To.pszName = Memory.At<char>( From.nNameOffset );
		To.nSKeyCount = From.anKeys[FDISC_ANIM_SCALE];
		To.nTKeyCount = From.anKeys[FDISC_ANIM_POSITION];
		To.nOKeyCount = From.anKeys[FDISC_ANIM_ROTATION];
		To.paSKeyUnitTime = Memory.At<void>( From.anTimesOffset[FDISC_ANIM_SCALE] );
		To.paTKeyUnitTime = Memory.At<void>( From.anTimesOffset[FDISC_ANIM_POSITION] );
		To.paOKeyUnitTime = Memory.At<void>( From.anTimesOffset[FDISC_ANIM_ROTATION] );
		To.paSKeyData = Memory.At<void>( From.anValuesOffset[FDISC_ANIM_SCALE] );
		To.paTKeyData = Memory.At<void>( From.anValuesOffset[FDISC_ANIM_POSITION] );
		To.paOKeyData = Memory.At<void>( From.anValuesOffset[FDISC_ANIM_ROTATION] );
	}

	return pAnim;
}


FCamAnim_t *fanimload_BuildCam( const FDiscView &File, cchar *pszResName ) {
	const FDiscCamAnim *pDisc = fdisc_ReadCamAnim( File );
	if( !pDisc ) {
		DEVPRINTF( "fanimload_BuildCam(): '%s' is damaged.\n", pszResName );
		return NULL;
	}

	const Block Memory( File, sizeof( FCamAnim_t ), sizeof( FDiscCamAnim ) );
	FCamAnim_t *pAnim = (FCamAnim_t *)Memory.GetStructs();
	if( !pAnim ) {
		DEVPRINTF( "fanimload_BuildCam(): Not enough memory for '%s'.\n", pszResName );
		return NULL;
	}

	static_assert( sizeof( pAnim->szName ) == sizeof( pDisc->szName ), "fdisc_anim.h is wrong" );
	std::memcpy( pAnim->szName, pDisc->szName, sizeof( pAnim->szName ) );
	pAnim->fTotalSeconds = pDisc->fSeconds;
	pAnim->fOOTotalSeconds = pDisc->fOneOverSeconds;
	pAnim->nFlags = pDisc->nFlags;
	pAnim->nFKeyCount = pDisc->anKeys[FDISC_CAM_ANIM_VIEW_ANGLE];
	pAnim->nTKeyCount = pDisc->anKeys[FDISC_CAM_ANIM_POSITION];
	pAnim->nOKeyCount = pDisc->anKeys[FDISC_CAM_ANIM_ROTATION];
	pAnim->nTotalKeyTimes = pDisc->nTimes;
	pAnim->paKeyTimes = Memory.At<FCamAnimKeyTime_t>( pDisc->nTimesOffset );
	pAnim->paFKeyTimeIdx = Memory.At<FCamAnimKeyTimeIdx_t>( pDisc->anTimeIndicesOffset[FDISC_CAM_ANIM_VIEW_ANGLE] );
	pAnim->paTKeyTimeIdx = Memory.At<FCamAnimKeyTimeIdx_t>( pDisc->anTimeIndicesOffset[FDISC_CAM_ANIM_POSITION] );
	pAnim->paOKeyTimeIdx = Memory.At<FCamAnimKeyTimeIdx_t>( pDisc->anTimeIndicesOffset[FDISC_CAM_ANIM_ROTATION] );
	pAnim->paFKeyData = Memory.At<FCamAnimFKey_t>( pDisc->anValuesOffset[FDISC_CAM_ANIM_VIEW_ANGLE] );
	pAnim->paTKeyData = Memory.At<FCamAnimTKey_t>( pDisc->anValuesOffset[FDISC_CAM_ANIM_POSITION] );
	pAnim->paOKeyData = Memory.At<FCamAnimOKey_t>( pDisc->anValuesOffset[FDISC_CAM_ANIM_ROTATION] );

	return pAnim;
}
