//////////////////////////////////////////////////////////////////////////////////////
// fmeshreg.cpp - Canine loading of a mesh's shader registers, and the textures they use.
//////////////////////////////////////////////////////////////////////////////////////

#include "fmeshreg.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "fclib.h"
#include "fmath.h"
#include "fres.h"
#include "fresload.h"
#include "fshaders.h"
#include "ftex.h"
#include "fvis.h"
#include "fworld.h"


static_assert( sizeof( FShRegister_t ) == sizeof( void * ), "a register has to fit a pointer" );


namespace {

// Comes after the last lightmap. The engine's drawing code knows it too.
constexpr u32 END_OF_REGISTERS = 0xffffffff;

// In the file, a lightmap has three registers: a texture, a set of UVs, and a light.
constexpr u32 REGISTERS_PER_LIGHTMAP = 3;

enum class RegisterUse {
	Number,
	Texture,
	Motif
};

RegisterUse GetUse( FShaders_LightRegOrder_e nType ) {
	switch( nType ) {
		case FSHADERS_LIGHT_REG_ZMASK:
		case FSHADERS_LIGHT_REG_EMASK:
		case FSHADERS_LIGHT_REG_SMASK:
		case FSHADERS_LIGHT_REG_BUMPMAP:
			return RegisterUse::Texture;

		case FSHADERS_LIGHT_REG_DMOTIF:
		case FSHADERS_LIGHT_REG_EMOTIF:
		case FSHADERS_LIGHT_REG_SMOTIF:
			return RegisterUse::Motif;

		default:
			return RegisterUse::Number;
	}
}

RegisterUse GetUse( FShaders_RegType_e nType ) {
	switch( nType ) {
		case FSHADERS_REG_LAYER0:
		case FSHADERS_REG_LAYER1:
		case FSHADERS_REG_LAYER2:
		case FSHADERS_REG_LAYER3:
		case FSHADERS_REG_DETAILMAP:
			return RegisterUse::Texture;

		case FSHADERS_REG_ENV_MOTIF:
			return RegisterUse::Motif;

		default:
			return RegisterUse::Number;
	}
}

// Where nOffset is in the list, or nCount if it isn't there.
u32 FindTarget( const u32 *pnOffsets, u32 nCount, u32 nOffset ) {
	return (u32)( std::find( pnOffsets, pnOffsets + nCount, nOffset ) - pnOffsets );
}

void AddTarget( u32 *pnOffsets, u32 &nCount, u32 nOffset ) {
	if( FindTarget( pnOffsets, nCount, nOffset ) == nCount ) {
		pnOffsets[nCount++] = nOffset;
	}
}

bool AddTexInst( FMeshRegTargets &Targets, u32 nOffset ) {
	const auto *pDiscTexInst = nOffset ? Targets.pFile->Get<FDiscTexInst>( nOffset ) : nullptr;
	if( !pDiscTexInst || !pDiscTexInst->nNameOffset ) {
		return false;
	}

	// The texture's name has to end, and can't be too long.
	for( u32 i = 0; i <= FDATA_TEXNAME_LEN; i++ ) {
		const char *pLetter = Targets.pFile->Get<char>( pDiscTexInst->nNameOffset + i );
		if( !pLetter ) {
			return false;
		}
		if( !*pLetter ) {
			AddTarget( Targets.pnTexInstOffsets, Targets.nTexInsts, nOffset );
			return true;
		}
	}

	return false;
}

bool AddMotif( FMeshRegTargets &Targets, u32 nOffset ) {
	const auto *pDiscMotif = Targets.pFile->Get<FDiscMotif>( nOffset );
	if( !pDiscMotif || pDiscMotif->nMotif >= FCOLORMOTIF_COUNT ) {
		return false;
	}

	AddTarget( Targets.pnMotifOffsets, Targets.nMotifs, nOffset );
	return true;
}

// Adds what the registers of one shader lead to. pTypes says what they are for.
template< class Type >
bool AddTargets( FMeshRegTargets &Targets, const uint32_t *pDiscRegisters, const Type *pTypes, u32 nRegisters, bool bNeedsTextures ) {
	for( u32 i = 0; i < nRegisters; i++ ) {
		const u32 nOffset = pDiscRegisters[i];

		switch( GetUse( pTypes[i] ) ) {
			case RegisterUse::Texture:
				if( ( nOffset || bNeedsTextures ) && !AddTexInst( Targets, nOffset ) ) {
					return false;
				}
				break;

			case RegisterUse::Motif:
				if( nOffset && !AddMotif( Targets, nOffset ) ) {
					return false;
				}
				break;

			case RegisterUse::Number:
				break;
		}
	}

	return true;
}

const char *GetTextureName( const FMeshRegTargets &Targets, u32 nTexInstOffset ) {
	const char *pszName = Targets.pFile->Get<char>( Targets.pFile->Get<FDiscTexInst>( nTexInstOffset )->nNameOffset );

	// A level can have its own reflections, instead of the ones that the meshes ask for. Some
	// names are empty, and so is FTex_szOldReflectMap when there are none to replace.
	return ( *pszName && !fclib_stricmp( pszName, FTex_szOldReflectMap ) ) ? FTex_szNewReflectMap : pszName;
}

// The number at the end of the name of a page of a flip texture, or -1 if there is none. It
// has two digits, and the first goes on with A for 10 after 9.
s32 GetPageNumber( const char *pszName ) {
	const size_t nLength = std::strlen( pszName );
	if( nLength < 2 ) {
		return -1;
	}

	const char cTens = fclib_toupper( pszName[nLength - 2] );
	const char cOnes = pszName[nLength - 1];
	if( cOnes < '0' || cOnes > '9' ) {
		return -1;
	}
	if( cTens >= '0' && cTens <= '9' ) {
		return ( cTens - '0' ) * 10 + cOnes - '0';
	}
	if( cTens >= 'A' && cTens <= 'Z' ) {
		return ( cTens - 'A' + 10 ) * 10 + cOnes - '0';
	}
	return -1;
}

// Loads the pages of a texture layer that flips between textures. Their names only differ in
// the page number. pszName is the first page, which is usually number 0 or 1. Returns false
// if there isn't enough memory.
bool LoadPages( FMeshTexLayerID_t &Layer, const char *pszName, const char *pszMeshName ) {
	const u32 nPages = std::max<u32>( Layer.nFlipPageCount, 1 );
	s32 nPage = GetPageNumber( pszName );
	if( nPage < 0 || nPage >= (s32)nPages ) {
		DEVPRINTF( "fmeshreg: mesh '%s' has a flip texture of %u pages that can't start with '%s'.\n", pszMeshName, nPages, pszName );
		return true;
	}

	auto **ppPages = (CFTexInst **)fres_AlignedAlloc( sizeof( CFTexInst * ) * nPages, alignof( CFTexInst * ) );
	auto *pPages = (CFTexInst *)fres_AlignedAlloc( sizeof( CFTexInst ) * nPages, alignof( CFTexInst ) );
	if( !ppPages || !pPages ) {
		return false;
	}

	char szPageName[sizeof( FTex_szNewReflectMap )];
	fclib_strcpy( szPageName, pszName );
	char *pNumber = szPageName + std::strlen( szPageName ) - 2;

	for( u32 i = 0; i < nPages; i++ ) {
		const s32 nTens = nPage / 10;
		pNumber[0] = (char)( nTens < 10 ? '0' + nTens : 'A' + nTens - 10 );
		pNumber[1] = (char)( '0' + nPage % 10 );

		pPages[i].SetToDefaults();
		pPages[i].SetTexDef( (FTexDef_t *)fresload_Load( FTEX_RESNAME, szPageName ) );
		ppPages[i] = &pPages[i];

		// Numbers that start at 1 go up to nPages, and others to one less.
		nPage = nPage < (s32)nPages ? nPage + 1 : 0;
	}

	Layer.apFlipPalette = ppPages;
	return true;
}

// Loads the texture of a texture instance, unless an earlier register did. Returns false if
// there isn't enough memory for the pages of a flip texture.
bool LoadTexture( const FMeshRegTargets &Targets, u32 nIndex, FMesh_t &Mesh, bool bStreamed ) {
	FShTexInst_t &TexInst = Targets.pTexInsts[nIndex];
	const char *pszName = GetTextureName( Targets, Targets.pnTexInstOffsets[nIndex] );
	if( TexInst.TexInst.GetTexDef() || !*pszName ) {
		return true;
	}

	auto *pTexDef = (FTexDef_t *)( bStreamed ? fresload_LoadStreaming( FTEX_RESNAME, pszName ) : fresload_Load( FTEX_RESNAME, pszName ) );
	if( !pTexDef ) {
		DEVPRINTF( "fmeshreg: could not load texture '%s' for mesh '%s'.\n", pszName, Mesh.szName );
		return true;
	}
	TexInst.TexInst.SetTexDef( pTexDef );

	if( TexInst.nTexLayerID != FDISC_MESH_NONE ) {
		FMeshTexLayerID_t *pEnd = Mesh.pTexLayerIDArray + Mesh.nTexLayerIDCount;
		FMeshTexLayerID_t *pLayer = std::find_if( Mesh.pTexLayerIDArray, pEnd, [&]( const FMeshTexLayerID_t &Layer ) { return Layer.nTexLayerID == TexInst.nTexLayerID; } );
		if( pLayer != pEnd && ( pLayer->nFlags & FMESH_TEXLAYERIDFLAG_USE_FLIP_INFO ) && !pLayer->apFlipPalette ) {
			return LoadPages( *pLayer, pszName, Mesh.szName );
		}
	}

	return true;
}

// Fills in a register. Returns false if there isn't enough memory.
bool BuildRegister( const FMeshRegTargets &Targets, FMesh_t &Mesh, RegisterUse nUse, u32 nDiscRegister, bool bStreamed, FShRegister_t &Register ) {
	Register = nDiscRegister;
	if( nUse == RegisterUse::Number || !nDiscRegister ) {
		return true;
	}

	if( nUse == RegisterUse::Motif ) {
		Register = (FShRegister_t)&Targets.pMotifs[FindTarget( Targets.pnMotifOffsets, Targets.nMotifs, nDiscRegister )];
		return true;
	}

	const u32 nIndex = FindTarget( Targets.pnTexInstOffsets, Targets.nTexInsts, nDiscRegister );
	Register = (FShRegister_t)&Targets.pTexInsts[nIndex];
	return LoadTexture( Targets, nIndex, Mesh, bStreamed );
}

// The light of a lightmap, which the file has as the number of its motif, or as the ID of
// the light in the upper 16 bits. Returns NULL if the level has no such light.
const CFColorMotif *FindLightMotif( u32 nLight ) {
	if( !nLight ) {
		return nullptr;
	}

	const CFWorldLight *pLight = ( nLight >> 16 ) ? fvis_GetWorldLightByLightID( nLight >> 16 ) : fvis_GetWorldLightByMotifIndex( nLight );
	return pLight ? &pLight->m_Light.m_Motif : nullptr;
}

u32 AddToHash( u32 nHash, const void *pData, u32 nBytes ) {
	return fmath_Crc32( nHash, (const u8 *)pData, nBytes );
}

// Adds what a surface register stands for to a hash, instead of a pointer. Materials that
// look the same then get the same hash, also if they are in different meshes, and the
// engine draws them one after another.
u32 AddRegisterToHash( u32 nHash, RegisterUse nUse, FShRegister_t Register ) {
	if( nUse == RegisterUse::Number ) {
		const u32 nNumber = (u32)Register;
		return AddToHash( nHash, &nNumber, sizeof( nNumber ) );
	}

	if( nUse == RegisterUse::Motif ) {
		return Register ? AddToHash( nHash, (const CFColorMotif *)Register, sizeof( CFColorMotif ) ) : nHash;
	}

	const FTexDef_t *pTexDef = ( (const FShTexInst_t *)Register )->TexInst.GetTexDef();
	if( !pTexDef ) {
		return nHash;
	}

	// The texture's name and format. The zeros are where a 32-bit FTexInfo_t has pUserData,
	// so that the hash is the one the game has always had.
	const FTexInfo_t &Info = pTexDef->TexInfo;
	constexpr u32 FORMAT_BYTES = offsetof( FTexInfo_t, nTexelsDown ) + sizeof( Info.nTexelsDown ) - offsetof( FTexInfo_t, nTexFmt );
	const u32 nZeros = 0;
	nHash = AddToHash( nHash, Info.szName, sizeof( Info.szName ) );
	nHash = AddToHash( nHash, &nZeros, sizeof( nZeros ) );
	return AddToHash( nHash, &Info.nTexFmt, FORMAT_BYTES );
}

}	// namespace


