//////////////////////////////////////////////////////////////////////////////////////
// FScriptInst.cpp - Script Instance Class for Mettle Arms.
//
// Author: Justin Link
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2001
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 10/24/01 Link		Created.
//////////////////////////////////////////////////////////////////////////////////////


//#include <stdlib.h>			// For malloc()/free().
//#include <string.h>			// For memset().
#include "fclib.h"
#include "FScriptInst.h"
#include "FScriptSystem.h"

// =============================================================================================================
// Private definitions:
// =============================================================================================================

// =============================================================================================================
// Public variables:
// =============================================================================================================

// PC port: the interpreter calls this when a script asks for a native nothing
// registered - it used to call the null pointer and take the game down. The
// names are also listed as each script loads (below) and offline by
// port/xbevocab/scriptnatives.pl.
extern "C" void AMXAPI amx_ReportMissingNative( const char *pszName ) {
#if !FANG_PRODUCTION_BUILD
	static const char *s_apszReported[ 16 ];
	static u32 s_nReported = 0;
	for( u32 i = 0; i < s_nReported; ++i ) {
		if( !fclib_stricmp( s_apszReported[i], pszName ) ) {
			return;
		}
	}
	if( s_nReported < ( sizeof( s_apszReported ) / sizeof( s_apszReported[0] ) ) ) {
		s_apszReported[ s_nReported++ ] = pszName;
	}
	DEVPRINTF( "amx: a script called native '%s', which nothing registers - ignored.\n", pszName );
#endif
}

extern "C" AMX_NATIVE_INFO core_Natives[];
extern "C" AMX_NATIVE_INFO console_Natives[];
//extern AMX_NATIVE_INFO CFScriptSystem::m_aEventNatives[];

// =============================================================================================================
// Public functions:
// =============================================================================================================

BOOL CFScriptInst::Init( CFScript *pScript, void *pObject )
{
	// init the script object to defaults for early outs
	m_bIsInitialized = FALSE;
	m_pObject = NULL;
	m_uFlags = 0;
	m_pDataArea = NULL;
	m_fDisabledCtdn = 0.0f;
	fang_MemZero( &m_oAMX, sizeof(AMX) );

	if( amx_Init( &m_oAMX, pScript->m_pProgram ) != AMX_ERR_NONE ) {
		return FALSE;
	}

	amx_Register(&m_oAMX, core_Natives, -1);
	amx_Register(&m_oAMX, console_Natives, -1);
	amx_Register(&m_oAMX, CFScriptSystem::m_paNativeFunc, CFScriptSystem::m_uNumNatives);

#if !FANG_PRODUCTION_BUILD
	{
		// PC port: say which natives this script wanted and nobody registered -
		// calling one used to crash (see amx_Callback). port/xbevocab/scriptnatives.pl
		// lists them for the whole game without running it.
		AMX_HEADER *pHdr = (AMX_HEADER *)m_oAMX.base;
		AMX_FUNCSTUB *pFunc = (AMX_FUNCSTUB *)( m_oAMX.base + (int)pHdr->natives );
		for( int nNative = 0; nNative < pHdr->num_natives; ++nNative, ++pFunc ) {
			if( pFunc->address == 0 ) {
				DEVPRINTF( "CFScriptInst::Init(): script '%s' uses native '%s', which nothing registers.\n",
						   pScript->m_szScriptFileName, pFunc->name );
			}
		}
	}
#endif

	// An OnInit entry point is mandatory.
	if( amx_FindPublic(&m_oAMX, "OnInit", (int *)&m_nOnInitIdx) != AMX_ERR_NONE ) {
		return FALSE;
	}
	amx_FindPublic( &m_oAMX, "Work", (int *)&m_nWorkIdx );
	amx_FindPublic( &m_oAMX, "OnEvent", (int *)&m_nOnEventIdx );
	amx_FindPublic( &m_oAMX, "OnEnd", (int *)&m_nOnEndIdx );

	m_uEventFlags = 0;
	m_pObject = pObject;
	m_uFlags = (CFSCRIPTINST_FLAG_DOWORK);

	m_pDataArea = fres_Alloc(pScript->m_uDataAreaSize);
	if( !m_pDataArea ) {
        FASSERT_NOW;
		return FALSE;
	}

	pScript->GetDataArea(m_pDataArea);
	m_pScript = pScript;

	// if we got here, we are good to go
	m_bIsInitialized = TRUE;

	return TRUE;
}

