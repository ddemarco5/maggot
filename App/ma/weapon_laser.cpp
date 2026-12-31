//////////////////////////////////////////////////////////////////////////////////////
// weapon_laser.cpp - Mining Laser weapon.
//
// Author: Justin Link
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2002
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 06/19/02 Link		Created.
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"
#include "weapon_laser.h"
#include "fgamedata.h"
#include "fworld.h"
#include "fmesh.h"
#include "fanim.h"
#include "fresload.h"
#include "meshtypes.h"
#include "floop.h"
#include "bot.h"
#include "fforce.h"
#include "player.h"
#include "explosion.h"
#include "potmark.h"
#include "fcamera.h"
#include "ItemInst.h"
#include "LaserBeam.h"
#include "fsndfx.h"
#include "AI/AIEnviro.h"
#include "EShield.h"
#include "damage.h"
#include "gcoll.h"
#include "fdecal.h"

#include "sas_user.h"


#define _USER_PROP_FILENAME		"w_laser.csv"


static const u32 _uFizzleThreshhold = 25;


//**********************************************************************************************************************************
//**********************************************************************************************************************************
//
// CWeaponLaserBuilder
//
//**********************************************************************************************************************************
//**********************************************************************************************************************************

static CWeaponLaserBuilder _WeaponLaserBuilder;


void CWeaponLaserBuilder::SetDefaults( u64 nEntityTypeBits, u64 nEntityLeafTypeBit, cchar *pszEntityType ) {
	ENTITY_BUILDER_SET_PARENT_CLASS_DEFAULTS( CWeaponBuilder, ENTITY_BIT_WEAPONLASER, pszEntityType );
}


BOOL CWeaponLaserBuilder::PostInterpretFixup( void ) {
	return CWeaponBuilder::PostInterpretFixup();
}


BOOL CWeaponLaserBuilder::InterpretTable( void ) {
	return CWeaponBuilder::InterpretTable();
}




//**********************************************************************************************************************************
//**********************************************************************************************************************************
//
// CWeaponLaser
//
//**********************************************************************************************************************************
//**********************************************************************************************************************************

CWeaponLaser::_UserProps_t CWeaponLaser::m_aUserProps[EUK_COUNT_LASER];
CWeaponLaser::_RetailProps_t CWeaponLaser::m_aRetailProps[EUK_COUNT_LASER];
CDamageProfile *CWeaponLaser::m_apDamageProfile[EUK_COUNT_LASER];
TracerDef_t CWeaponLaser::m_aoTracerDef[EUK_COUNT_LASER];
CFTexInst CWeaponLaser::m_aTracerTexInst[EUK_COUNT_LASER];


// This table describes to fgamedata how our user property table is to be interpreted:
const FGameData_TableEntry_t CWeaponLaser::m_aUserPropVocab[] = {
	// PC port: transcribed verbatim from the retail executable via
	// port/xbevocab/xbevocab.pl. Retail reworked this weapon (it gained charge
	// and burst modes this source predates), so most float slots have no
	// counterpart here and are simply parsed. See docs/laser-field-mapping.md.
	// Every STRING entry stores a pointer, so its size is written as one.
	0x00000400u,  sizeof( void * ),   0,   0,	// [ 0] STRING
	0x00000400u,  sizeof( void * ),   0,   0,	// [ 1] STRING
	0x00000400u,  sizeof( void * ),   0,   0,	// [ 2] STRING
	0x00000501u,  4,   0,   9,	// [ 3] FLOAT
	0x00000501u,  4,   0,   9,	// [ 4] FLOAT
	0x00000501u,  4,   0,   9,	// [ 5] FLOAT
	0x00000501u,  4,   0,   9,	// [ 6] FLOAT
	0x00000501u,  4,   8,  30,	// [ 7] FLOAT
	0x00000d01u,  8,   4,  26,	// [ 8] FLOAT (paired: value + derived)
	0x00000501u,  4,   0,   9,	// [ 9] FLOAT
	0x00000501u,  4,   2,  33,	// [10] FLOAT
	0x00000501u,  4,   2,  33,	// [11] FLOAT
	0x00000501u,  4,   2,  22,	// [12] FLOAT
	0x00000501u,  4,   2,  29,	// [13] FLOAT
	0x00000501u,  4,   0,  32,	// [14] FLOAT
	0x00000501u,  4,   0,  32,	// [15] FLOAT
	0x00000901u,  4,   5,  32,	// [16] FLOAT
	0x00000501u,  4,   5,  32,	// [17] FLOAT
	0x00000501u,  4,   5,  32,	// [18] FLOAT
	0x00000501u,  4,   0,   9,	// [19] FLOAT
	0x00000501u,  4,   2,  33,	// [20] FLOAT
	0x00000501u,  4,   2,  33,	// [21] FLOAT
	0x00000501u,  4,   2,  22,	// [22] FLOAT
	0x00000501u,  4,   2,  29,	// [23] FLOAT
	0x00000501u,  4,   0,  32,	// [24] FLOAT
	0x00000501u,  4,   0,  32,	// [25] FLOAT
	0x00000901u,  4,   5,  32,	// [26] FLOAT
	0x00000501u,  4,   5,  32,	// [27] FLOAT
	0x00000501u,  4,   5,  32,	// [28] FLOAT
	0x00000501u,  4,   0,   9,	// [29] FLOAT
	0x00000501u,  4,   0,   9,	// [30] FLOAT
	0x00000501u,  4,   0,   9,	// [31] FLOAT
	0x00000501u,  4,   0,  32,	// [32] FLOAT
	0x00000501u,  4,   0,  32,	// [33] FLOAT
	0x00000501u,  4,   0,  32,	// [34] FLOAT
	0x00000501u,  4,   5,  15,	// [35] FLOAT
	0x00000501u,  4,   5,  15,	// [36] FLOAT
	0x00000501u,  4,   0,   9,	// [37] FLOAT
	0x00000501u,  4,   0,   9,	// [38] FLOAT
	0x00000501u,  4,   0,  32,	// [39] FLOAT
	0x00000501u,  4,   0,   9,	// [40] FLOAT
	0x00000501u,  4,   0,  32,	// [41] FLOAT
	0x00000501u,  4,   0,   9,	// [42] FLOAT
	0x00000501u,  4,   0,  32,	// [43] FLOAT
	0x00000501u,  4,   0,   9,	// [44] FLOAT
	0x00000501u,  4,   0,  32,	// [45] FLOAT
	0x00000501u,  4,   0,  32,	// [46] FLOAT
	0x00005000u,  sizeof( void * ),   0,   0,	// [47] STRING
	0x00005000u,  sizeof( void * ),   0,   0,	// [48] STRING
	0x00005000u,  sizeof( void * ),   0,   0,	// [49] STRING
	0x00005000u,  sizeof( void * ),   0,   0,	// [50] STRING
	0x00005000u,  sizeof( void * ),   0,   0,	// [51] STRING
	0x00005000u,  sizeof( void * ),   0,   0,	// [52] STRING
	0x00000901u,  4,   4,  32,	// [53] FLOAT
	0x00000901u,  4,   4,  32,	// [54] FLOAT
	0x00004101u,  4,   0,  22,	// [55] FLOAT
	0x00000401u,  4,   0,   0,	// [56] FLOAT
	0x00000401u,  4,   0,   0,	// [57] FLOAT
	0x00000401u,  4,   0,   0,	// [58] FLOAT
	0x00101000u,  sizeof( void * ),   0,   0,	// [59] STRING
	0x00101000u,  sizeof( void * ),   0,   0,	// [60] STRING
	0x00101000u,  sizeof( void * ),   0,   0,	// [61] STRING
	0x00101000u,  sizeof( void * ),   0,   0,	// [62] STRING
	0x00041000u,  sizeof( void * ),   0,   0,	// [63] STRING
	0x00041000u,  sizeof( void * ),   0,   0,	// [64] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [65] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [66] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [67] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [68] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [69] STRING
	0x00081000u,  sizeof( void * ),   0,   0,	// [70] STRING
	0x00800000u,  sizeof( void * ),   0,   0,	// [71] STRING
	0x00800000u,  sizeof( void * ),   0,   0,	// [72] STRING

	// End of table:
	FGAMEDATA_VAR_TYPE_COUNT| 0, 0, F32_DATATABLE_0, F32_DATATABLE_0
};


