//////////////////////////////////////////////////////////////////////////////////////
// MAScriptTypes.h - Mettle Arms script functions.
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
// Date		Who			Description
// --------	----------	--------------------------------------------------------------
// 05/01/02	Link		Created.
//////////////////////////////////////////////////////////////////////////////////////
#ifndef _MASCRIPTTYPES_H_
#define _MASCRIPTTYPES_H_ 1

#include "fang.h"
#include "fres.h"
#include "fCamAnim.h"
#include "amx.h"

#define NUM_MA_ETIMERS 10

class CMeshEntity;
class CCamManualInfo;
class CCamCutsceneInfo;
class CFAnimInst;
class CBot;
class CEntityControl;
class CESpline;

extern AMX_NATIVE_INFO MAScriptTypes_aMAEventNatives[];

class CMAScriptTypes
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();
};

class CMAST_EntityWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL E_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_FindInWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_FindOutWorld(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_IsValid(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsNamed(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsBot(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsDoor(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsMesh(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsSwitch(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_EnableTripwire(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_AddToWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_RemoveFromWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsInWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsTargetable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsHittable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsActionable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsTripwire(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetNormHealth(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_GetNormHealth(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetTargetable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SnapToE(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_SetExplodArmor(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetFlameArmor(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetBulletArmor(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_GetPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_TouchOfDeath(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetDamageable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsDamageable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_Blast(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL E_DistanceBetween(AMX *pAMX, const cell *aParams);
};
const u32 CMAST_CMeshEntityWrapper_uMaxPoolSize = 100;


class CMAST_AlarmNetWrapper
{
public:
	static cell AMX_NATIVE_CALL E_AlarmNetFind(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_TurnOnAlarmNet(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_TurnOffAlarmNet(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_IsAlarmNetOn(AMX *pAMX, const cell *aParams);
};


class CMAST_SpawnSysWrapper
{
public:
	static cell AMX_NATIVE_CALL E_SpawnNetFind(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_TurnOnSpawnNet(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_TurnOffSpawnNet(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_GetSpawnNetDefCon(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL E_SetSpawnNetDefCon(AMX *pAMX, const cell *aParams);
};


class CMAST_MeshEntityWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL ME_Acquire(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_Release(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_IsValid(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_AddToWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_RemoveFromWorld(AMX *pAMX, const cell *aParams);
	// This init takes only a mesh as a parameter.
	static cell AMX_NATIVE_CALL ME_Init1(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_Init2(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_AnimSelect(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_SetAnimSpeed(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_GetAnimSpeed(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_SetAnimClamp(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_EnableAnim(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_GetUnitAnimPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_GetAnimPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_SetUnitAnimPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_SetAnimPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL ME_SetAlwaysWork(AMX *pAMX, const cell *aParams);

private:
	static u32 m_uNumAcquired;
	static CMeshEntity **m_papPool;	
//	static s32 m_nNextInPool;
//	static CMeshEntity *m_aPool;
};

class CMAST_BotWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static void Work();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL Bot_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsValid(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_AddToWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_RemoveFromWorld(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_GetPlayer(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsDeadOrDying(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsDead(AMX *pAMX, const cell *aParams);

	//
	// AI functions
	//
	static cell AMX_NATIVE_CALL Bot_JobWait(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_JobWaitAndLook(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_JobWander(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_JobPatrol(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_GoalGotoPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_GotoE(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_GotoEO(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_Attack(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_FacePt(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_FaceE(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_FacePlayer(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_LoadTalk(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_Talk(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Bot_FollowLeader(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_SetBaseSpeed(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_ClrAttackSpecs(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_SetAttackSpecs( AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_TurnOnPercep(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_TurnOffPercep(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_UsePercep(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IgnorePercep(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsPercepOn(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsPercepInUse(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Ai_EnableUnarmedPlayerRule(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Ai_DisableUnarmedPlayerRule(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Ai_IsUnarmedPlayerRuleEnabled(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Ai_CountEnemiesNear(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Ai_CountFriendsNear(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_CanSeeBot(AMX *pAMX, const cell *aParams);

	//
	//  functions
	//
	static cell AMX_NATIVE_CALL Bot_GetAnimPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_FreezePlayer(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_UnfreezePlayer(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Bot_AttachAnim(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_DetachAnim(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_MaskUBody(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_MaskLBody(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Bot_LoadAnim(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_PlayAnim(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Bot_TurnAround( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL Bot_IsTurnedAround( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL Bot_SpotLightOn( AMX *pAMX, const cell *aParams );

	static cell AMX_NATIVE_CALL Bot_ZomStartForming( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL Bot_ZomFloatPieces( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL Bot_ZomCollapse( AMX *pAMX, const cell *aParams );

	static cell AMX_NATIVE_CALL Bot_PossessExit( AMX *pAMX, const cell *aParams );

	static cell AMX_NATIVE_CALL BotBlink_Acquire(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL BotBlink_Release(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL BotBlink_Init1(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL BotBlink_AbortScope(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL BotGlitch_FallDown(AMX *pAMX, const cell *aParams);

private:
	static CFAnimInst *m_pAnimInst;
	static BOOL m_bIsAnimating;
	static CBot *m_pbotAnimating;
	static CEntityControl *m_pBotControls; 
};

class CMAST_BTIWrapper
{
public:
	static cell AMX_NATIVE_CALL BTI_AcquireBTI( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_ReleaseBTI( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_InitBTI( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_PlayBTI( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_IsBTIPlaying( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_SetAudio2D( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_SetAudioRadius( AMX *pAMX, const cell *aParams );
	static cell AMX_NATIVE_CALL BTI_DuckAudWhenPlay( AMX *pAMX, const cell *aParams );
};

class CMAST_DoorWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL Door_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_IsValid(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_GotoPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_GetUnitPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_GetUnitPosMap(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_SetLock(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Door_SnapToPos(AMX *pAMX, const cell *aParams);
};


class CMAST_Vec3ObjWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL FV3Points1_Init1(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL FV3Points2_Init1(AMX *pAMX, const cell *aParams);
};

class CMAST_QuatObjWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL FQuatSLERP_Init1(AMX *pAMX, const cell *aParams);
};

//This is a spline based wrapper system
class CMAST_CamWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	static cell AMX_NATIVE_CALL Cam_Init(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Cam_Activate(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Cam_Deactivate(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Cam_Shake(AMX *pAMX, const cell *aParams);

private:
	static CCamManualInfo *m_pCamInfo;
	static BOOL m_bCamInitted;
};


//This is a max exported based wrapper system
class CMAST_CamAnimWrapper
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();
	static void Work();

	static cell AMX_NATIVE_CALL CamAnim_GetHandle(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL CamAnim_Start(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL CamAnim_StartEx(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL CamAnim_StartEx2(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL CamAnim_End(AMX *pAMX, const cell *aParams);
//	static cell AMX_NATIVE_CALL CamAnim_Shake(AMX *pAMX, const cell *aParams);

private:
	static void CamAnim_EndCutscene();
	static void CamAnim_Start( CFCamAnimInst* pCamAnimInst, BOOL bLetterBoxImmediate, BOOL bDisableAIAttackMode );

	static CCamCutsceneInfo *m_pCamInfo;
};

// TIMER CLASS
typedef struct {
	u16 uTimerStats;	
	u16 uTriggerCount; //number of times this timer has triggered an event. 
	f32 fTimer;
} CMAST_ETimer_t;

class CMAST_Timer
{
public:
	static BOOL InitLevel();
	static void UninitLevel();
	static void Work();

	static void CheckPointSave( void );
	static void CheckPointRestore( void );

	static cell AMX_NATIVE_CALL Timer_Set(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Timer_IsDone(AMX *pAMX, const cell *aParams);
	//new functions for multiple event driver timers
	static cell AMX_NATIVE_CALL Timer_AcquireETimer( AMX *pAMX, const cell *aparams );
	static cell AMX_NATIVE_CALL Timer_ReleaseETimer( AMX *pAMX, const cell *aparams );
	static cell AMX_NATIVE_CALL Timer_SetETimer( AMX *pAMX, const cell *aparams );
	static cell AMX_NATIVE_CALL Timer_ShowIcon( AMX *pAMX, const cell *aparams );
	static cell AMX_NATIVE_CALL Timer_HideIcon( AMX *pAMX, const cell *aparams );
	
private:

	enum {
		_ETIMER_FLAGS_ACQUIRED				= 0x0001,	// The ETimer is acquired by the scripts.
		_ETIMER_FLAGS_ACTIVE				= 0x0002,	// The ETimer is currently active (timing)
		_ETIMER_FLAGS_NONE					= 0x0000
	};


	static f32 m_fTimer;
	static CMAST_ETimer_t m_ETimers[NUM_MA_ETIMERS];
	static u32 m_nTimerEvent;
	static CMAST_ETimer_t *m_pIconTimer;

};

class CMAST_Hud
{
public:
	static BOOL InitSystem();
	static void UninitSystem();

	static cell AMX_NATIVE_CALL HUD_StartCAMsg(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL HUD_RadioStartBank(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL HUD_RadioStartStrm(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL HUD_RadioStop(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL HUD_RadioIsPlaying(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL HUD_SetMissionText(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL HUD_GetMissionIndex(AMX *pAMX, const cell *aParams);

private:
};

class CMAST_GoodieBag
{
public:
	static BOOL InitSystem();
	static void UninitSystem();
	static BOOL InitLevel();
	static void UninitLevel();

	// GI stands for goodie instance.
	// These operate on the goodie bag as a whole.
	static cell AMX_NATIVE_CALL GB_GetNumGIs(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_GetProb(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_SetProb(AMX *pAMX, const cell *aParams);

	// These operate on specific goodie instances.
	static cell AMX_NATIVE_CALL GB_GetGoodieType(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_SetGoodieType(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_GetGoodieQuant1(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_SetGoodieQuant1(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_GetGoodieQuant2(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_SetGoodieQuant2(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_GetGoodieProb(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL GB_SetGoodieProb(AMX *pAMX, const cell *aParams);
};

class CMAST_Music
{
public:
	static cell AMX_NATIVE_CALL Music_Play(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Music_PlayEx(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Music_PlayDefault(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Music_PlayDefaultEx(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Music_Stop(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL StreamingSfx_Play(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL StreamingSfx_PlayEx(AMX *pAMX, const cell *aParams);	
	
	static cell AMX_NATIVE_CALL Speech_Play(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Speech_Stop(AMX *pAMX, const cell *aParams);	
};

//These functions operate on an entity, so I would think they should reside 
//in the entity wrapper class.  However, this wrapper already existed for
//the ambient audio play and stop functions, so I'll put the rest of the 
//audio functions in here as well, even though they operate on an entity.
class CMAST_Audio
{
public:
	static cell AMX_NATIVE_CALL Audio_GetSFXHandle(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_SetAmbientSFX(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_GetAmbientSFX(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_SetAmbientVol(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_GetAmbientVol(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_SetAmbientRad(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_GetAmbientRad(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_PlayAmbient(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_StopAmbient(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_Play2DSound(AMX *pAMX, const cell *aParams);
};


class CMAST_Movie
{
public:
	static cell AMX_NATIVE_CALL Movie_GetHandle(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Movie_Play(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Movie_PlayEx(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Movie_Stop(AMX *pAMX, const cell *aParams);
};


class CMAST_Particle
{
public:
	static cell AMX_NATIVE_CALL Particle_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Particle_Start(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Particle_Stop(AMX *pAMX, const cell *aParams);
};

class CMAST_Checkpoint
{
public:
	static cell AMX_NATIVE_CALL Checkpoint_Save(AMX *pAMX, const cell *aParams);
};

#if 0
class CMAST_DestructEntityWrapper
{
public:
	static cell AMX_NATIVE_CALL DE_StartDestruct(AMX *pAMX, const cell *aParams);
};
#endif

class CMAST_GameWrapper
{
public:
	static cell AMX_NATIVE_CALL Game_BeginCutScene(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Game_EndCutScene(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Game_WinLevel(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Game_DoPauseMode(AMX *pAMX, const cell *aParams);
};

class CMAST_TackWrapper
{
public:
	static cell AMX_NATIVE_CALL Tack_Find(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Tack_GetHealth(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_SetHealth(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Tack_SetArmorProf(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Tack_Enable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_Remove(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_ToEntityStat(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_ToEntityDyn(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_ToPos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_SetRange(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Tack_IsEnabled(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_GetRangeMin(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_GetRangeMax(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Tack_GetSnapped2Me(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Tack_GetPhysEntity(AMX *pAMX, const cell *aParams);
};

class CMAST_PhysWrapper
{
public:
	static cell AMX_NATIVE_CALL Phys_Reset(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_Freeze(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_Kickstart(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_Sleep(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_SetDampening(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_SetPrimeSecs(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_SetGravity(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Phys_IsFrozen(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_IsSleeping(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_GetDampening(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_GetPrimeSecs(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_GetGravity(AMX *pAMX, const cell *aParams);

	static cell AMX_NATIVE_CALL Phys_GetTackCount(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Phys_GetTack(AMX *pAMX, const cell *aParams);
};


class CMAST_SplineActorWrapper
{
public:
	//Spline Actor support functions -- These work on all Spline Actor types
	static cell AMX_NATIVE_CALL SActor_Init(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_SetTimePos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_GetTimePos(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_Reset(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_Start(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_Stop(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL SActor_IsDone(AMX *pAMX, const cell *aParams);
	//GSActor (General Spline Actor) specific functions
	static cell AMX_NATIVE_CALL GSActor_Acquire(AMX *pAMX, const cell *aParams);
	//HSActor (Horizontal Spline Actor) specific functions
	static cell AMX_NATIVE_CALL HSActor_Acquire(AMX *pAMX, const cell *aParams);
	//SSActor (Swinging Spline Actor) specific functions
	static cell AMX_NATIVE_CALL SSActor_Acquire(AMX *pAMX, const cell *aParams);
	//SOSActor (Static Orientation Spline Actor) specific functions
	static cell AMX_NATIVE_CALL SOSActor_Acquire(AMX *pAMX, const cell *aParams);
};

class CMAST_BarterWrapper
{
public:
	static cell AMX_NATIVE_CALL Barter_MoveToPoint(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Barter_Remove(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Barter_SetAttract(AMX *pAMX, const cell *aParams);	
};

class CMAST_VehicleWrapper
{
public:
	static cell AMX_NATIVE_CALL Vehicle_SetPath(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_ClearPath(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_SetPlayer(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_PlayerDrive(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_Driveable(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_MaxSpeed(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_PlayerGun(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_EjectDriver(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_EjectGunner(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_GetSpeed(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_DriverExit(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Vehicle_GunnerExit(AMX *pAMX, const cell *aParams);	
};

class CMAST_FXWrapper
{
public:
	static cell AMX_NATIVE_CALL FX_Explosion_Find(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL FX_Explosion(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL FX_StompRing(AMX *pAMX, const cell *aParams);		// PC port
};

// PC port: natives retail's scripts call that this source never had. Without
// them the interpreter called a null pointer (now Canine reports it, see fscriptvm.cpp); the list came
// from port/xbevocab/scriptnatives.pl. Their signatures are not in the source,
// so each one reads what it can and is written to do nothing harmful if a
// script passes something else.
class CMAST_PCPort
{
public:
	static cell AMX_NATIVE_CALL Console_Enable(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Checkpoint_Save2(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsPosessed(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_IsRecruited(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Bot_Recruit(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Audio_Play2DSoundEx(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Misc_GetDifficulty(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Misc_GetValue(AMX *pAMX, const cell *aParams);
	static cell AMX_NATIVE_CALL Misc_SetValue(AMX *pAMX, const cell *aParams);
	static void ResetValues( void );	// called when a level starts
	static void CheckPointSave( void );
	static void CheckPointRestore( void );
};

class CMAST_GoodieWrapper
{
public:
	static cell AMX_NATIVE_CALL G_GiveToGlitch(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL G_NotifyGoodieUsed(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL G_IsInInventory(AMX *pAMX, const cell *aParams);	
};

class CMAST_DebrisWrapper
{
public:
	static cell AMX_NATIVE_CALL Deb_RumbleShake(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Deb_GetRumbleShake(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Deb_SetAutoShake(AMX *pAMX, const cell *aParams);	
	static cell AMX_NATIVE_CALL Deb_Shake(AMX *pAMX, const cell *aParams);	
};

#endif
