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

	// PC port: the script is set up once, when it is loaded, natives included.
	m_oAMX = pScript->m_pProgram->Amx;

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

	cell oObject = (cell)(m_pObject);

	m_pScript->SetDataArea(m_pDataArea);
	if(!fscriptvm_Call(&m_oAMX, m_nOnInitIdx, &oObject, 1))
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::Work()
{
	FASSERT( m_bIsInitialized );

	cell oObject = (cell)(m_pObject);

	m_pScript->SetDataArea(m_pDataArea);
	if(!fscriptvm_Call(&m_oAMX, m_nWorkIdx, &oObject, 1))
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::OnEvent(u32 uWhichEvent, uintptr_t uEventData1, uintptr_t uEventData2, uintptr_t uEventData3)
{
	FASSERT( m_bIsInitialized );

	cell oObject = (cell)(m_pObject);

	m_pScript->SetDataArea(m_pDataArea);
	// PC port: cuts pointers to 32 bits, like every pointer that scripts see. See step 3c in docs/PORT_PLAN.md
	cell aArgs[5] = { oObject, (cell)uWhichEvent, (cell)uEventData1, (cell)uEventData2, (cell)uEventData3 };
	if(!fscriptvm_Call(&m_oAMX, m_nOnEventIdx, aArgs, 5))
		return(FALSE);
	m_pScript->GetDataArea(m_pDataArea);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScriptInst::OnEnd()
{
	FASSERT( m_bIsInitialized );

	cell oObject = (cell)(m_pObject);

	// TODO: Are both of these SetDataAreas necessary??
	m_pScript->SetDataArea(m_pDataArea);
	if(!fscriptvm_Call(&m_oAMX, m_nOnEndIdx, &oObject, 1))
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