//////////////////////////////////////////////////////////////////////////////////////
// LauncherDlg.cpp - PC port: the player-facing launcher. See LauncherDlg.h.
//////////////////////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "ma_win.h"
#include "ma_winDlg.h"
#include "LauncherDlg.h"

CLauncherDlg::CLauncherDlg( CMa_winDlg *pShell, CWnd *pParent /*=NULL*/ )
	: CDialog( CLauncherDlg::IDD, pParent ), m_pShell( pShell )
{
	m_hIcon = AfxGetApp()->LoadIcon( IDR_MAINFRAME );
}

BEGIN_MESSAGE_MAP( CLauncherDlg, CDialog )
	ON_BN_CLICKED( IDC_LAUNCHER_VIDEO, OnVideo )
	ON_BN_CLICKED( IDC_LAUNCHER_CONTROLS, OnControls )
	ON_BN_CLICKED( IDC_LAUNCHER_SOUND, OnSound )
END_MESSAGE_MAP()

BOOL CLauncherDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	SetIcon( m_hIcon, TRUE );
	SetIcon( m_hIcon, FALSE );

	// larger title text than the dialog font
	CFont *pDialogFont = GetFont();
	LOGFONT LogFont;
	if( pDialogFont && pDialogFont->GetLogFont( &LogFont ) ) {
		LOGFONT Title = LogFont;
		Title.lfHeight = LogFont.lfHeight * 2;
		Title.lfWeight = FW_BOLD;
		m_TitleFont.CreateFontIndirect( &Title );
		GetDlgItem( IDC_LAUNCHER_TITLE )->SetFont( &m_TitleFont );

		LOGFONT Subtitle = LogFont;
		Subtitle.lfHeight = ( LogFont.lfHeight * 4 ) / 3;
		m_SubtitleFont.CreateFontIndirect( &Subtitle );
		GetDlgItem( IDC_LAUNCHER_SUBTITLE )->SetFont( &m_SubtitleFont );
	}

	GetDlgItem( IDOK )->SetFocus();
	return FALSE;	// focus set
}

void CLauncherDlg::OnVideo()
{
	m_pShell->ShowVideoSettings();
}

void CLauncherDlg::OnControls()
{
	m_pShell->ShowControlsSettings();
}

void CLauncherDlg::OnSound()
{
	m_pShell->ShowSoundSettings();
}
