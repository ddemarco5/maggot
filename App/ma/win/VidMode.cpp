//////////////////////////////////////////////////////////////////////////////////////
// VidMode.cpp - 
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
#include "stdafx.h"
#include "VidMode.h"
#include "Settings.h"
#include "gameloop.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

BOOL CVidMode::m_bPlayerMode = FALSE;	// PC port

#define _VARS_TO_CONTROLS	FALSE
#define _CONTROLS_TO_VARS	TRUE

/////////////////////////////////////////////////////////////////////////////
// CVidMode dialog


CVidMode::CVidMode( BOOL bAutoSelectBestMode/*=FALSE*/, CWnd* pParent /*=NULL*/)
	: CDialog(CVidMode::IDD, pParent)
{
	//{{AFX_DATA_INIT(CVidMode)
	m_bFullscreen = FALSE;
	//}}AFX_DATA_INIT

	m_bModeSelected = GetVidModeFromRegistry( &m_CurrentVidWin );
	if( !m_bModeSelected ) {
		m_CurrentVidWin.fUnitFSAA = 0.0f;
		m_CurrentVidWin.nSwapInterval = 0;
	}
	m_nShadowResolutionScale = CSettings::GetCurrent().GetShadowResolutionScale();
	m_nShadowDistanceScale = CSettings::GetCurrent().GetShadowDistanceScale();
	m_bWidescreenHorPlus = CSettings::GetCurrent().GetWidescreenHorPlus();
	m_bBorderlessWindow = CSettings::GetCurrent().GetBorderlessWindow();
	m_nRenderScale = CSettings::GetCurrent().GetRenderScale();
	m_nFrameRateCap = CSettings::GetCurrent().GetFrameRateCap();
	m_nAnisotropy = CSettings::GetCurrent().GetAnisotropy();
	m_nBrightness = CSettings::GetCurrent().GetBrightness();
	m_nGameTiming = CSettings::GetCurrent().GetGameTiming();

	m_bAutoSelectBestMode = bAutoSelectBestMode;

#if GAMELOOP_EXTERNAL_DEMO
	// don't allow greater than 800x600
	if( m_bModeSelected ) {
		if( m_CurrentVidWin.VidMode.nPixelsAcross > 800 ||
			m_CurrentVidWin.VidMode.nPixelsDown > 600 ) {
			m_bModeSelected = FALSE;
		}
	}
#endif
}


void CVidMode::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	//{{AFX_DATA_MAP(CVidMode)
	DDX_Control(pDX, IDC_COMBO_MODE, m_ComboMode);
	DDX_Control(pDX, IDC_COMBO_DEVICE, m_ComboDevice);
	DDX_Check(pDX, IDC_CHECK_FULLSCREEN, m_bFullscreen);
	//}}AFX_DATA_MAP
	DDX_Control(pDX, IDC_COMBO_FSAA, m_ComboFSAA);
	DDX_Control(pDX, IDC_COMBO_SHADOWS, m_ComboShadows);
	DDX_Control(pDX, IDC_COMBO_SHADOWDIST, m_ComboShadowDist);
	DDX_Control(pDX, IDC_COMBO_RENDERSCALE, m_ComboRenderScale);
	DDX_Control(pDX, IDC_COMBO_FRAMECAP, m_ComboFrameCap);
	DDX_Control(pDX, IDC_COMBO_ANISO, m_ComboAniso);
	DDX_Control(pDX, IDC_COMBO_BRIGHTNESS, m_ComboBrightness);
}

// PC port: anti-aliasing, vertical sync and shadow detail.
//
// fvid takes anti-aliasing as a unit value that indexes its table of D3D
// multisample types (NONE, 2, 3, ... 16 samples), falling back to the best
// supported type below the one asked for. Each choice stores the middle of
// its table slot so float round trips through ma_win.ini can't slip a slot.
static const struct {
	cchar *pszName;
	u32 nSamples;
} _aFSAAChoices[] = {
	{ "Off", 0 },
	{ "2x MSAA", 2 },
	{ "4x MSAA", 4 },
	{ "8x MSAA", 8 },
};
#define _FSAA_TABLE_ENTRIES		16

static f32 _SamplesToUnitFSAA( u32 nSamples ) {
	if( nSamples < 2 ) {
		return 0.0f;
	}
	return ( (f32)( nSamples - 1 ) + 0.5f ) / (f32)_FSAA_TABLE_ENTRIES;
}