const FGameDataMap_t CWeaponLaser::m_aUserPropMapTable[] = {
	"LaserL1",
	m_aUserPropVocab,
	sizeof(m_aRetailProps[0]),
	(void *)&m_aRetailProps[0],

	"LaserL2",
	m_aUserPropVocab,
	sizeof(m_aRetailProps[0]),
	(void *)&m_aRetailProps[1],

	"LaserL3",
	m_aUserPropVocab,
	sizeof(m_aRetailProps[0]),
	(void *)&m_aRetailProps[2],

	"LaserMil",
	m_aUserPropVocab,
	sizeof(m_aRetailProps[0]),
	(void *)&m_aRetailProps[3],

	"LaserMil_Possessed",
	m_aUserPropVocab,
	sizeof(m_aRetailProps[0]),
	(void *)&m_aRetailProps[4],

	NULL
};



BOOL CWeaponLaser::InitSystem( void ) {
	Info_t *pInfo;
	u32 i;
	FTexDef_t *pTexDef;

	FResFrame_t ResFrame = fres_GetFrame();

	fang_MemZero( m_aUserProps, sizeof(m_aUserProps) );

	// Read the user properties for all EUK levels of this weapon...
	if( !fgamedata_ReadFileUsingMap( m_aUserPropMapTable, _USER_PROP_FILENAME ) ) {
		DEVPRINTF( "CWeaponLaser::InitSystem(): Could not read user properties from file '%s'.\n", _USER_PROP_FILENAME );
		goto _ExitWithError;
		return FALSE;
	}

	// PC port: lift the fields we can identify out of the retail table.
	//
	// Retail's laser is a reworked weapon (charge and burst firing that this
	// source has no concept of), so most of its 44 float slots have no
	// counterpart here. Rather than pick values out of that block and pretend
	// they mean something, only the confidently identified fields are taken
	// from the data; the rest get port defaults, marked below. See
	// docs/laser-field-mapping.md for how each was identified.
	for( i = 0; i < EUK_COUNT_LASER; i++ ) {
		const _RetailProps_t *pRetail = &m_aRetailProps[i];
		_UserProps_t *pProps = &m_aUserProps[i];

		// --- taken from the retail data ---
		pProps->apszMeshName[_MESH_WEAPON] = pRetail->apszEntry0[0];
		pProps->pszBonePrimaryFire         = pRetail->apszEntry0[1];
		pProps->pszMuzzleFlashName         = pRetail->apszEntry0[2];
		pProps->fRoundsPerSec              = pRetail->fRoundsPerSec;
		pProps->fOORoundsPerSec            = pRetail->fOORoundsPerSec;
		// entry 59 is STRING_TO_DAMAGE_PROFILE, so fgamedata has already resolved
		// it to a CDamageProfile* - it is not a name to look up later.
		m_apDamageProfile[i]               = pRetail->apEntry59[0];
		pProps->pszDamageProfile           = NULL;
		// entries 65-70 are STRING_TO_SOUND_GROUP: already CFSoundGroup pointers
		pProps->pSoundGroupFire            = pRetail->apEntry65[0];
		pProps->pSoundGroupCharge          = pRetail->apEntry65[1];
		pProps->pSoundGroupBurst1          = pRetail->apEntry65[2];
		pProps->pSoundGroupBurst2          = pRetail->apEntry65[3];
		pProps->pSoundGroupRicochet        = pRetail->apEntry65[4];
		pProps->pSoundGroupBurstBeep       = pRetail->apEntry65[5];
		pProps->hDecalDef                  = pRetail->ahEntry71[0];

		// --- port defaults: retail carries no equivalent in a known slot ---
		pProps->fClipAmmoMax               = 100.0f;
		pProps->fReserveAmmoMax            = 200.0f;
		pProps->fWeaponCullDist            = 400.0f;
		pProps->fRocketsInPoolCount        = 32.0f;
		pProps->fMaxLiveRange              = 1000.0f;
		pProps->fUnitRecoil                = 0.1f;
		pProps->fRocketCullDist            = 400.0f;
		pProps->fRechargeRate              = 2.0f;
		pProps->fOORechargeRate            = 0.5f;			// must stay > 0 (see ClassHierarchyWork)
		pProps->fRocketSpeed               = 1000.0f;
		pProps->fTracerLength              = 20.0f;
		pProps->fTracerWidth               = 1.0f;
		pProps->fDistFromWeaponOrigToMuzzle= 10.0f;
		pProps->fMinTargetAssistDist       = 100.0f;
		pProps->fMaxTargetAssistDist       = 1000.0f;
		pProps->fMuzzleWidth               = 2.0f;
		pProps->fMuzzleHeight              = 2.0f;
		pProps->pszL12_TexName             = NULL;
		pProps->pszMuzzleTex               = NULL;

		if( pProps->fRoundsPerSec <= 0.0f ) {
			pProps->fRoundsPerSec   = 8.5f;
			pProps->fOORoundsPerSec = 1.0f / 8.5f;
		}

		DEVPRINTF( "CWeaponLaser::InitSystem(): EUK %d mesh '%s' damage '%s' rate %.2f/s\n",
				   i, pProps->apszMeshName[_MESH_WEAPON] ? pProps->apszMeshName[_MESH_WEAPON] : "(null)",
				   m_apDamageProfile[i] ? "resolved" : "(null)",
				   pProps->fRoundsPerSec );
	}

	// Do this for each EUK level...
	for( i=0; i<EUK_COUNT_LASER; i++ ) {
		if(i != 2)
		{
			m_aoTracerDef[i].pUser = NULL;				// This will get set at the point of spawning the tracers.
			m_aoTracerDef[i].pFcnKillCallback = _TracerKilledCallback;
			m_aoTracerDef[i].fWidth_WS = m_aUserProps[i].fTracerWidth;
			m_aoTracerDef[i].fLength_WS = m_aUserProps[i].fTracerLength;
			m_aoTracerDef[i].fSpeed_WS = m_aUserProps[i].fRocketSpeed;
			m_aoTracerDef[i].fMaxTailDist_WS = m_aUserProps[i].fMaxLiveRange;
			m_aoTracerDef[i].fBeginDeathUnitFade_WS = 0.25f;
			m_aoTracerDef[i].uFlags = TRACERFLAG_NONE;

			pTexDef = (FTexDef_t *)(fresload_Load(FTEX_RESNAME, m_aUserProps[i].pszL12_TexName));
			if(pTexDef == NULL)
			{
				DEVPRINTF("CWeaponLaser::InitSystem() : Could not load tracer texture '%s'.\n", m_aUserProps[i].pszL12_TexName);
			}

			m_aTracerTexInst[i].SetTexDef( pTexDef );
		}

		// Fill out our global info data...
		pInfo = &m_aaInfo[WEAPON_TYPE_LASER][i];

		// Do any special limitations on the values we got from the CSV file.

		pInfo->nGrip = GRIP_RIGHT_ARM;
		pInfo->nReloadType = RELOAD_TYPE_FULLYAUTOMATIC;
		pInfo->nStanceType = STANCE_TYPE_STANDARD;
		pInfo->fMinTargetAssistDist = m_aUserProps[i].fMinTargetAssistDist;
		pInfo->fMaxTargetAssistDist = m_aUserProps[i].fMaxTargetAssistDist;
		pInfo->fMaxLiveRange = m_aUserProps[i].fMaxLiveRange;
		pInfo->fUnitRecoil = m_aUserProps[i].fUnitRecoil;
		pInfo->nClipAmmoMax = (m_aUserProps[i].fClipAmmoMax) >= 0.0f ? (u16)m_aUserProps[i].fClipAmmoMax : INFINITE_AMMO;
		pInfo->nReserveAmmoMax = (m_aUserProps[i].fReserveAmmoMax) >= 0.0f ? (u16)m_aUserProps[i].fReserveAmmoMax : INFINITE_AMMO;
		pInfo->nInfoFlags = INFOFLAG_NONE;
		pInfo->nReticleType = CReticle::TYPE_DROID_STANDARD;

		// PC port: retail data arrives pre-resolved (entry 59 is
		// STRING_TO_DAMAGE_PROFILE); only look up by name if it did not.
		if( m_apDamageProfile[i] == NULL ) {
			m_apDamageProfile[i] = CDamage::FindDamageProfile( m_aUserProps[i].pszDamageProfile );
		}
	}

	// Success...

	return TRUE;

	// Error...
_ExitWithError:
	fres_ReleaseFrame( ResFrame );
	return FALSE;
}


