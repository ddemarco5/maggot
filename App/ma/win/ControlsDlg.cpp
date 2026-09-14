//////////////////////////////////////////////////////////////////////////////////////
// ControlsDlg.cpp - PC port: keyboard and mouse remapping for controls.ini.
//////////////////////////////////////////////////////////////////////////////////////
#include "stdafx.h"
#include "ControlsDlg.h"
#include "fkbm.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

#define _DEFAULT_SENSITIVITY	"2.5"

// "MoveForward" -> "Move forward"; menu actions get a "Menu: " prefix.
static CString _ActionLabel( BOOL bMenu, u32 nAction ) {
	cchar *pszName = fkbm_GetActionName( bMenu, nAction );
	CString sLabel = bMenu ? "Menu: " : "";

	for( u32 i = 0; pszName && pszName[i]; i++ ) {
		char c = pszName[i];
		if( i > 0 && c >= 'A' && c <= 'Z' ) {
			char cPrev = pszName[i - 1];
			if( cPrev >= 'a' && cPrev <= 'z' ) {
				sLabel += ' ';
				c = (char)( c - 'A' + 'a' );
			}
		}
		sLabel += c;
	}
	return sLabel;
}

// Splits a comma separated binding list into at most FKBM_MAX_BINDINGS_PER_ACTION names.
static int _SplitKeys( const CString &sKeys, CString *pasOut ) {
	int nCount = 0, nStart = 0;
	CString sToken;

	while( nCount < FKBM_MAX_BINDINGS_PER_ACTION && ( sToken = sKeys.Tokenize( ", \t", nStart ) ) != "" ) {
		pasOut[nCount++] = sToken;
	}
	return nCount;
}

static CString _JoinKeys( const CString *pasKeys, int nCount ) {
	CString sOut;
	for( int i = 0; i < nCount; i++ ) {
		if( i ) {
			sOut += ",";
		}
		sOut += pasKeys[i];
	}
	return sOut;
}

/////////////////////////////////////////////////////////////////////////////
// CKeyCaptureDlg

CKeyCaptureDlg::CKeyCaptureDlg( cchar *pszActionLabel, CWnd *pParent /*=NULL*/ )
	: CDialog( CKeyCaptureDlg::IDD, pParent ) {
	m_sActionLabel = pszActionLabel;
	m_nCode = 0;
}

BOOL CKeyCaptureDlg::OnInitDialog() {
	CDialog::OnInitDialog();

	CString sText;
	sText.Format( "Press a key, mouse button or mouse wheel for\n%s", (LPCTSTR)m_sActionLabel );
	SetDlgItemText( IDC_STATIC_CAPTURE, sText );
	return TRUE;
}

BOOL CKeyCaptureDlg::Capture( u32 nCode ) {
	if( !fkbm_GetCodeName( nCode ) ) {
		MessageBeep( MB_ICONWARNING );	// a key controls.ini has no name for
		return TRUE;
	}
	m_nCode = nCode;
	EndDialog( IDOK );
	return TRUE;
}

BOOL CKeyCaptureDlg::PreTranslateMessage( MSG *pMsg ) {
	switch( pMsg->message ) {
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		// Every key binds, Escape and Enter included; Cancel is clicked.
		return Capture( (u32)pMsg->wParam & 0xff );

	case WM_LBUTTONDOWN:
		if( pMsg->hwnd == GetDlgItem( IDCANCEL )->GetSafeHwnd() ) {
			break;
		}
		return Capture( FKBM_CODE_MOUSE1 );

	case WM_RBUTTONDOWN:
		return Capture( FKBM_CODE_MOUSE1 + 1 );

	case WM_MBUTTONDOWN:
		return Capture( FKBM_CODE_MOUSE1 + 2 );

	case WM_XBUTTONDOWN:
		return Capture( ( HIWORD( pMsg->wParam ) == XBUTTON1 ) ? FKBM_CODE_MOUSE1 + 3 : FKBM_CODE_MOUSE1 + 4 );

	case WM_MOUSEWHEEL:
		return Capture( ( GET_WHEEL_DELTA_WPARAM( pMsg->wParam ) > 0 ) ? FKBM_CODE_WHEEL_UP : FKBM_CODE_WHEEL_DOWN );

	case WM_KEYUP:
	case WM_SYSKEYUP:
	case WM_CHAR:
	case WM_SYSCHAR:
		return TRUE;
	}
	return CDialog::PreTranslateMessage( pMsg );
}