static u32 _UnitFSAAToSamples( f32 fUnitFSAA ) {
	s32 nIndex = (s32)( fUnitFSAA * (f32)_FSAA_TABLE_ENTRIES );
	return ( nIndex <= 0 ) ? 0 : (u32)( nIndex + 1 );
}

static const struct {
	cchar *pszName;
	u32 nScale;
} _aShadowChoices[] = {
	{ "Xbox (256)", 1 },
	{ "High (512)", 2 },
	{ "Very high (1024)", 4 },
	{ "Ultra (2048)", 8 },		// PC port: big maps sharpen shadow edges; the small ones grow too (to 1024 and 2048)
	{ "Extreme (4096)", 16 },
};

// PC port: shadow distance, as a percentage of the Xbox distances (40 feet for
// the detailed shadows, 75 for the round ones that replace them further out).
static const struct {
	cchar *pszName;
	u32 nPercent;
} _aShadowDistChoices[] = {
	{ "Xbox (40 ft)", 100 },
	{ "Far (60 ft)", 150 },
	{ "Very far (80 ft)", 200 },
	{ "Extreme (120 ft)", 300 },
};

void CVidMode::FillQualityCombos( void ) {
	int nItem, nSelect;
	u32 i, nSamples;

	nSamples = _UnitFSAAToSamples( m_CurrentVidWin.fUnitFSAA );
	m_ComboFSAA.ResetContent();
	nSelect = 0;
	for( i=0; i<sizeof(_aFSAAChoices)/sizeof(_aFSAAChoices[0]); i++ ) {
		nItem = m_ComboFSAA.AddString( _aFSAAChoices[i].pszName );
		m_ComboFSAA.SetItemData( nItem, _aFSAAChoices[i].nSamples );
		if( _aFSAAChoices[i].nSamples <= nSamples ) {
			nSelect = nItem;
		}
	}
	m_ComboFSAA.SetCurSel( nSelect );

	m_ComboShadows.ResetContent();
	nSelect = 0;
	for( i=0; i<sizeof(_aShadowChoices)/sizeof(_aShadowChoices[0]); i++ ) {
		nItem = m_ComboShadows.AddString( _aShadowChoices[i].pszName );
		m_ComboShadows.SetItemData( nItem, _aShadowChoices[i].nScale );
		if( _aShadowChoices[i].nScale == m_nShadowResolutionScale ) {
			nSelect = nItem;
		}
	}
	m_ComboShadows.SetCurSel( nSelect );

	// How far from the camera a shadow is kept. The Xbox stopped drawing the
	// detailed ones at 40 feet, which on a monitor is close enough to watch
	// them appear.
	m_ComboShadowDist.ResetContent();
	nSelect = 0;
	for( i=0; i<sizeof(_aShadowDistChoices)/sizeof(_aShadowDistChoices[0]); i++ ) {
		nItem = m_ComboShadowDist.AddString( _aShadowDistChoices[i].pszName );
		m_ComboShadowDist.SetItemData( nItem, _aShadowDistChoices[i].nPercent );
		if( _aShadowDistChoices[i].nPercent <= m_nShadowDistanceScale ) {
			nSelect = nItem;
		}
	}
	m_ComboShadowDist.SetCurSel( nSelect );

	// Supersampling draws at twice the mode's width and height and scales the
	// frame down, which also replaces multisampling.
	m_ComboRenderScale.ResetContent();
	nItem = m_ComboRenderScale.AddString( "Off" );
	m_ComboRenderScale.SetItemData( nItem, 1 );
	nItem = m_ComboRenderScale.AddString( "2x (4x the pixels)" );
	m_ComboRenderScale.SetItemData( nItem, 2 );
	m_ComboRenderScale.SetCurSel( ( m_nRenderScale == 2 ) ? 1 : 0 );

	// Frame rate cap for gameplay (menus that need 60 fps hold it themselves).
	static const u32 _anFrameCaps[] = { 0, 30, 60, 120, 144, 165, 240 };
	m_ComboFrameCap.ResetContent();
	nSelect = 0;
	for( i=0; i<sizeof(_anFrameCaps)/sizeof(_anFrameCaps[0]); i++ ) {
		CString sCap;
		if( _anFrameCaps[i] ) {
			sCap.Format( "%u fps", _anFrameCaps[i] );
		} else {
			sCap = "Unlimited";
		}
		nItem = m_ComboFrameCap.AddString( sCap );
		m_ComboFrameCap.SetItemData( nItem, _anFrameCaps[i] );
		if( _anFrameCaps[i] == m_nFrameRateCap ) {
			nSelect = nItem;
		}
	}
	m_ComboFrameCap.SetCurSel( nSelect );

	// Texture filtering: the Xbox used trilinear; anisotropic sharpens surfaces seen at an angle.
	static const u32 _anAniso[] = { 1, 2, 4, 8, 16 };
	m_ComboAniso.ResetContent();
	nSelect = 0;
	for( i=0; i<sizeof(_anAniso)/sizeof(_anAniso[0]); i++ ) {
		CString sAniso;
		if( _anAniso[i] > 1 ) {
			sAniso.Format( "%ux anisotropic", _anAniso[i] );
		} else {
			sAniso = "Trilinear (Xbox)";
		}
		nItem = m_ComboAniso.AddString( sAniso );
		m_ComboAniso.SetItemData( nItem, _anAniso[i] );
		if( _anAniso[i] <= m_nAnisotropy ) {
			nSelect = nItem;
		}
	}
	m_ComboAniso.SetCurSel( nSelect );

	// Brightness: gamma ramp steps around normal.
	m_ComboBrightness.ResetContent();
	nSelect = 0;
	for( s32 nStep = -3; nStep <= 3; nStep++ ) {
		CString sStep;
		if( nStep ) {
			sStep.Format( "%+d", nStep );
		} else {
			sStep = "Normal";
		}
		nItem = m_ComboBrightness.AddString( sStep );
		m_ComboBrightness.SetItemData( nItem, (DWORD_PTR)(nStep + 3) );
		if( nStep == m_nBrightness ) {
			nSelect = nItem;
		}
	}
	m_ComboBrightness.SetCurSel( nSelect );


	CheckDlgButton( IDC_CHECK_VSYNC, m_CurrentVidWin.nSwapInterval ? BST_CHECKED : BST_UNCHECKED );
	CheckDlgButton( IDC_CHECK_HORPLUS, m_bWidescreenHorPlus ? BST_CHECKED : BST_UNCHECKED );
	CheckDlgButton( IDC_CHECK_BORDERLESS, m_bBorderlessWindow ? BST_CHECKED : BST_UNCHECKED );
}