void CWeaponLaser::UninitSystem( void ) {
}



CWeaponLaser::CWeaponLaser() {
	_ClearDataMembers();
}



CWeaponLaser::~CWeaponLaser() {
	if( IsSystemInitialized() && IsCreated() ) {
		DetachFromParent();
		DetachAllChildren();
		RemoveFromWorld( TRUE );
		ClassHierarchyDestroy();
	}
}



BOOL CWeaponLaser::Create( cchar *pszEntityName, const CFMtx43A *pMtx, cchar *pszAIBuilderName ) {
	// Get pointer to the leaf class's builder object...
	CWeaponLaserBuilder *pBuilder = (CWeaponLaserBuilder *)GetLeafClassBuilder();

	// If we're the leaf class, set the builder defaults...
	if( pBuilder == &_WeaponLaserBuilder ) {
		pBuilder->SetDefaults( 0, 0, ENTITY_TYPE_WEAPONLASER );
	}

	m_pSoundEmitter = NULL;

	// Set our builder parameters...

	// Create an entity...
	return CWeapon::Create( WEAPON_TYPE_LASER, pszEntityName, pMtx, pszAIBuilderName );
}



BOOL CWeaponLaser::ClassHierarchyBuild( void ) {
	u32 i;//, j;
	FMesh_t *pMesh;
	FMeshInit_t MeshInit;
	_ResourceData_t *pResourceData;
	Info_t *pInfo;
	u32 uMeshEUK;
	u32 uResEUK;

	FASSERT( IsSystemInitialized() );
	FASSERT( !IsCreated() );
	FASSERT( FWorld_pWorld );

	// Get a frame...
	FResFrame_t ResFrame = fres_GetFrame();

	// Get pointer to the leaf class's builder object...
	CWeaponLaserBuilder *pBuilder = (CWeaponLaserBuilder *)GetLeafClassBuilder();

	// Set input parameters for CWeapon creation...

	// Build parent class...
	if( !CWeapon::ClassHierarchyBuild() ) {
		// Parent class could not be built...
		goto _ExitWithError;
	}

	// Set defaults...
	_ClearDataMembers();

	// Initialize from builder object...

	for( i=0, pResourceData=m_aResourceData; i<EUK_COUNT_LASER; ++i, ++pResourceData ) {
		// Each EUK level...
		if( m_nSingleMeshForEUKs >= 0 ) {
			FASSERT( m_nSingleMeshForEUKs < EUK_COUNT_LASER );
			uMeshEUK = m_nSingleMeshForEUKs;
		} else {
			uMeshEUK = i;
		}

		pInfo = &m_aaInfo[WEAPON_TYPE_LASER][i];

		// Create the world mesh...
		pResourceData->m_pWorldMesh = fnew CFWorldMesh;
		if( pResourceData->m_pWorldMesh == NULL ) {
			DEVPRINTF( "CWeaponLaser::Create(): Not enough memory to create m_pWorldMesh.\n" );
			goto _ExitWithError;
		}

		// Load the mesh resource...
		pMesh = (FMesh_t *)fresload_Load( FMESH_RESTYPE, m_aUserProps[uMeshEUK].apszMeshName[_MESH_WEAPON] );


		if( pMesh == NULL ) {
			DEVPRINTF( "CWeaponLaser::Create(): Could not find mesh '%s'.\n", m_aUserProps[i].apszMeshName[_MESH_WEAPON] );

			pMesh = m_pErrorMesh;
			if( pMesh == NULL ) {
				goto _ExitWithError;
			}
		}

		// Init the world mesh...
		MeshInit.pMesh = pMesh;
		MeshInit.nFlags = FMESHINST_FLAG_NOBONES;
		MeshInit.fCullDist = m_aUserProps[i].fWeaponCullDist;
		MeshInit.Mtx = *MtxToWorld();

		uResEUK = i;
		if( !CreateSharedEUKData( &MeshInit, &uResEUK, &(pResourceData->m_pWorldMesh) ) ) {
			DEVPRINTF( "CWeaponLaser::ClassHierarchyBuild():  Error creating EUK shared data\n" );
			goto _ExitWithError;
		}

		if( uResEUK == i ) {
			pResourceData->m_pWorldMesh->Init( &MeshInit );
			pResourceData->m_pWorldMesh->RemoveFromWorld();
			pResourceData->m_pWorldMesh->SetCollisionFlag( TRUE );
			pResourceData->m_pWorldMesh->m_nUser = MESHTYPES_ENTITY;
			pResourceData->m_pWorldMesh->m_pUser = this;
			pResourceData->m_pWorldMesh->SetUserTypeBits( TypeBits() );
			pResourceData->m_pWorldMesh->SetLineOfSightFlag(FALSE); //pgm added this so that weapons never block los tests
		}

		if(uMeshEUK == 2)
		{
			m_apL3_LaserBeam[0] = CLaserBeam::GetLaserBeam();
			m_apL3_LaserBeam[1] = CLaserBeam::GetLaserBeam();
			if((m_apL3_LaserBeam[0] == NULL) || (m_apL3_LaserBeam[1] == NULL))
			{
				DEVPRINTF("CWeaponLaser::ClassHierarchyBuild(): Could not get laser beam object.\n");
				goto _ExitWithError;
			}
		}
	}

	m_hTracerGroup = tracer_CreateGroup(&m_aTracerTexInst[m_nUpgradeLevel], 18);
	if(m_hTracerGroup == TRACER_NULLGROUPHANDLE)
	{
		DEVPRINTF( "CWeaponLaser::ClassHierarchyBuild(): Could not create tracer group.\n" );
		goto _ExitWithError;
	}

	m_pResourceData = &m_aResourceData[ m_nUpgradeLevel ];

	fforce_NullHandle( &m_hForce );
	m_bFiredLastFrame = FALSE;
	return TRUE;

	// Error:
_ExitWithError:
	Destroy();
	fres_ReleaseFrame( ResFrame );
	return FALSE;
}


