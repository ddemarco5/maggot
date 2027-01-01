//////////////////////////////////////////////////////////////////////////////////////
// fmodules.cpp - Starts and stops the modules of the engine.
//
// Author: Steve Ranck     
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2000
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 09/30/00 Ranck       Created.
//////////////////////////////////////////////////////////////////////////////////////

// PC port: this was the first half of dx/fdx8.cpp, which keeps the state of Direct3D. The modules
// of the renderer are started by the renderer (frenderback.h).
//////////////////////////////////////////////////////////////////////////////////////

#include "fang.h"

#include "fmodules.h"

#if FANG_PLATFORM_XB
	#include "dx/fdx8.h"
#endif

#include "floop.h"
#include "ftex.h"
#include "fvid.h"
#include "fxfm.h"
#include "frenderback.h"
#include "fsysinfo.h"
#include "fmath.h"
#include "fperf.h"
#include "fres.h"
#include "fresload.h"
#include "fcolor.h"
#include "fcpu.h"
#include "ftimer.h"
#include "fboxfilter.h"
#include "fviewport.h"
#include "frenderer.h"
#include "fdraw.h"
#include "fmesh.h"
#include "fworld.h"
#include "fanim.h"
#include "fcamanim.h"
#include "ftext.h"
#include "ffile.h"
#include "fcoll.h"
#include "fpad.h"
#include "fpadio.h"
//#include "fdev.h"
#include "fshadow.h"
#include "fsound.h"
#include "faudio.h"
#include "fstorage.h"
#include "FScriptSystem.h"
#include "FMotionObj.h"
#include "fforce.h"
#include "fcamera.h"
#include "fstringtable.h"
#include "fgamedata.h"
#include "fsndfx.h"
#include "fparticle.h"
#include "fRenderSort.h"
#include "famem.h"
#include "fwire.h"
#include "fverlet.h"
#include "smoketrail.h"
#include "fdebris.h"
#include "fmovie2.h"
#include "fliquid.h"
#include "fexception.h"
#include "fvtxpool.h"
#include "fexplosion.h"
#include "FCheckPoint.h"
#include "falignedpool.h"
#include "flightpool.h"
#include "flightgroup.h"
#include "fdatastreaming.h"
#include "fdecal.h"

// !!Nate
#if !defined(_FANGDEF_PRODUCTION_BUILD) && defined(_FANGDEF_PLATFORM_XB)
#include "fserver.h"
#endif


typedef BOOL _ModuleStartupFcn( void );
typedef void _ModuleShutdownFcn( void );


static BOOL _bStartedUp;


