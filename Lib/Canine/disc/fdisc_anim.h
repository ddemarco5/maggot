//////////////////////////////////////////////////////////////////////////////////////
// fdisc_anim.h - Canine description of animations as they are on the disc: of a mesh's
// bones (.mtx), and of the camera (.cam).
//
// Both are made of keys. A key says how something is at one moment, and the engine blends
// between two of them. A bone has separate keys for its scale, position and rotation, and
// each kind has a list of times and a list of values. The camera shares one list of times
// between its three kinds of keys, which each have a list of indices into it.
//
// Offsets are from the start of the file. The structs come first, and then all lists.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FDISC_ANIM_H_
#define _FDISC_ANIM_H_ 1

#include "fdisc_view.h"


enum {
	FDISC_ANIM_MAX_BONES = 127,
	FDISC_ANIM_QUAT_ALIGNMENT = 16		// Of a float[4]. The engine loads all of it at once
};


//////////////////////////////////////////////////////////////////////////////////////
// Animation of bones:
//////////////////////////////////////////////////////////////////////////////////////

// Values of FDiscAnimHeader::nFlags.
enum {
	FDISC_ANIM_SMALL_POSITIONS = 0x01,	// int16_t[3] instead of float[3]
	FDISC_ANIM_SMALL_ROTATIONS = 0x02,	// int16_t[4] instead of float[4]
	FDISC_ANIM_8_BIT_TIMES = 0x10,		// 0 to 128. Comes before the next one
	FDISC_ANIM_16_BIT_TIMES = 0x20,		// 0 to 32768. Without either, a float from 0 to 1
	FDISC_ANIM_FEW_KEYS = 0x40			// No list has more than 255 keys
};

struct FDiscAnimHeader {
	char szName[16];					// The engine uses the name of the file instead
	uint16_t nFlags;
	uint16_t nBones;
	float fSeconds;
	float fOneOverSeconds;
	uint32_t nBonesOffset;				// To nBones of FDiscAnimBone
};

// The kinds of keys, as indices into the arrays of FDiscAnimBone.
enum {
	FDISC_ANIM_SCALE,					// Values are a float
	FDISC_ANIM_POSITION,				// float[3] or int16_t[3]
	FDISC_ANIM_ROTATION,				// float[4] or int16_t[4], a quaternion

	FDISC_ANIM_KINDS
};

struct FDiscAnimBone {
	uint32_t nNameOffset;				// Ends with a 0
	uint16_t anKeys[FDISC_ANIM_KINDS];
	uint16_t nGap;
	uint32_t anTimesOffset[FDISC_ANIM_KINDS];
	uint32_t anValuesOffset[FDISC_ANIM_KINDS];
};

struct FDiscAnim {
	const FDiscAnimHeader *pHeader;
	const FDiscAnimBone *pBones;
	uint32_t nDataOffset;				// Names, times and values are all from here to the end
};

// Checks that every name and list is all there, and that each list has the two keys that
// it takes to blend. Returns false if anything is wrong.
extern bool fdisc_ReadAnim( const FDiscView &File, FDiscAnim &Anim );


//////////////////////////////////////////////////////////////////////////////////////
// Animation of the camera:
//////////////////////////////////////////////////////////////////////////////////////

// The kinds of keys, as indices into the arrays of FDiscCamAnim.
enum {
	FDISC_CAM_ANIM_VIEW_ANGLE,			// Values are a float, in radians
	FDISC_CAM_ANIM_POSITION,			// float[3]
	FDISC_CAM_ANIM_ROTATION,			// float[4], a quaternion

	FDISC_CAM_ANIM_KINDS
};

// The lists come straight after this header.
struct FDiscCamAnim {
	char szName[16];
	float fSeconds;
	float fOneOverSeconds;
	uint16_t nFlags;					// Not used
	uint16_t anKeys[FDISC_CAM_ANIM_KINDS];
	uint16_t nTimes;
	uint16_t nGap;
	uint32_t nTimesOffset;				// To nTimes of float, in seconds
	uint32_t anTimeIndicesOffset[FDISC_CAM_ANIM_KINDS];	// To anKeys of uint16_t
	uint32_t anValuesOffset[FDISC_CAM_ANIM_KINDS];
};

// Checks that every list is all there and has two keys or more, that the indices are good,
// and that there are keys until the end. Returns NULL if anything is wrong.
extern const FDiscCamAnim *fdisc_ReadCamAnim( const FDiscView &File );


static_assert( offsetof( FDiscAnimHeader, nFlags ) == 16, "wrong disc layout" );
static_assert( sizeof( FDiscAnimHeader ) == 32, "wrong disc layout" );
static_assert( offsetof( FDiscAnimBone, anTimesOffset ) == 12, "wrong disc layout" );
static_assert( sizeof( FDiscAnimBone ) == 36, "wrong disc layout" );
static_assert( offsetof( FDiscCamAnim, nFlags ) == 24, "wrong disc layout" );
static_assert( offsetof( FDiscCamAnim, nTimesOffset ) == 36, "wrong disc layout" );
static_assert( sizeof( FDiscCamAnim ) == 64, "wrong disc layout" );

#endif