BOOL CWeaponLaser::ClassHierarchyBuilt( void ) {
	FASSERT( IsSystemInitialized() );
	FASSERT( IsCreated() );

	FResFrame_t ResFrame = fres_GetFrame();

	if( !CWeapon::ClassHierarchyBuilt() ) {
		goto _ExitWithError;
	}

	EnableOurWorkBit();

	return TRUE;

_ExitWithError:
	Destroy();
	fres_ReleaseFrame( ResFrame );
	return FALSE;
}


void CWeaponLaser::ClassHierarchyDestroy( void ) {
	// Destroy ourselves first...

	fdelete( m_apL3_LaserBeam[0] );
	fdelete( m_apL3_LaserBeam[1] );

	fforce_Kill( &m_hForce );

	tracer_DestroyGroup(m_hTracerGroup);
	m_hTracerGroup = TRACER_NULLGROUPHANDLE;


	for( u32 i=0; i<EUK_COUNT_LASER; i++ ) {
		DestroySharedEUKData( i );
	}

	_ClearDataMembers();

	// Now destroy our parent...
	CWeapon::ClassHierarchyDestroy();
}


CEntityBuilder *CWeaponLaser::GetLeafClassBuilder( void ) {
	return &_WeaponLaserBuilder;
}


void CWeaponLaser::_ClearDataMembers( void ) {
	u32 i;//, j;

	for( i=0; i<EUK_COUNT_LASER; ++i )
	{
		m_aResourceData[i].m_pWorldMesh = NULL;
	}

	m_pResourceData = NULL;
	m_fSecondsCountdownTimer = 0.0f;
	m_fRechargeCntDn = 0.0f;
	m_L3_fDrainCntDn = 0.0f;
	m_bFireThisFrame = FALSE;
	m_bRechargeThisFrame = FALSE;
	m_bFiredLastFrame = FALSE;
	m_hTracerGroup = TRACER_NULLGROUPHANDLE;
	m_pvecBuddyFirePos_WS = NULL;

	m_vTargetPos_WS.Zero();
	m_vecL3_EndPoint.Zero();
	m_apL3_LaserBeam[0] = NULL;
	m_apL3_LaserBeam[1] = NULL;
}