/////////////////////////////////////////////////////////////////////////////
// CControlsDlg

BEGIN_MESSAGE_MAP( CControlsDlg, CDialog )
	ON_BN_CLICKED( IDC_BUTTON_SETKEY, OnSetKey )
	ON_BN_CLICKED( IDC_BUTTON_ADDKEY, OnAddKey )
	ON_BN_CLICKED( IDC_BUTTON_CLEARKEYS, OnClearKeys )
	ON_BN_CLICKED( IDC_BUTTON_DEFAULTS, OnDefaults )
	ON_NOTIFY( NM_DBLCLK, IDC_LIST_BINDINGS, OnDblClkList )
END_MESSAGE_MAP()

CControlsDlg::CControlsDlg( CWnd *pParent /*=NULL*/ )
	: CDialog( CControlsDlg::IDD, pParent ) {
}

void CControlsDlg::DoDataExchange( CDataExchange *pDX ) {
	CDialog::DoDataExchange( pDX );
	DDX_Control( pDX, IDC_LIST_BINDINGS, m_List );
}

BOOL CControlsDlg::OnInitDialog() {
	CDialog::OnInitDialog();

	char szPath[MAX_PATH];
	if( fkbm_GetIniPath( szPath, sizeof( szPath ) ) ) {
		m_sIniPath = szPath;
	}

	m_List.SetExtendedStyle( m_List.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES );
	m_List.InsertColumn( 0, "Action", LVCFMT_LEFT, 170 );
	m_List.InsertColumn( 1, "Keys", LVCFMT_LEFT, 300 );

	LoadFromIni();
	FillList();
	m_List.SetItemState( 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED );

	return TRUE;
}

void CControlsDlg::LoadFromIni( void ) {
	char szValue[256];

	m_aEntries.RemoveAll();
	for( int nSet = 0; nSet < 2; nSet++ ) {
		cchar *pszSection = nSet ? FKBM_INI_SECTION_MENU : FKBM_INI_SECTION_BINDINGS;
		u32 nCount = fkbm_GetActionCount( nSet );
		for( u32 i = 0; i < nCount; i++ ) {
			Entry_t Entry;
			Entry.bMenu = nSet;
			Entry.nAction = i;
			// A missing key means the default (the game writes it on its next run).
			GetPrivateProfileString( pszSection, fkbm_GetActionName( nSet, i ), fkbm_GetActionDefault( nSet, i ),
									 szValue, sizeof( szValue ), m_sIniPath );
			CString asKeys[FKBM_MAX_BINDINGS_PER_ACTION];
			int nKeys = _SplitKeys( CString( szValue ), asKeys );
			Entry.sKeys = _JoinKeys( asKeys, nKeys );
			m_aEntries.Add( Entry );
		}
	}

	GetPrivateProfileString( FKBM_INI_SECTION_MOUSE, "Sensitivity", _DEFAULT_SENSITIVITY, szValue, sizeof( szValue ), m_sIniPath );
	SetDlgItemText( IDC_EDIT_SENSITIVITY, szValue );
	CheckDlgButton( IDC_CHECK_INVERTY, GetPrivateProfileInt( FKBM_INI_SECTION_MOUSE, "InvertY", 0, m_sIniPath ) ? BST_CHECKED : BST_UNCHECKED );
}

void CControlsDlg::FillList( void ) {
	m_List.DeleteAllItems();
	for( int i = 0; i < m_aEntries.GetSize(); i++ ) {
		m_List.InsertItem( i, _ActionLabel( m_aEntries[i].bMenu, m_aEntries[i].nAction ) );
		RefreshRow( i );
	}
}

void CControlsDlg::RefreshRow( int nRow ) {
	CString asKeys[FKBM_MAX_BINDINGS_PER_ACTION];
	int nKeys = _SplitKeys( m_aEntries[nRow].sKeys, asKeys );
	CString sShown;

	for( int i = 0; i < nKeys; i++ ) {
		if( i ) {
			sShown += ", ";
		}
		sShown += asKeys[i];
	}
	m_List.SetItemText( nRow, 1, nKeys ? sShown : CString( "(unbound)" ) );
}