// =============================================================================================================

BOOL CFScriptInst::InitClone( CFScriptInst *pScriptInst, void *pObject ) 
{
	FASSERT( pScriptInst->m_bIsInitialized );

	// init the script object to defaults for early outs
	m_bIsInitialized = FALSE;
	m_pObject = NULL;
	m_uFlags = 0;
	m_pDataArea = NULL;
	m_fDisabledCtdn = 0.0f;
	fang_MemZero( &m_oAMX, sizeof(AMX) );

	// grab the script from our source script inst	
	CFScript *pScript = pScriptInst->m_pScript;
	FASSERT( pScript );

	fang_MemCopy( &m_oAMX, &pScriptInst->m_oAMX, sizeof(AMX) );

	m_nOnInitIdx = pScriptInst->m_nOnInitIdx;
	m_nWorkIdx = pScriptInst->m_nWorkIdx;
	m_nOnEventIdx = pScriptInst->m_nOnEventIdx;
	m_nOnEndIdx = pScriptInst->m_nOnEndIdx;

	m_uEventFlags = 0;
	m_pObject = pObject;
	m_uFlags = (CFSCRIPTINST_FLAG_DOWORK);

	m_pDataArea = fres_Alloc( pScript->m_uDataAreaSize );
	if( !m_pDataArea ) {
		FASSERT_NOW;
		return FALSE;
	}
	
	pScript->GetDataArea( m_pDataArea );
	m_pScript = pScript;

	// if we got here, we are good to go
	m_bIsInitialized = TRUE; 

	return TRUE;
}

// =============================================================================================================

BOOL CFScriptInst::OnInit()
{
	FASSERT( m_bIsInitialized );

	cell oRetVal;

	m_pScript->SetDataArea(m_pDataArea);
	if(amx_Exec(&m_oAMX, &oRetVal, m_nOnInitIdx, 1, (cell)(m_pObject)) != AMX_ERR_NONE)
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::Work()
{
	FASSERT( m_bIsInitialized );

	cell oRetVal;

	m_pScript->SetDataArea(m_pDataArea);
	if(amx_Exec(&m_oAMX, &oRetVal, m_nWorkIdx, 1, (cell)(m_pObject)) != AMX_ERR_NONE)
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::OnEvent(u32 uWhichEvent, uintptr_t uEventData1, uintptr_t uEventData2, uintptr_t uEventData3)
{
	FASSERT( m_bIsInitialized );

	cell oRetVal;

	m_pScript->SetDataArea(m_pDataArea);
	// PC port: cuts pointers to 32 bits, like every pointer that scripts see. See "Pointers in script cells" in docs/PORT_PLAN.md
	if(amx_Exec(&m_oAMX, &oRetVal, m_nOnEventIdx, 5, (cell)(m_pObject), uWhichEvent, (cell)uEventData1, (cell)uEventData2, (cell)uEventData3) != AMX_ERR_NONE)
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::OnEnd()
{
	FASSERT( m_bIsInitialized );

	cell oRetVal;

	// TODO: Are both of these SetDataAreas necessary??
	m_pScript->SetDataArea(m_pDataArea);
	if(amx_Exec(&m_oAMX, &oRetVal, m_nOnEndIdx, 1, (cell)(m_pObject)) != AMX_ERR_NONE)
	{
		return(FALSE);
	}
	m_pScript->SetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::Execute(/*stuff*/)
{
	FASSERT( m_bIsInitialized );

	// This is not yet implemented.
	return(TRUE);
}

// =============================================================================================================

// =============================================================================================================