void CWeaponLaser::_TracerKilledCallback( TracerDef_t *pTracerDef, TracerKillReason_e nKillReason, const FCollImpact_t *pImpact ) {
	if( nKillReason == TRACER_KILLREASON_HIT_GEO ) {
		FASSERT(pTracerDef->pUser != NULL);
		CWeaponLaser *pLaser = (CWeaponLaser *)(pTracerDef->pUser);

		const CGCollMaterial *pCollMaterial = CGColl::GetMaterial( pImpact->nUserType );

		pCollMaterial->DrawAllDrawableParticles(
			&pImpact->ImpactPoint,
			&pImpact->UnitFaceNormal,
			TRUE,
			fmath_RandomFloatRange( 0.0f, 0.0f ),
			fmath_RandomFloatRange( 0.0f, 0.1f ),
			fmath_RandomFloatRange( 0.0f, 0.1f )
		);

//#if SAS_ACTIVE_USER == SAS_USER_ELLIOTT
//	fforce_Kill( &pLaser->m_hForce );
//
//	FDecalDefHandle_t hDecalDef;
//	hDecalDef = CFDecal::GetDefByName( "explosion" );
//	CFDecalDef decaldef = *(CFDecalDef*)hDecalDef;
//	decaldef.fMinRadius = decaldef.fMaxRadius = 20.0f;
//	CFDecal::Create( &decaldef, pImpact, &pTracerDef->UnitDir_WS );
//
//#endif

		//FDecalDefHandle_t hDecal = CFDecal::GetDefByName( "rocket" );

		CFDecal::Create( m_aUserProps[pLaser->m_nUpgradeLevel].hDecalDef, pImpact, &pTracerDef->UnitDir_WS );
		//CFDecal::Create( hDecal, pImpact );

		if(pImpact->pTag == NULL)
		{
//#if !SAS_ACTIVE_USER == SAS_USER_ELLIOTT
//			if( pCollMaterial->IsPockMarkEnabled( pImpact ) )
//			{
//				potmark_NewPotmark(&pImpact->ImpactPoint, &pImpact->UnitFaceNormal);
//			}
//#endif
		
		}


		else
		{
			CFWorldMesh *pHitWorldMesh = (CFWorldMesh *)(pImpact->pTag);

			// See if the world mesh that we found is an entity...
			if(pHitWorldMesh->m_nUser == MESHTYPES_ENTITY)
			{
				// It's an Entity!
				CEntity *pEDamagee = (CEntity *)(pHitWorldMesh->m_pUser);

				//if( pCollMaterial->IsPockMarkEnabled( pImpact ) )
				//{
				//	if( !(pEDamagee->TypeBits() & ENTITY_BIT_BOT) && !(pEDamagee->TypeBits() & ENTITY_BIT_SHIELD) && !(pEDamagee->TypeBits() & ENTITY_BIT_PROJECTILE)) {
				//		potmark_NewPotmark( &pImpact->ImpactPoint, &pImpact->UnitFaceNormal );
				//	}
				//}

				// Get an empty damage form...
				CDamageForm *pDamageForm = CDamage::GetEmptyDamageFormFromPool();

				if( pDamageForm )
				{
					// Fill out the form...

					pDamageForm->m_nDamageLocale = CDamageForm::DAMAGE_LOCALE_IMPACT;
					pDamageForm->m_nDamageDelivery = CDamageForm::DAMAGE_DELIVERY_ONE_SPECIFIC_ENTITY;
					pDamageForm->m_pDamageProfile = pLaser->m_apDamageProfile[pLaser->m_nUpgradeLevel];
					pDamageForm->m_Damager.pWeapon = pLaser;
					pDamageForm->m_Damager.pBot = pLaser->GetOwner();
					pDamageForm->m_Damager.nDamagerPlayerIndex = pLaser->GetOwner() ? pLaser->GetOwner()->m_nPossessionPlayerIndex : -1;
					pDamageForm->m_pDamageeEntity = pEDamagee;
					pDamageForm->InitTriDataFromCollImpact( pHitWorldMesh, pImpact, &pTracerDef->UnitDir_WS );

					CDamage::SubmitDamageForm( pDamageForm );
				}
			}
		}

		//make an AI impact sound in case any AI are listening
		if( pLaser->m_pOwnerBot->m_nPossessionPlayerIndex > -1 && pLaser->m_fSecsUntilNextSound <= 0.0f)
		{
			AIEnviro_AddSound( pImpact->ImpactPoint, AIEnviro_fLaserImpactAudibleRange, 0.3f, AISOUNDTYPE_WEAPON, 0, pLaser );
			pLaser->m_fSecsUntilNextSound = 0.5f;
		}
	}
}



void CWeaponLaser::KillRumble( void ) {
	FASSERT( IsCreated() );

	fforce_Kill( &m_hForce );
}


void CWeaponLaser::SetItemInst( CItemInst *pItemInst, BOOL bUpdateItemInstAmmoFromWeaponAmmo ) {
	CWeapon::SetItemInst(pItemInst, bUpdateItemInstAmmoFromWeaponAmmo);
	if( pItemInst ) {
		pItemInst->SetAmmoDisplayType(CItemInst::AMMODISPLAY_METER, CItemInst::AMMODISPLAY_METER);
	}
}



void CWeaponLaser::ClassHierarchyAddToWorld( void ) {
	FASSERT( IsCreated() );
	FASSERT( !IsInWorld() );

	CWeapon::ClassHierarchyAddToWorld();

	m_pResourceData->m_pWorldMesh->m_Xfm.BuildFromMtx( m_MtxToWorld, m_fScaleToWorld );
	m_pResourceData->m_pWorldMesh->UpdateTracker();
}