bool fmeshreg_Read( FMeshRegTargets &Targets, const FDiscMeshMaterial &DiscMaterial, FMeshRegCounts &Counts ) {
	if( DiscMaterial.nLightShader >= FSHADERS_DIFFUSE_COUNT || DiscMaterial.nSurfaceShader >= FSHADERS_SHADER_COUNT ||
		( DiscMaterial.nSpecularShader >= FSHADERS_SPECULAR_COUNT && DiscMaterial.nSpecularShader != FSH_INVALID_SPECULAR_SHADER ) ||
		!DiscMaterial.nLightRegistersOffset || !DiscMaterial.nSurfaceRegistersOffset ) {
		return false;
	}

	const FLightShaderReg_t &Light = FShaders_aLightShaderRegs[DiscMaterial.nLightShader];
	const FShaderReg_t &Surface = FShaders_aShaderRegs[DiscMaterial.nSurfaceShader];
	const FDiscView &File = *Targets.pFile;

	const auto *pLight = File.GetArray<uint32_t>( DiscMaterial.nLightRegistersOffset, Light.nRegisterCount );
	if( !pLight || !AddTargets( Targets, pLight, Light.anRegType, Light.nRegisterCount, false ) ) {
		return false;
	}

	// The lightmaps follow, and then the end.
	u32 nLightmaps = 0;
	for( u32 i = 0; i < Light.nRegisterCount; i++ ) {
		if( Light.anRegType[i] == FSHADERS_LIGHT_REG_LMCOUNT ) {
			nLightmaps = pLight[i];
		}
	}
	if( nLightmaps > FSH_MAX_LIGHTMAPS ) {
		return false;
	}
	Counts.nLight = Light.nRegisterCount + nLightmaps * REGISTERS_PER_LIGHTMAP + 1;
	pLight = File.GetArray<uint32_t>( DiscMaterial.nLightRegistersOffset, Counts.nLight );
	if( !pLight || pLight[Counts.nLight - 1] != END_OF_REGISTERS ) {
		return false;
	}
	for( u32 i = Light.nRegisterCount; i < Counts.nLight - 1; i += REGISTERS_PER_LIGHTMAP ) {
		if( pLight[i + 1] == END_OF_REGISTERS || pLight[i + 2] == END_OF_REGISTERS || !AddTexInst( Targets, pLight[i] ) ) {
			return false;
		}
	}

	// The engine's own shaders have no surface registers, and a mesh can't use them.
	Counts.nSurface = Surface.nRegisterCount;
	const auto *pSurface = File.GetArray<uint32_t>( DiscMaterial.nSurfaceRegistersOffset, Counts.nSurface );
	return Counts.nSurface && pSurface && AddTargets( Targets, pSurface, Surface.anRegType, Counts.nSurface, true );
}