static const struct {
	_ModuleStartupFcn *pFcnStartup;
	_ModuleShutdownFcn *pFcnShutdown;
} _aModuleArray[] = {
	// IMPORTANT: These are in a very specific order. Rearrange at your own risk!

	fres_ModuleStartup,				fres_ModuleShutdown,
	famem_ModuleStartup,			famem_ModuleShutdown,
	CFStringTable::ModuleStartup,	CFStringTable::ModuleShutdown,
	smoketrail_InitSystem,			smoketrail_UninitSystem,
	CFDebrisDef::ModuleStartup,		CFDebrisDef::ModuleShutdown,
	CFDebrisMeshSet::ModuleStartup,	CFDebrisMeshSet::ModuleShutdown,
	CFDebrisGroup::ModuleStartup,	CFDebrisGroup::ModuleShutdown,
	fsysinfo_ModuleStartup,			fsysinfo_ModuleShutdown,
	fmath_ModuleStartup,			fmath_ModuleShutdown,
	fboxfilter_ModuleStartup,		fboxfilter_ModuleShutdown,
	fcpu_ModuleStartup,				fcpu_ModuleShutdown,
	ftimer_ModuleStartup,			ftimer_ModuleShutdown,
	ffile_ModuleStartup,			ffile_ModuleShutdown,
	fresload_ModuleStartup,			fresload_ModuleShutdown,
	CFSoundGroup::ModuleStartup,	CFSoundGroup::ModuleShutdown,
	fgamedata_ModuleStartup,		fgamedata_ModuleShutdown,
	faudio_ModuleStartup,			faudio_ModuleShutdown,
	fvid_ModuleStartup,				fvid_ModuleShutdown,
	fperf_ModuleStartup,			fperf_ModuleShutdown,
	fcolor_ModuleStartup,			fcolor_ModuleShutdown,
	ftex_ModuleStartup,				ftex_ModuleShutdown,
	fviewport_ModuleStartup,		fviewport_ModuleShutdown,
	frenderer_ModuleStartup,		frenderer_ModuleShutdown,
	fxfm_ModuleStartup,				fxfm_ModuleShutdown,
	fdraw_ModuleStartup,			fdraw_ModuleShutdown,
	fvtxpool_ModuleStartup,			fvtxpool_ModuleShutdown,
	fmesh_ModuleStartup,			fmesh_ModuleShutdown,
	frenderback_ModuleStartup,		frenderback_ModuleShutdown,	// PC port: the renderer's own modules
	fworld_ModuleStartup,			fworld_ModuleShutdown,
	CFLightPool::ModuleStartup,		CFLightPool::ModuleShutdown,
	CFLightGroupMgr::ModuleStartup,	CFLightGroupMgr::ModuleShutdown,
	fanim_ModuleStartup,			fanim_ModuleShutdown,
	fcamanim_ModuleStartup,			fcamanim_ModuleShutdown,
	fcoll_ModuleStartup,			fcoll_ModuleShutdown,
//	fdev_ModuleStartup,				fdev_ModuleShutdown,
	floop_ModuleStartup,			floop_ModuleShutdown,
	fpad_ModuleStartup,				fpad_ModuleShutdown,
	fpadio_ModuleStartup,			fpadio_ModuleShutdown,
	fforce_ModuleStartup,			fforce_ModuleShutdown,
	fmovie2_ModuleStartup,			fmovie2_ModuleShutdown,
	//Shadow stuff here.
	fshadow_ModuleStartup,			fshadow_ModuleShutdown,
	ftext_ModuleStartup,			ftext_ModuleShutdown,
	CFStreamMgr::ModuleStartup,		CFStreamMgr::ModuleShutdown,
	fexception_ModuleStartup,		fexception_ModuleShutdown,
	fstorage_ModuleStartup,			fstorage_ModuleShutdown,
	CFScriptSystem::ModuleStartup,	CFScriptSystem::ModuleShutdown,
//	CFScalarObj::ModuleStartup,		CFScalarObj::ModuleShutdown,
	CFMotionObj::ModuleStartup,		CFMotionObj::ModuleShutdown,
	fcamera_ModuleStartup,			fcamera_ModuleShutdown,
	fsndfx_ModuleStartup,			fsndfx_ModuleShutdown,
	fparticle_ModuleStartup,		fparticle_ModuleShutdown,
	frs_ModuleStartup,				frs_ModuleShutdown,
	CFWire::ModuleStartup,			CFWire::ModuleShutdown,
	CFVerlet::ModuleStartup,		CFVerlet::ModuleShutdown,
	fliquid_ModuleStartup,			fliquid_ModuleShutdown,
	fexplosion_ModuleStartup,		fexplosion_ModuleShutdown,
	CFDecal::ModuleStartup,			CFDecal::ModuleShutdown,
	CFCheckPoint::ModuleStartup,	CFCheckPoint::ModuleShutdown,
	falignedpool_ModuleStartup,		falignedpool_ModuleShutdown,

// !!Nate
#if !defined(_FANGDEF_PRODUCTION_BUILD) && defined(_FANGDEF_PLATFORM_XB)
	fserver_ModuleStartup,			fserver_ModuleShutdown,
#endif

	NULL,							NULL
};


BOOL fmodules_Startup( void ) {
	s32 i;

	FASSERT( !_bStartedUp );

#if FANG_PLATFORM_XB
	////
	//
	XDEVICE_PREALLOC_TYPE aoInitDeviceType[] =
	{
		{ XDEVICE_TYPE_GAMEPAD,			FPADIO_MAX_DEVICES },
		{ XDEVICE_TYPE_MEMORY_UNIT,		8 }
	};
	XInitDevices( sizeof( aoInitDeviceType ) / sizeof( XDEVICE_PREALLOC_TYPE ), aoInitDeviceType );
// Normaly we should wait for the devices to become available before continuing.
// Sleep( 500 );
	//
	////
#endif

	for( i=0; _aModuleArray[i].pFcnStartup; i++ ) {
		if( _aModuleArray[i].pFcnStartup() == FALSE ) {
			for( i--; i >= 0; i-- ) {
				_aModuleArray[i].pFcnShutdown();
			}
			return FALSE;
		}
	}

	_bStartedUp = TRUE;

	return TRUE;
}

void fmodules_Shutdown( void ) {
	s32 i;

	FASSERT( _bStartedUp );

	for( i=0; _aModuleArray[i].pFcnStartup; i++ );

	for( i--; i>=0; i-- ) {
		_aModuleArray[i].pFcnShutdown();
	}

	_bStartedUp = FALSE;
}
