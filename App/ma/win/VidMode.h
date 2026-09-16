//////////////////////////////////////////////////////////////////////////////////////
// VidMode.h - 
//
// Author: Michael Starich   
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
// 06/05/01 Starich     Created.
//////////////////////////////////////////////////////////////////////////////////////
#if !defined(AFX_VIDMODE_H__1BDF736F_FE98_11D4_A008_000102CDD45D__INCLUDED_)
#define AFX_VIDMODE_H__1BDF736F_FE98_11D4_A008_000102CDD45D__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000
// VidMode.h : header file
//

#include "fvid.h"
#include "resource.h"

/////////////////////////////////////////////////////////////////////////////
// CVidMode dialog

class CVidMode : public CDialog
{
// Construction
public:
	BOOL GetVidMode( FVidWin_t *pDestVidWin );
	CVidMode( BOOL bAutoSelectBestMode=FALSE, CWnd* pParent = NULL);   // standard constructor

// Dialog Data
	//{{AFX_DATA(CVidMode)
	enum { IDD = IDD_VIDMODE };
	CComboBox	m_ComboMode;
	CComboBox	m_ComboDevice;
	CComboBox	m_ComboFSAA;		// PC port
	CComboBox	m_ComboShadows;	// PC port
	CComboBox	m_ComboShadowDist;	// PC port
	CComboBox	m_ComboRenderScale;	// PC port
	CComboBox	m_ComboFrameCap;	// PC port
	CComboBox	m_ComboAniso;		// PC port
	CComboBox	m_ComboBrightness;	// PC port
	BOOL	m_bFullscreen;
	//}}AFX_DATA


// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CVidMode)
	protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	//}}AFX_VIRTUAL

// Implementation
protected:
	FVidMode_t m_HighlightedVidMode;
	FVidDev_t m_HighlightedVidDev;
	BOOL m_bHighlightedMode;
	FVidRenderer_t m_nDeviceType;
	FVidWin_t m_CurrentVidWin;
	BOOL m_bModeSelected;

	BOOL m_bAutoSelectBestMode;
	u32 m_nShadowResolutionScale;	// PC port: 1, 2, 4, 8 or 16
	u32 m_nShadowDistanceScale;		// PC port: percent of the Xbox shadow distances
	BOOL m_bWidescreenHorPlus;		// PC port
	BOOL m_bBorderlessWindow;		// PC port
	u32 m_nRenderScale;				// PC port: 1 or 2
	u32 m_nFrameRateCap;			// PC port: 0 = unlimited
	u32 m_nAnisotropy;				// PC port: 1 = trilinear
	s32 m_nBrightness;				// PC port: -3..+3
	u32 m_nGameTiming;				// PC port: see CSettings::m_nGameTiming (ini only)

public:
	// PC port: TRUE hides development choices (renderer type, mode bit depths)
	static BOOL m_bPlayerMode;
private:

	void FillQualityCombos( void );	// PC port
	void ReadQualityControls( void );	// PC port

	void SelectDefaultsInCombos( void );
	BOOL AreModesIdentical( const FVidMode_t *pMode1, const FVidMode_t *pMode2 );
	BOOL AreDevsIdentical( const FVidDev_t *pDev1, const FVidDev_t *pDev2 );
	void FillComboModeList();
	void Enumerate( void );
	BOOL StoreVidModeIntoRegistry( const FVidWin_t *pVidWin );
	BOOL GetVidModeFromRegistry( FVidWin_t *pDestVidWin );		

	// Generated message map functions
	//{{AFX_MSG(CVidMode)
	virtual BOOL OnInitDialog();
	afx_msg void OnRadioHardware();
	afx_msg void OnRadioSoftware();
	afx_msg void OnRadioRefrast();
	virtual void OnCancel();
	virtual void OnOK();
	afx_msg void OnCheckFullscreen();
	afx_msg void OnSelchangeComboDevice();
	afx_msg void OnSelchangeComboMode();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_VIDMODE_H__1BDF736F_FE98_11D4_A008_000102CDD45D__INCLUDED_)