void CWeaponLaser::ClassHierarchyRemoveFromWorld( void ) {
	FASSERT( IsCreated() );
	FASSERT( IsInWorld() );

	CWeapon::ClassHierarchyRemoveFromWorld();

	// Remove the weapon mesh from the world...
	m_pResourceData->m_pWorldMesh->RemoveFromWorld();
}


void CWeaponLaser::ClassHierarchyDrawEnable( BOOL bDrawingHasBeenEnabled ) {
	CWeapon::ClassHierarchyDrawEnable( bDrawingHasBeenEnabled );

//	if( IsInWorld() ) 
	{
		u32 i;

		if( bDrawingHasBeenEnabled ) {
			// Enable drawing of this weapon...

			for( i=0; i<EUK_COUNT_LASER; ++i ) {
				FMATH_CLEARBITMASK( m_aResourceData[i].m_pWorldMesh->m_nFlags, FMESHINST_FLAG_DONT_DRAW );
			}
		} else {
			// Disable drawing of this weapon...

			for( i=0; i<EUK_COUNT_LASER; ++i ) {
				FMATH_SETBITMASK( m_aResourceData[i].m_pWorldMesh->m_nFlags, FMESHINST_FLAG_DONT_DRAW );
			}
		}
	}
}


void CWeaponLaser::ClassHierarchyRelocated( void *pIdentifier ) {
	CWeapon::ClassHierarchyRelocated( pIdentifier );

	if( IsInWorld() ) {
		m_pResourceData->m_pWorldMesh->m_Xfm.BuildFromMtx( m_MtxToWorld, m_fScaleToWorld );
		m_pResourceData->m_pWorldMesh->UpdateTracker();
	}
}


void CWeaponLaser::AppendTrackerSkipList(u32& nTrackerSkipListCount, CFWorldTracker ** apTrackerSkipList) {
	// Add our weapon mesh...
	FASSERT( (nTrackerSkipListCount + 1) <= FWORLD_MAX_SKIPLIST_ENTRIES );
	apTrackerSkipList[nTrackerSkipListCount++] = m_pResourceData->m_pWorldMesh;
}

// Note that ClassHierarchyResetToState() is always called prior to this call.
void CWeaponLaser::ClassHierarchySetUpgradeLevel( u32 nPreviousUpgradeLevel ) {
	FASSERT( !IsTransitionState( CurrentState() ) );

	_ResourceData_t *pOldResourceData = &m_aResourceData[nPreviousUpgradeLevel];
	Info_t *pOldInfo = &m_aaInfo[WEAPON_TYPE_LASER][nPreviousUpgradeLevel];

	// Remove old mesh from world...
	pOldResourceData->m_pWorldMesh->RemoveFromWorld();

	// Set up new level...
	m_pResourceData = &m_aResourceData[ m_nUpgradeLevel ];

	if( IsInWorld() ) {
		m_pResourceData->m_pWorldMesh->m_Xfm = pOldResourceData->m_pWorldMesh->m_Xfm;
		m_pResourceData->m_pWorldMesh->UpdateTracker();
	}

	tracer_SetNewTexture( m_hTracerGroup, &m_aTracerTexInst[m_nUpgradeLevel] );
}



void CWeaponLaser::ComputeMuzzlePoint_WS( CFVec3A *pMuzzlePoint_WS ) const {
	FASSERT( IsCreated() );

	pMuzzlePoint_WS->Mul( m_MtxToWorld.m_vFront, m_aUserProps[m_nUpgradeLevel].fDistFromWeaponOrigToMuzzle ).Add( m_MtxToWorld.m_vPos );
}



// This function is called to let the weapon know what the trigger values are.
// It should be called whether or not the triggers are pressed because this function
// is responsible for firing and reloading of the weapon.
//
// pProjUnitDir_WS must point in the direction that the weapon will fire.
//
// Return value:
//   Bit 0: Trigger #1 fired
//   Bit 1: Trigger #2 fired
u32 CWeaponLaser::TriggerWork( f32 fUnitTriggerVal1, f32 fUnitTriggerVal2, const CFVec3A *pvTargetPos_WS, const CFVec3A *pBuddyFirePos_WS/* = NULL*/ ) {
	FASSERT( IsCreated() );

	m_bFireThisFrame = FALSE;

	if(fUnitTriggerVal1 < 0.25f)
	{
		// Trigger not down...
		m_bRechargeThisFrame = TRUE;
		return(0);
	}

	m_bRechargeThisFrame = FALSE;

	if(CurrentState() != STATE_DEPLOYED)
	{
		// Not in a state to fire...
		return(0);
	}

	u32 uLowerThreshold;
	if((m_nUpgradeLevel == 2) && (!m_bFiredLastFrame))
	{
		uLowerThreshold = 10;
	}
	else
	{
		uLowerThreshold = 0;
	}

	if(m_nClipAmmo <= uLowerThreshold)
	{
		// No rounds in clip...
		return(0);
	}

	if((m_nUpgradeLevel != 2) && (m_fSecondsCountdownTimer > 0.0f))
	{
		// Can't fire another round yet...
		return(0);
	}

	m_vTargetPos_WS.Set( *pvTargetPos_WS );
	if ( m_pOwnerBot && m_pOwnerBot->m_nPossessionPlayerIndex >= 0 )
	{
		m_pOwnerBot->FocusHumanTargetPoint_WS( &m_vTargetPos_WS, this );
	}

	// We passed all the tests, let's go ahead and fire off a round.
	m_bFireThisFrame = TRUE;
	m_pvecBuddyFirePos_WS = pBuddyFirePos_WS;

	return(1);
}


f32 CWeaponLaser::GetProjectileSpeed(void) const
{
	return m_aoTracerDef[m_nUpgradeLevel].fSpeed_WS;
}



