//////////////////////////////////////////////////////////////////////////////////////
// fmeshreg.h - Canine loading of a mesh's shader registers, and the textures they use.
//
// Each material has a list of registers for its light shader and one for its surface
// shader. What a register is for depends on the shader, as fshaders.h lists. It's a
// number, a texture or a colour motif. In a mesh file the last two are an offset, and in
// memory a pointer, which is why a FShRegister_t is as wide as one.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FMESHREG_H_
#define _FMESHREG_H_ 1

#include "fang.h"
#include "fdisc_mesh.h"
#include "fmesh.h"
#include "fsh.h"


// The textures and motifs that the registers of a mesh lead to. Several registers can have
// the same one, also in different materials, and then they share it in memory too.
struct FMeshRegTargets {
	const FDiscView *pFile;
	u32 nTexInsts;
	u32 nMotifs;

	u32 *pnTexInstOffsets;			// Where they are in the file
	u32 *pnMotifOffsets;
	FShTexInst_t *pTexInsts;		// And in the loaded mesh, in the same order
	CFColorMotif *pMotifs;
};

// The most texture instances or motifs that one material can add.
#define FMESHREG_MAX_TARGETS_PER_MATERIAL	(FDATA_MAX_LIGHT_SHADER_REGS + FSH_MAX_LIGHTMAPS + FDATA_MAX_SURFACE_SHADER_REGS)

struct FMeshRegCounts {
	u32 nLight;
	u32 nSurface;
};

// Checks the registers of a material, counts them, and adds what they lead to. Returns false
// if they are damaged. Both lists of offsets need room for what this material can add.
extern bool fmeshreg_Read( FMeshRegTargets &Targets, const FDiscMeshMaterial &DiscMaterial, FMeshRegCounts &Counts );

// Fills in pTexInsts and pMotifs, after fmeshreg_Read has been called for every material.
extern void fmeshreg_BuildTargets( const FMeshRegTargets &Targets );

// Fills in the registers and the nDLHashKey of a material, and loads its textures. Material
// has its shaders and room for its registers already, and Mesh its texture layers. Returns
// false if there isn't enough memory. A texture that doesn't load is left out.
extern bool fmeshreg_Build( const FMeshRegTargets &Targets, const FDiscMeshMaterial &DiscMaterial, FMesh_t &Mesh, FMeshMaterial_t &Material );

#endif