void CVidMode::ReadQualityControls( void ) {
	int nItem;

	nItem = m_ComboFSAA.GetCurSel();
	m_CurrentVidWin.fUnitFSAA = _SamplesToUnitFSAA( ( nItem == CB_ERR ) ? 0 : (u32)m_ComboFSAA.GetItemData( nItem ) );

	nItem = m_ComboShadows.GetCurSel();
	m_nShadowResolutionScale = ( nItem == CB_ERR ) ? 1 : (u32)m_ComboShadows.GetItemData( nItem );

	nItem = m_ComboShadowDist.GetCurSel();
	m_nShadowDistanceScale = ( nItem == CB_ERR ) ? 100 : (u32)m_ComboShadowDist.GetItemData( nItem );

	m_CurrentVidWin.nSwapInterval = ( IsDlgButtonChecked( IDC_CHECK_VSYNC ) == BST_CHECKED ) ? 1 : 0;
	m_bWidescreenHorPlus = ( IsDlgButtonChecked( IDC_CHECK_HORPLUS ) == BST_CHECKED );
	m_bBorderlessWindow = ( IsDlgButtonChecked( IDC_CHECK_BORDERLESS ) == BST_CHECKED );

	nItem = m_ComboRenderScale.GetCurSel();
	m_nRenderScale = ( nItem == CB_ERR ) ? 1 : (u32)m_ComboRenderScale.GetItemData( nItem );

	nItem = m_ComboFrameCap.GetCurSel();
	m_nFrameRateCap = ( nItem == CB_ERR ) ? 0 : (u32)m_ComboFrameCap.GetItemData( nItem );

	nItem = m_ComboAniso.GetCurSel();
	m_nAnisotropy = ( nItem == CB_ERR ) ? 1 : (u32)m_ComboAniso.GetItemData( nItem );

	nItem = m_ComboBrightness.GetCurSel();
	m_nBrightness = ( nItem == CB_ERR ) ? 0 : (s32)m_ComboBrightness.GetItemData( nItem ) - 3;

}