static void _TrackPlayerLaser(void* pUserData, const CFVec3A& NewPos_WS, BOOL bDied)
{
	CWeaponLaser* pLaser = (CWeaponLaser*) pUserData;

	if (bDied)
	{
//		pLaser->m_uAISoundHandle = 0;
	}
	else
	{
		if( pLaser->m_uAISoundHandle &&
			!AIEnviro_ModifySound( pLaser->m_uAISoundHandle,  NewPos_WS, AIEnviro_fProjectileVisualRadius, 0.1f, AISOUNDTYPE_PROJECTILE, pLaser->GetOwner()) )
		{
			pLaser->m_uAISoundHandle = 0;
		}
	}

}
// Called once per frame to update animations, timers, etc.
void CWeaponLaser::ClassHierarchyWork( void ) {
	// Call our parent. It might need to do some work...
	CWeapon::ClassHierarchyWork();

	// Exit if we don't have any work to do...
	if( !IsOurWorkBitSet() ) {
		return;
	}

	static const f32 _fPerturbFactor = 0.01f;

	if(m_bFireThisFrame)
	{
		//////////////////////////////////////////////////////////////////////
		// Do the effects for the firing.
		BOOL bPlayForce = FALSE;
		CFVec3A vecPerturb;
		CFVec3A vFireUnitDir;
		CFVec3A vecMuzzlePoint;

		
		//vFireUnitDir.Sub( m_vTargetPos_WS, vecMuzzlePoint );
		//f32 fMag2 = vFireUnitDir.MagSq();
		//if( fMag2 < 0.001f ) {
		//	// too close
		//	vFireUnitDir = m_MtxToWorld.m_vFront;
		//}
		//
		//vFireUnitDir.Mul( fmath_InvSqrt( fMag2 ) );

		ComputeMuzzlePoint_WS(&vecMuzzlePoint);
		ComputeFireUnitDir( &vFireUnitDir, &vecMuzzlePoint, &m_MtxToWorld.m_vFront, &m_vTargetPos_WS, FALSE );

		vecPerturb.Set(fmath_RandomFloatRange(-_fPerturbFactor, _fPerturbFactor), fmath_RandomFloatRange(-_fPerturbFactor, _fPerturbFactor), fmath_RandomFloatRange(-_fPerturbFactor, _fPerturbFactor));
		vFireUnitDir.Add(vecPerturb);
		vFireUnitDir.Unitize();


		switch(m_nUpgradeLevel)
		{
			case 2:
			{
				if((m_nClipAmmo >= _uFizzleThreshhold) || (fmath_RandomChance(1.0f - (f32)(m_nClipAmmo) * (1.0f / (f32)(_uFizzleThreshhold)))))
				{
					m_apL3_LaserBeam[0]->SetStartPosAndDir(vecMuzzlePoint, vFireUnitDir, this, m_apDamageProfile[2]);

					if( IsDrawEnabled() ) {
						CMuzzleFlash::AddFlash_Card3D(m_ahMuzzleFlashGroup[MUZZLEFLASH_TYPE_LASER_RED], vecMuzzlePoint, m_aUserProps[2].fMuzzleWidth, m_aUserProps[2].fMuzzleHeight, 0.5f * (f32)(FLoop_nTotalLoopTicks) * FLoop_fSecsPerTick);
						CMuzzleFlash::AddFlash_Card3D(m_ahMuzzleFlashGroup[MUZZLEFLASH_TYPE_LASER_RED], vecMuzzlePoint, m_aUserProps[2].fMuzzleWidth, m_aUserProps[2].fMuzzleHeight, -0.4f * (f32)(FLoop_nTotalLoopTicks) * FLoop_fSecsPerTick);
					}

					if(m_pvecBuddyFirePos_WS != NULL)
					{
						m_apL3_LaserBeam[1]->SetStartPosAndDir(*m_pvecBuddyFirePos_WS, vFireUnitDir, this, m_apDamageProfile[2]);

						if( IsDrawEnabled() ) {
							CMuzzleFlash::AddFlash_Card3D(m_ahMuzzleFlashGroup[MUZZLEFLASH_TYPE_LASER_RED], *m_pvecBuddyFirePos_WS, m_aUserProps[2].fMuzzleWidth, m_aUserProps[2].fMuzzleHeight, 0.5f * (f32)(FLoop_nTotalLoopTicks) * FLoop_fSecsPerTick);
							CMuzzleFlash::AddFlash_Card3D(m_ahMuzzleFlashGroup[MUZZLEFLASH_TYPE_LASER_RED], *m_pvecBuddyFirePos_WS, m_aUserProps[2].fMuzzleWidth, m_aUserProps[2].fMuzzleHeight, -0.4f * (f32)(FLoop_nTotalLoopTicks) * FLoop_fSecsPerTick);
						}
					}

					if ( !m_pSoundEmitter )
					{
						m_pSoundEmitter = AllocAndPlaySound( m_aUserProps[m_nUpgradeLevel].pSoundGroupFire, 1.0f, 1.0f, m_aUserProps[m_nUpgradeLevel].fMaxLiveRange, &vecMuzzlePoint );
					}

					if (GetOwner() && GetOwner()->m_nPossessionPlayerIndex > -1)
					{
						AIEnviro_BoostPlayerSoundTo(GetOwner()->m_nPossessionPlayerIndex, 30.0f);
					}

					bPlayForce = TRUE;
				}
				else if ( m_pSoundEmitter )
				{
					m_pSoundEmitter->Destroy();
					m_pSoundEmitter = NULL;
				}
				break;

			}
			case 0:
			case 1:
			case 3:
			default:
			{
				m_aoTracerDef[m_nUpgradeLevel].pUser = this;
				m_aoTracerDef[m_nUpgradeLevel].ColorRGBA.OpaqueWhite();
				m_aoTracerDef[m_nUpgradeLevel].UnitDir_WS = vFireUnitDir;
				m_aoTracerDef[m_nUpgradeLevel].TailPos_WS = vecMuzzlePoint;
//				m_aoTracerDef[m_nUpgradeLevel].ppCollSkipTrackers = &m_pOwnerBot->m_pWorldMesh;

				CFCamera *pCamera = fcamera_GetCameraByIndex(CPlayer::m_pCurrent->m_nPlayerIndex);

				if(m_nUpgradeLevel == 1)
				{
					if( IsDrawEnabled() ) {
						CMuzzleFlash::AddFlash_Card3D(m_ahMuzzleFlashGroup[MUZZLEFLASH_TYPE_LASER_YELLOW], vecMuzzlePoint, m_aUserProps[1].fMuzzleWidth, m_aUserProps[1].fMuzzleHeight, 0.5f * (f32)(FLoop_nTotalLoopTicks) * FLoop_fSecsPerTick);
					}
				}

				ConstructDamagerData();
				if (tracer_NewTracer(m_hTracerGroup, &m_aoTracerDef[m_nUpgradeLevel], 0.2f, FALSE, FALSE, &CDamageForm::m_TempDamager))
				{

					if (m_pOwnerBot->m_nPossessionPlayerIndex > -1)
					{
						if( !m_uAISoundHandle || !AIEnviro_SoundHandleToPtr(m_uAISoundHandle)) {
							m_uAISoundHandle = AIEnviro_AddSound( vecMuzzlePoint, AIEnviro_fProjectileVisualRadius, 0.1f, AISOUNDTYPE_PROJECTILE, AISOUNDCTRL_VISIBLE_ENTITY, GetOwner());
						}
						tracer_AddExtraParamsToLastTracer(_TrackPlayerLaser, (void*) this);
					}
				
				}
				if(m_pvecBuddyFirePos_WS != NULL)
				{
					m_aoTracerDef[m_nUpgradeLevel].UnitDir_WS = vFireUnitDir;
					m_aoTracerDef[m_nUpgradeLevel].TailPos_WS = *m_pvecBuddyFirePos_WS;

					ConstructDamagerData();
					tracer_NewTracer(m_hTracerGroup, &m_aoTracerDef[m_nUpgradeLevel], 0.2f, FALSE, FALSE, &CDamageForm::m_TempDamager);
				}

				// Sound group volume/radius come from the group definition; the
				// original per-owner multipliers (0.75 2D, 0.6 @ 450 3D) are kept.
				if ( IsOwnedByPlayer() )
				{
					PlaySound( m_aUserProps[m_nUpgradeLevel].pSoundGroupFire, 0.75f, 1.0f, -1.0f, &vecMuzzlePoint );
				}
				else
				{
					PlaySound( m_aUserProps[m_nUpgradeLevel].pSoundGroupFire, 0.6f, 1.0f, 450.0f, &vecMuzzlePoint );
				}

				if (GetOwner() && GetOwner()->m_nPossessionPlayerIndex > -1)
				{
					AIEnviro_BoostPlayerSoundTo(GetOwner()->m_nPossessionPlayerIndex, 30.0f);
				}
	
				bPlayForce = TRUE;

				break;
			}
		}

		//
		//////////////////////////////////////////////////////////////////////

		//////////////////////////////////////////////////////////////////////
		// Force feedback effects.
		if(bPlayForce && IsOwnedByPlayer())
		{
			// Human player...
			fforce_Kill(&m_hForce);
			fforce_Play(Player_aPlayer[GetOwner()->m_nPossessionPlayerIndex].m_nControllerIndex, FFORCE_EFFECT_LIGHT_PULSE, &m_hForce);
		}
		//
		//////////////////////////////////////////////////////////////////////

		//////////////////////////////////////////////////////////////////////
		// Update timer variables and do any appropriate energy depletion.
		switch(m_nUpgradeLevel)
		{
			case 2:
			{
				// See if 
				m_L3_fDrainCntDn -= FLoop_fPreviousLoopSecs;
				while(m_L3_fDrainCntDn <= 0.0f)
				{
					// JUSTIN: Have this come from the CSV file.
					m_L3_fDrainCntDn += m_aUserProps[m_nUpgradeLevel].fOORoundsPerSec;
					RemoveFromClip(1);
				}
				break;
			}
			case 0:
			case 1:
			case 3:
			default:
			{
				// Set timer until the next round is ready...
				m_fSecondsCountdownTimer += m_aUserProps[m_nUpgradeLevel].fOORoundsPerSec;
				RemoveFromClip(1);
				break;
			}
		}
		//
		//////////////////////////////////////////////////////////////////////

		m_bFiredLastFrame = TRUE;
	}
	else
	{
		m_bFiredLastFrame = FALSE;

		if ( m_pSoundEmitter )
		{
			m_pSoundEmitter->Destroy();
			m_pSoundEmitter = NULL;
		}
	}

	if(m_bRechargeThisFrame)
	{
		// Replenish the energy.
		m_fRechargeCntDn -= FLoop_fPreviousLoopSecs;

		// A recharge interval of zero never advances the countdown, so this
		// loop would spin forever. It reads zero whenever this weapon's user
		// properties failed to load - which is the case while w_laser.csv is
		// still ahead of this build - and would do the same if the value were
		// ever authored as zero.
		f32 fRechargeInterval = m_aUserProps[m_nUpgradeLevel].fOORechargeRate;	// JUSTIN: Get this from a CSV.

		if(fRechargeInterval > 0.0f)
		{
			while(m_fRechargeCntDn <= 0.0f)
			{
				m_fRechargeCntDn += fRechargeInterval;
				SetClipAmmo(GetClipAmmo() + 1);
			}
		}
		else
		{
			m_fRechargeCntDn = 0.0f;
		}
	}

	if(m_fSecondsCountdownTimer > 0.0f)
	{
		m_fSecondsCountdownTimer -= FLoop_fPreviousLoopSecs;
	}

	// Do EUK-level-specific work...
	switch( m_nUpgradeLevel )
	{
	case 0:
		break;
	case 1:
		break;
	case 2:
		break;
	case 3:
		break;
	default:
		break;
	}
}


// Switches immediately to state CWeapon::CurrentState().
void CWeaponLaser::ClassHierarchyResetToState( void ) {
	CWeapon::ClassHierarchyResetToState();

	m_fSecondsCountdownTimer = 0.0f;
	m_L3_fDrainCntDn = 0.0f;
	m_fRechargeCntDn = 0.0f;
	m_bFiredLastFrame = FALSE;
}



void CWeaponLaser::NotifyAmmoMightHaveChanged( void ) {

}