void fmeshreg_BuildTargets( const FMeshRegTargets &Targets ) {
	for( u32 i = 0; i < Targets.nTexInsts; i++ ) {
		const auto &DiscTexInst = *Targets.pFile->Get<FDiscTexInst>( Targets.pnTexInstOffsets[i] );
		FShTexInst_t &TexInst = Targets.pTexInsts[i];

		TexInst.TexInst.SetToDefaults();
		TexInst.TexInst.SetFlags( DiscTexInst.nFlags );
		TexInst.TexInst.SetMipmapBias( DiscTexInst.fMipmapBias );
		TexInst.nTextureNameOffset = DiscTexInst.nNameOffset;
		TexInst.nTexLayerID = DiscTexInst.nTexLayer;
	}

	static_assert( sizeof( CFColorMotif ) == sizeof( FDiscMotif ), "not the same as in the file" );
	for( u32 i = 0; i < Targets.nMotifs; i++ ) {
		std::memcpy( (void *)&Targets.pMotifs[i], Targets.pFile->Get<FDiscMotif>( Targets.pnMotifOffsets[i] ), sizeof( CFColorMotif ) );
	}
}


bool fmeshreg_Build( const FMeshRegTargets &Targets, const FDiscMeshMaterial &DiscMaterial, FMesh_t &Mesh, FMeshMaterial_t &Material ) {
	const FLightShaderReg_t &Light = FShaders_aLightShaderRegs[DiscMaterial.nLightShader];
	const FShaderReg_t &Surface = FShaders_aShaderRegs[DiscMaterial.nSurfaceShader];

	const auto *pDisc = Targets.pFile->Get<uint32_t>( DiscMaterial.nLightRegistersOffset );
	FShRegister_t *pRegister = Material.pnShLightRegisters;
	for( u32 i = 0; i < Light.nRegisterCount; i++ ) {
		if( !BuildRegister( Targets, Mesh, GetUse( Light.anRegType[i] ), *pDisc++, false, *pRegister++ ) ) {
			return false;
		}
	}

	// Lightmaps are streamed, because levels have many of them.
	while( *pDisc != END_OF_REGISTERS ) {
		if( !BuildRegister( Targets, Mesh, RegisterUse::Texture, pDisc[0], true, pRegister[0] ) ) {
			return false;
		}
		pRegister[1] = pDisc[1];
		pRegister[2] = (FShRegister_t)FindLightMotif( pDisc[2] );
		pDisc += REGISTERS_PER_LIGHTMAP;
		pRegister += REGISTERS_PER_LIGHTMAP;
	}
	*pRegister = END_OF_REGISTERS;

	pDisc = Targets.pFile->Get<uint32_t>( DiscMaterial.nSurfaceRegistersOffset );
	pRegister = Material.pnShSurfaceRegisters;
	Material.nDLHashKey = 0;
	for( u32 i = 0; i < Surface.nRegisterCount; i++, pRegister++ ) {
		const RegisterUse nUse = GetUse( Surface.anRegType[i] );
		if( !BuildRegister( Targets, Mesh, nUse, *pDisc++, false, *pRegister ) ) {
			return false;
		}
		Material.nDLHashKey = AddRegisterToHash( Material.nDLHashKey, nUse, *pRegister );
	}

	return true;
}