BEGIN_MESSAGE_MAP(CVidMode, CDialog)
	//{{AFX_MSG_MAP(CVidMode)
	ON_BN_CLICKED(IDC_RADIO_HARDWARE, OnRadioHardware)
	ON_BN_CLICKED(IDC_RADIO_SOFTWARE, OnRadioSoftware)
	ON_BN_CLICKED(IDC_RADIO_REFRAST, OnRadioRefrast)
	ON_BN_CLICKED(IDC_CHECK_FULLSCREEN, OnCheckFullscreen)
	ON_CBN_SELCHANGE(IDC_COMBO_DEVICE, OnSelchangeComboDevice)
	ON_CBN_SELCHANGE(IDC_COMBO_MODE, OnSelchangeComboMode)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CVidMode message handlers

BOOL CVidMode::GetVidMode( FVidWin_t *pDestVidWin ) {
	if( !m_bModeSelected ) {
		return FALSE;
	}

	pDestVidWin->VidDev = m_CurrentVidWin.VidDev;
	pDestVidWin->VidMode = m_CurrentVidWin.VidMode;
	pDestVidWin->bAllowPowerSuspend = TRUE;
	pDestVidWin->fUnitFSAA = m_CurrentVidWin.fUnitFSAA;			// PC port: was forced to 0 (no AA)
	pDestVidWin->nSwapInterval = m_CurrentVidWin.nSwapInterval;	// PC port: was forced to 0 (no vsync)

	return TRUE;
}

BOOL CVidMode::GetVidModeFromRegistry( FVidWin_t *pDestVidWin ) {
	FVidWin_t VidWin;
	CSettings& Settings = CSettings::GetCurrent();

	strncpy( VidWin.VidDev.szName, Settings.GetDevName(), FVID_DEVNAME_LEN );
	if( !VidWin.VidDev.szName[0] ) {
		return FALSE;
	}
	VidWin.VidDev.nFlags = (u16)Settings.GetDevFlags();
	VidWin.VidDev.nOrdinal = (u8)Settings.GetDevOrdinal();
	VidWin.VidDev.nRenderer = (u8)Settings.GetDevRenderer();
	VidWin.VidMode.nFlags = (u8)Settings.GetModeFlags();
	VidWin.VidMode.nColorBits = (u8)Settings.GetModeColorBits();
	if( !VidWin.VidMode.nColorBits ) {
		return FALSE;
	}
	VidWin.VidMode.nDepthBits = (u8)Settings.GetModeDepthBits();
	VidWin.VidMode.nStencilBits = (u8)Settings.GetModeStencilBits();
	VidWin.VidMode.nPixelsAcross = (u16)Settings.GetModePixelsAcross();
	if( !VidWin.VidMode.nPixelsAcross ) {
		return FALSE;
	}
	VidWin.VidMode.nPixelsDown = (u16)Settings.GetModePixelsDown();
	if( !VidWin.VidMode.nPixelsDown ) {
		return FALSE;
	}
	VidWin.nSwapInterval = (u32)Settings.GetSwapInterval();
	VidWin.fUnitFSAA = Settings.GetUnitFSAA();

#if GAMELOOP_EXTERNAL_DEMO
	// don't allow greater than 800x600
	if( VidWin.VidMode.nPixelsAcross > 800 ||
		VidWin.VidMode.nPixelsDown > 600 ) {
		return FALSE;
	}
#endif

	*pDestVidWin = VidWin;

	return TRUE;
}

BOOL CVidMode::StoreVidModeIntoRegistry( const FVidWin_t *pVidWin ) {
	CSettings& Settings = CSettings::GetCurrent();

	UpdateData( _CONTROLS_TO_VARS );

	Settings.m_sDevName = pVidWin->VidDev.szName;
	Settings.m_nDevFlags = pVidWin->VidDev.nFlags;
	Settings.m_nDevOrdinal = pVidWin->VidDev.nOrdinal;
	Settings.m_nDevRenderer = pVidWin->VidDev.nRenderer;
	Settings.m_nModeFlags = pVidWin->VidMode.nFlags;
	Settings.m_nModeColorBits = pVidWin->VidMode.nColorBits;
	Settings.m_nModeDepthBits = pVidWin->VidMode.nDepthBits;
	Settings.m_nModeStencilBits = pVidWin->VidMode.nStencilBits;
	Settings.m_nModePixelsAcross = pVidWin->VidMode.nPixelsAcross;
	Settings.m_nModePixelsDown = pVidWin->VidMode.nPixelsDown;
	Settings.m_nSwapInterval = pVidWin->nSwapInterval;
	Settings.m_fUnitFSAA = pVidWin->fUnitFSAA;
	Settings.m_nShadowResolutionScale = m_nShadowResolutionScale;	// PC port
	Settings.m_nShadowDistanceScale = m_nShadowDistanceScale;	// PC port
	Settings.m_bWidescreenHorPlus = m_bWidescreenHorPlus;	// PC port
	Settings.m_bBorderlessWindow = m_bBorderlessWindow;	// PC port
	Settings.m_nRenderScale = m_nRenderScale;	// PC port
	Settings.m_nFrameRateCap = m_nFrameRateCap;	// PC port
	Settings.m_nAnisotropy = m_nAnisotropy;	// PC port
	Settings.m_nBrightness = m_nBrightness;	// PC port
	Settings.m_nGameTiming = m_nGameTiming;	// PC port

	Settings.SaveCommonDataOutToFile();

	return TRUE;
}