int CControlsDlg::GetSelectedRow( void ) {
	POSITION Pos = m_List.GetFirstSelectedItemPosition();
	return Pos ? m_List.GetNextSelectedItem( Pos ) : -1;
}

void CControlsDlg::CaptureForSelected( BOOL bAdd ) {
	int nRow = GetSelectedRow();
	if( nRow < 0 ) {
		return;
	}

	Entry_t &Entry = m_aEntries[nRow];
	CKeyCaptureDlg CaptureDlg( _ActionLabel( Entry.bMenu, Entry.nAction ), this );
	if( CaptureDlg.DoModal() != IDOK ) {
		return;
	}

	CString sName = fkbm_GetCodeName( CaptureDlg.m_nCode );
	if( !bAdd ) {
		Entry.sKeys = sName;
	} else {
		CString asKeys[FKBM_MAX_BINDINGS_PER_ACTION];
		int nKeys = _SplitKeys( Entry.sKeys, asKeys );
		for( int i = 0; i < nKeys; i++ ) {
			if( fkbm_ParseCodeName( asKeys[i] ) == CaptureDlg.m_nCode ) {
				return;	// already bound
			}
		}
		if( nKeys == FKBM_MAX_BINDINGS_PER_ACTION ) {
			MessageBox( "An action can have at most four keys. Use Set to replace them.", "Keyboard & Mouse", MB_OK | MB_ICONINFORMATION );
			return;
		}
		asKeys[nKeys++] = sName;
		Entry.sKeys = _JoinKeys( asKeys, nKeys );
	}
	RefreshRow( nRow );
}

void CControlsDlg::OnSetKey() {
	CaptureForSelected( FALSE );
}

void CControlsDlg::OnAddKey() {
	CaptureForSelected( TRUE );
}

void CControlsDlg::OnDblClkList( NMHDR *pNMHDR, LRESULT *pResult ) {
	CaptureForSelected( FALSE );
	*pResult = 0;
}

void CControlsDlg::OnClearKeys() {
	int nRow = GetSelectedRow();
	if( nRow >= 0 ) {
		m_aEntries[nRow].sKeys = "";
		RefreshRow( nRow );
	}
}

void CControlsDlg::OnDefaults() {
	if( MessageBox( "Reset every key binding and the mouse settings to their defaults?", "Keyboard & Mouse", MB_YESNO | MB_ICONQUESTION ) != IDYES ) {
		return;
	}
	for( int i = 0; i < m_aEntries.GetSize(); i++ ) {
		m_aEntries[i].sKeys = fkbm_GetActionDefault( m_aEntries[i].bMenu, m_aEntries[i].nAction );
		RefreshRow( i );
	}
	SetDlgItemText( IDC_EDIT_SENSITIVITY, _DEFAULT_SENSITIVITY );
	CheckDlgButton( IDC_CHECK_INVERTY, BST_UNCHECKED );
}

void CControlsDlg::OnOK() {
	CString sSensitivity;
	GetDlgItemText( IDC_EDIT_SENSITIVITY, sSensitivity );
	double fSensitivity = atof( sSensitivity );
	if( fSensitivity <= 0.0 || fSensitivity > 100.0 ) {
		MessageBox( "Mouse sensitivity must be a number above 0 (2.5 is the default).", "Keyboard & Mouse", MB_OK | MB_ICONWARNING );
		GetDlgItem( IDC_EDIT_SENSITIVITY )->SetFocus();
		return;
	}

	if( m_sIniPath.IsEmpty() ) {
		CDialog::OnOK();
		return;
	}

	for( int i = 0; i < m_aEntries.GetSize(); i++ ) {
		const Entry_t &Entry = m_aEntries[i];
		WritePrivateProfileString( Entry.bMenu ? FKBM_INI_SECTION_MENU : FKBM_INI_SECTION_BINDINGS,
								   fkbm_GetActionName( Entry.bMenu, Entry.nAction ), Entry.sKeys, m_sIniPath );
	}

	CString sValue;
	sValue.Format( "%g", fSensitivity );
	WritePrivateProfileString( FKBM_INI_SECTION_MOUSE, "Sensitivity", sValue, m_sIniPath );
	WritePrivateProfileString( FKBM_INI_SECTION_MOUSE, "InvertY", IsDlgButtonChecked( IDC_CHECK_INVERTY ) ? "1" : "0", m_sIniPath );

	CDialog::OnOK();
}
