//////////////////////////////////////////////////////////////////////////////////////
// FScript.cpp - Script Classes for Mettle Arms.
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

#include <stdio.h>
//#include <stdlib.h>		// For malloc()
#include <string.h>		// For strcpy()
#include "FScript.h"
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

CFScript::CFScript()
{
	m_bIsLoaded = FALSE;
	m_pProgram = NULL;
	m_szScriptFileName[0] = '\0';
	m_uDataAreaSize = 0;
}

// =============================================================================================================

CFScript::~CFScript()
{
	Unload();
}

// =============================================================================================================

BOOL CFScript::LoadFromFile(const char *pszFileName)
{
	Unload();

	// PC port: Canine loads the script, which the build has converted for Pawn.
	m_pProgram = fscriptvm_Load(pszFileName, CFScriptSystem::m_paNativeFunc, CFScriptSystem::m_uNumNatives);
	if(m_pProgram == NULL)
	{
		return(FALSE);
	}

	m_pDataArea = m_pProgram->pData;
	m_uDataAreaSize = m_pProgram->nDataBytes;

	strcpy(m_szScriptFileName, pszFileName);

	m_bIsLoaded = TRUE;
	return(TRUE);
}

// =============================================================================================================

BOOL CFScript::SetDataArea(const void *pDataArea)
{
	fang_MemCopy(m_pDataArea, pDataArea, m_uDataAreaSize);
//	memcpy(m_pDataArea, pDataArea, m_uDataAreaSize);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScript::GetDataArea(void *pDataArea)
{
	fang_MemCopy(pDataArea, m_pDataArea, m_uDataAreaSize);
//	memcpy(pDataArea, m_pDataArea, m_uDataAreaSize);
	return(TRUE);
}

// =============================================================================================================

BOOL CFScript::Unload()
{
	if(m_bIsLoaded)
	{
		FASSERT(m_pProgram != NULL);
//		free(m_pProgram);
//		fang_Free(m_pProgram);
		m_pProgram = NULL;
		m_bIsLoaded = FALSE;
	}

	return(TRUE);
}

// =============================================================================================================