BOOL CVidMode::OnInitDialog() {
	CDialog::OnInitDialog();

	m_bHighlightedMode = FALSE;

	if( m_bModeSelected ) {
		m_nDeviceType = (FVidRenderer_t)m_CurrentVidWin.VidDev.nRenderer;
		m_bFullscreen = (m_CurrentVidWin.VidMode.nFlags & FVID_MODEFLAG_WINDOWED) ? FALSE : TRUE;
	} else {
		m_nDeviceType = FVID_RENDERER_HARDWARE;
		m_bFullscreen = TRUE;
	}

	((CButton *)GetDlgItem( IDC_RADIO_HARDWARE ))->SetCheck( FALSE );
	((CButton *)GetDlgItem( IDC_RADIO_SOFTWARE ))->SetCheck( FALSE );
	((CButton *)GetDlgItem( IDC_RADIO_REFRAST ))->SetCheck( FALSE );
	switch( m_nDeviceType ) {
	case FVID_RENDERER_HARDWARE:
		((CButton *)GetDlgItem( IDC_RADIO_HARDWARE ))->SetCheck( TRUE );
		break;

	case FVID_RENDERER_SOFTWARE:
		((CButton *)GetDlgItem( IDC_RADIO_SOFTWARE ))->SetCheck( TRUE );
		break;

	case FVID_RENDERER_EMULATION:
		((CButton *)GetDlgItem( IDC_RADIO_REFRAST ))->SetCheck( TRUE );
		break;

	default:
		FASSERT_NOW;
	}

	((CButton *)GetDlgItem( IDC_CHECK_FULLSCREEN ))->SetCheck( m_bFullscreen );

	// PC port: players always get the hardware renderer; the software and
	// reference rasterizer choices are for development.
	if( m_bPlayerMode ) {
		m_nDeviceType = FVID_RENDERER_HARDWARE;
		GetDlgItem( IDC_RADIO_HARDWARE )->ShowWindow( SW_HIDE );
		GetDlgItem( IDC_RADIO_SOFTWARE )->ShowWindow( SW_HIDE );
		GetDlgItem( IDC_RADIO_REFRAST )->ShowWindow( SW_HIDE );
	}

	UpdateData( _VARS_TO_CONTROLS );

	FillQualityCombos();

	Enumerate();

	if( m_bModeSelected ) {
		SelectDefaultsInCombos();
	}

	if( m_bAutoSelectBestMode ) {
		SelectDefaultsInCombos();
		m_bModeSelected = TRUE;
		// since we selected the the defaults, auto post an "ok" click
		PostMessage( WM_COMMAND, IDOK, 0 );  		
	}

	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

void CVidMode::Enumerate() {
	FVidRenderer_t nCurrentEnumeratedDevType;
	BOOL bMustEnumerate = FALSE;

	if( !fvid_HasEnumerated( &nCurrentEnumeratedDevType ) ) {
		// Haven't enumerated...
		bMustEnumerate = TRUE;
	} else {
		if( nCurrentEnumeratedDevType != m_nDeviceType ) {
			bMustEnumerate = TRUE;
		}
	}

	if( bMustEnumerate ) {
		((CButton *)GetDlgItem( IDC_CHECK_FULLSCREEN ))->EnableWindow( FALSE );
		((CButton *)GetDlgItem( IDC_RADIO_HARDWARE ))->EnableWindow( FALSE );
		((CButton *)GetDlgItem( IDC_RADIO_SOFTWARE ))->EnableWindow( FALSE );
		((CButton *)GetDlgItem( IDC_RADIO_REFRAST ))->EnableWindow( FALSE );
		((CButton *)GetDlgItem( IDOK ))->EnableWindow( FALSE );
		((CButton *)GetDlgItem( IDCANCEL ))->EnableWindow( FALSE );
		m_ComboDevice.EnableWindow( FALSE );
		m_ComboMode.EnableWindow( FALSE );

		fvid_Enumerate( m_nDeviceType );

		((CButton *)GetDlgItem( IDC_CHECK_FULLSCREEN ))->EnableWindow( TRUE );
		((CButton *)GetDlgItem( IDC_RADIO_HARDWARE ))->EnableWindow( TRUE );
		((CButton *)GetDlgItem( IDC_RADIO_SOFTWARE ))->EnableWindow( TRUE );
		((CButton *)GetDlgItem( IDC_RADIO_REFRAST ))->EnableWindow( TRUE );
		((CButton *)GetDlgItem( IDOK ))->EnableWindow( m_bHighlightedMode );
		((CButton *)GetDlgItem( IDCANCEL ))->EnableWindow( TRUE );
		m_ComboDevice.EnableWindow( TRUE );
		m_ComboMode.EnableWindow( TRUE );
	}

	u32 nDevCount, nDevIndex, nDefaultDevIndex;
	const FVidDev_t *pDev;
	CString sDevice;
	int nComboIndex;

	m_ComboDevice.ResetContent();
	m_ComboMode.ResetContent();

	nDevCount = fvid_GetDeviceCount();

	if( nDevCount ) {
		nDefaultDevIndex = 0;
		for( nDevIndex=0; nDevIndex<nDevCount; nDevIndex++ ) {
			pDev = fvid_GetDeviceInfo( nDevIndex );

			sDevice.Format( "%s%s", pDev->szName, ( !m_bPlayerMode && (pDev->nFlags & FVID_DEVFLAG_HW_TNL) ) ? " (HWTnL)" : "" );

			nComboIndex = m_ComboDevice.AddString( (cchar *)sDevice );
			m_ComboDevice.SetItemData( nComboIndex, nDevIndex );

			if( pDev->nFlags & FVID_DEVFLAG_HW_TNL ) {
				if( nDefaultDevIndex == 0 ) {
					nDefaultDevIndex = nDevIndex;
				}
			}
		}

		pDev = fvid_GetDeviceInfo( nDefaultDevIndex );
		m_ComboDevice.SelectString( -1, pDev->szName );
	}

	UpdateData( _CONTROLS_TO_VARS );

	FillComboModeList();
}

void CVidMode::OnRadioHardware() {
	m_nDeviceType = FVID_RENDERER_HARDWARE;
	Enumerate();
}

void CVidMode::OnRadioSoftware() {
	m_nDeviceType = FVID_RENDERER_SOFTWARE;
	Enumerate();
}

void CVidMode::OnRadioRefrast() {
	m_nDeviceType = FVID_RENDERER_EMULATION;
	Enumerate();
}

void CVidMode::OnCancel() {
	CDialog::OnCancel();
}

void CVidMode::OnOK() {
	UpdateData( _VARS_TO_CONTROLS );

	ZeroMemory( &m_CurrentVidWin, sizeof(m_CurrentVidWin) );
	m_CurrentVidWin.VidDev = m_HighlightedVidDev;
	m_CurrentVidWin.VidMode = m_HighlightedVidMode;
	m_CurrentVidWin.bAllowPowerSuspend = TRUE;
	ReadQualityControls();	// PC port: fUnitFSAA, nSwapInterval and the shadow scale

	m_bModeSelected = TRUE;

	if( !StoreVidModeIntoRegistry( &m_CurrentVidWin ) ){
		CString sTitle;
		sTitle = CSettings::GetApplicationName();
		sTitle += " Video Mode";
		MessageBox( "Could not update registry.", sTitle );
	}

	CDialog::OnOK();
}

void CVidMode::OnCheckFullscreen() {
	m_bFullscreen = ((CButton *)GetDlgItem( IDC_CHECK_FULLSCREEN ))->GetCheck();
	FillComboModeList();
}

void CVidMode::FillComboModeList() {
	int nCurrentComboDevIndex, nComboModeIndex, nDefaultComboModeIndex;
	u32 nDevIndex, nModeCount, nModeIndex, nLargestDepthStencilBits, nDefaultIndexBits, nDefaultIndexPixelsAcross;
	const FVidMode_t *pMode;
	CString sMode;

	m_ComboMode.ResetContent();

	nCurrentComboDevIndex = m_ComboDevice.GetCurSel();
	if( nCurrentComboDevIndex != CB_ERR ) {
		nDevIndex = m_ComboDevice.GetItemData( nCurrentComboDevIndex );

		nDefaultComboModeIndex = 0;
		nDefaultIndexBits = 0;
		nDefaultIndexPixelsAcross = 0;

		u32 nDesktopWidth = 0, nDesktopHeight = 0;
		DEVMODE DesktopMode;
		ZeroMemory( &DesktopMode, sizeof( DesktopMode ) );
		DesktopMode.dmSize = sizeof( DesktopMode );
		if( EnumDisplaySettings( NULL, ENUM_CURRENT_SETTINGS, &DesktopMode ) ) {
			nDesktopWidth = DesktopMode.dmPelsWidth;
			nDesktopHeight = DesktopMode.dmPelsHeight;
		}

		nModeCount = fvid_GetModeCount( nDevIndex );
		if( nModeCount ) {
			nLargestDepthStencilBits = 0;
			for( nModeIndex=0; nModeIndex<nModeCount; nModeIndex++ ) {
				pMode = fvid_GetModeInfo( nDevIndex, nModeIndex );
				if( ((u32)pMode->nDepthBits + (u32)pMode->nStencilBits) > nLargestDepthStencilBits ) {
					nLargestDepthStencilBits = pMode->nDepthBits + pMode->nStencilBits;
				}
			}

			for( nModeIndex=0; nModeIndex<nModeCount; nModeIndex++ ) {
				pMode = fvid_GetModeInfo( nDevIndex, nModeIndex );

				if( !(pMode->nFlags & FVID_MODEFLAG_WINDOWED) != !!m_bFullscreen ) {
					continue;
				}
				if( ((u32)pMode->nDepthBits + (u32)pMode->nStencilBits) < nLargestDepthStencilBits ) {
					continue;
				}

#if GAMELOOP_EXTERNAL_DEMO
				// don't allow greater than 800x600
				if( pMode->nPixelsAcross > 800 || pMode->nPixelsDown > 600 ) {
					continue;
				}
#endif
				if( m_bPlayerMode ) {
					sMode.Format( "%u x %u", pMode->nPixelsAcross, pMode->nPixelsDown );	// PC port
				} else {
					sMode.Format( "%ub %ux%u (depth=%ub, stencil=%ub)", pMode->nColorBits, pMode->nPixelsAcross, pMode->nPixelsDown, pMode->nDepthBits, pMode->nStencilBits );
				}

				nComboModeIndex = m_ComboMode.AddString( (cchar *)sMode );
				m_ComboMode.SetItemData( nComboModeIndex, nModeIndex );

				// PC port: default to the desktop resolution (or the largest mode
				// that fits inside it) instead of the largest mode up to 800 wide.
				BOOL bFitsDesktop = ( !nDesktopWidth || ( pMode->nPixelsAcross <= nDesktopWidth && pMode->nPixelsDown <= nDesktopHeight ) );
				u32 nArea = (u32)pMode->nPixelsAcross * (u32)pMode->nPixelsDown;
				if( pMode->nColorBits > nDefaultIndexBits ) {
					nDefaultIndexBits = pMode->nColorBits;
					nDefaultIndexPixelsAcross = bFitsDesktop ? nArea : 0;
					nDefaultComboModeIndex = nComboModeIndex;
				} else if( pMode->nColorBits == nDefaultIndexBits && bFitsDesktop && nArea > nDefaultIndexPixelsAcross ) {
					nDefaultIndexPixelsAcross = nArea;	// holds the area of the default mode
					nDefaultComboModeIndex = nComboModeIndex;
				}
			}

			m_ComboMode.SetCurSel( nDefaultComboModeIndex );
		}
	}

	UpdateData( _CONTROLS_TO_VARS );

	OnSelchangeComboMode();
}

void CVidMode::OnSelchangeComboDevice() {
	FillComboModeList();
}

void CVidMode::OnSelchangeComboMode() {
	int nComboDevIndex, nComboModeIndex;
	u32 nDevIndex, nModeIndex;

	UpdateData( _CONTROLS_TO_VARS );

	nComboDevIndex = m_ComboDevice.GetCurSel();
	if( nComboDevIndex != CB_ERR ) {
		nComboModeIndex = m_ComboMode.GetCurSel();
		if( nComboModeIndex != CB_ERR ) {
			nDevIndex = m_ComboDevice.GetItemData( nComboDevIndex );
			nModeIndex = m_ComboMode.GetItemData( nComboModeIndex );

			m_bHighlightedMode = TRUE;
			m_HighlightedVidDev = *fvid_GetDeviceInfo( nDevIndex );
			m_HighlightedVidMode = *fvid_GetModeInfo( nDevIndex, nModeIndex );
			((CButton *)GetDlgItem( IDOK ))->EnableWindow( TRUE );
			return;
		}
	}

	((CButton *)GetDlgItem( IDOK ))->EnableWindow( FALSE );
	m_bHighlightedMode = FALSE;

	UpdateData( _VARS_TO_CONTROLS );
}

BOOL CVidMode::AreDevsIdentical( const FVidDev_t *pDev1, const FVidDev_t *pDev2 ) {
	if( strcmp( pDev1->szName, pDev2->szName ) ) {
		return FALSE;
	}

	if( pDev1->nFlags != pDev2->nFlags ) {
		return FALSE;
	}

	if( pDev1->nOrdinal != pDev2->nOrdinal ) {
		return FALSE;
	}

	if( pDev1->nRenderer != pDev2->nRenderer ) {
		return FALSE;
	}

	return TRUE;
}

BOOL CVidMode::AreModesIdentical( const FVidMode_t *pMode1, const FVidMode_t *pMode2 ) {
	if( pMode1->nColorBits != pMode2->nColorBits ) {
		return FALSE;
	}

	if( pMode1->nDepthBits != pMode2->nDepthBits ) {
		return FALSE;
	}

	if( pMode1->nFlags != pMode2->nFlags ) {
		return FALSE;
	}

	if( pMode1->nPixelsAcross != pMode2->nPixelsAcross ) {
		return FALSE;
	}

	if( pMode1->nPixelsDown != pMode2->nPixelsDown ) {
		return FALSE;
	}

	if( pMode1->nStencilBits != pMode2->nStencilBits ) {
		return FALSE;
	}

	return TRUE;
}

void CVidMode::SelectDefaultsInCombos() {
	u32 nDevIndex, nDevCount, nModeIndex, nModeCount, nItemDataDevIndex, nItemDataModeIndex;
	const FVidDev_t *pDev;
	const FVidMode_t *pMode;
	int nComboDevCount, nComboModeCount, nComboDevIndex, nComboModeIndex;

	nDevCount = fvid_GetDeviceCount();

	nComboDevCount = m_ComboDevice.GetCount();
	nComboModeCount = m_ComboMode.GetCount();

	for( nDevIndex=0; nDevIndex<nDevCount; nDevIndex++ ) {
		pDev = fvid_GetDeviceInfo( nDevIndex );

		if( !AreDevsIdentical( pDev, &m_CurrentVidWin.VidDev ) ) {
			continue;
		}

		for( nComboDevIndex=0; nComboDevIndex<nComboDevCount; nComboDevIndex++ ) {
			nItemDataDevIndex = m_ComboDevice.GetItemData( nComboDevIndex );
			if( nItemDataDevIndex == nDevIndex ) {
				break;
			}
		}
		if( nComboDevIndex == nComboDevCount ) {
			continue;
		}

		nModeCount = fvid_GetModeCount( nDevIndex );

		for( nModeIndex=0; nModeIndex<nModeCount; nModeIndex++ ) {
			pMode = fvid_GetModeInfo( nDevIndex, nModeIndex );

			if( AreModesIdentical( pMode, &m_CurrentVidWin.VidMode ) ) {
				for( nComboModeIndex=0; nComboModeIndex<nComboModeCount; nComboModeIndex++ ) {
					nItemDataModeIndex = m_ComboMode.GetItemData( nComboModeIndex );
					if( nItemDataModeIndex == nModeIndex ) {
						// Found our mode...

						m_ComboDevice.SetCurSel( nComboDevIndex );
						m_ComboMode.SetCurSel( nComboModeIndex );
						// PC port: SetCurSel sends no selection-change notification,
						// so the highlighted mode stayed FillComboModeList's default
						// (the largest mode up to 800 wide) and OK saved 800x600 over
						// the mode shown in the list.
						OnSelchangeComboMode();
						return;
					}
				}
			}
		}
	}
	UpdateData( _CONTROLS_TO_VARS );
}


