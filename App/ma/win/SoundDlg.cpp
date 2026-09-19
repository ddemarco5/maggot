//////////////////////////////////////////////////////////////////////////////////////
// SoundDlg.cpp - PC port: the sound output setting. See SoundDlg.h.
//////////////////////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "SoundDlg.h"
#include "Settings.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

typedef struct {
	u32 nOutput;
	cchar *pszName;
	cchar *pszDescription;
} _OutputChoice_t;

static const _OutputChoice_t _aOutputChoices[] = {
	{ FAUDIO_OUTPUT_AUTO,			"Automatic (recommended)",
	  "Follows the Windows sound setup: stereo, 5.1 or 7.1 speakers, or 3D audio (HRTF) when Windows reports headphones." },
	{ FAUDIO_OUTPUT_STEREO,			"Stereo speakers",
	  "Two speakers. Sounds are panned left and right as in Classic." },
	{ FAUDIO_OUTPUT_HEADPHONES,		"Headphones (3D audio)",
	  "HRTF: sounds in the world are placed around you, in front, behind, above and below. Use headphones." },
	{ FAUDIO_OUTPUT_SURROUND_5_1,	"5.1 surround",
	  "Six speakers. Sounds in the world come from all around; music, speech and menus stay on the front pair." },
	{ FAUDIO_OUTPUT_SURROUND_7_1,	"7.1 surround",
	  "Eight speakers. Sounds in the world come from all around; music, speech and menus stay on the front pair." },
	{ FAUDIO_OUTPUT_DIRECTSOUND,	"Classic (DirectSound, stereo)",
	  "The original PC sound path: stereo only. For troubleshooting, or if the others give no sound." },
};
#define _OUTPUT_CHOICES		( sizeof( _aOutputChoices ) / sizeof( _aOutputChoices[ 0 ] ) )

CSoundDlg::CSoundDlg( CWnd *pParent /*=NULL*/ )
	: CDialog( CSoundDlg::IDD, pParent )
{
}

void CSoundDlg::DoDataExchange( CDataExchange *pDX )
{
	CDialog::DoDataExchange( pDX );
	DDX_Control( pDX, IDC_COMBO_AUDIO_OUTPUT, m_ComboOutput );
}

BEGIN_MESSAGE_MAP( CSoundDlg, CDialog )
	ON_CBN_SELCHANGE( IDC_COMBO_AUDIO_OUTPUT, OnSelChangeOutput )
END_MESSAGE_MAP()

BOOL CSoundDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	u32 nCurrent = CSettings::GetCurrent().GetAudioOutput();
	int nSelect = 0;

	for( u32 i = 0; i < _OUTPUT_CHOICES; i++ ) {
		int nItem = m_ComboOutput.AddString( _aOutputChoices[i].pszName );
		m_ComboOutput.SetItemData( nItem, i );
		if( _aOutputChoices[i].nOutput == nCurrent ) {
			nSelect = nItem;
		}
	}
	m_ComboOutput.SetCurSel( nSelect );
	ShowDescription();

	return TRUE;
}

void CSoundDlg::ShowDescription( void )
{
	int nItem = m_ComboOutput.GetCurSel();
	cchar *pszDescription = "";
	if( nItem != CB_ERR ) {
		pszDescription = _aOutputChoices[ m_ComboOutput.GetItemData( nItem ) ].pszDescription;
	}
	SetDlgItemText( IDC_SOUND_DESCRIPTION, pszDescription );
}

void CSoundDlg::OnSelChangeOutput()
{
	ShowDescription();
}

void CSoundDlg::OnOK()
{
	int nItem = m_ComboOutput.GetCurSel();
	if( nItem != CB_ERR ) {
		CSettings &Settings = CSettings::GetCurrent();
		Settings.m_nAudioOutput = _aOutputChoices[ m_ComboOutput.GetItemData( nItem ) ].nOutput;
		Settings.SaveCommonDataOutToFile();
		Fang_ConfigDefs.nAudio_Output = Settings.m_nAudioOutput;
	}
	CDialog::OnOK();
}
