//////////////////////////////////////////////////////////////////////////////////////
// ControlsDlg.h - PC port: keyboard and mouse remapping for controls.ini.
//
// Lists every gameplay and menu action from fkbm (see fkbm.h), lets the user
// capture keys or mouse buttons for them, and edits the mouse settings. The
// game reads controls.ini when it starts running, so changes apply on the
// next Run.
//////////////////////////////////////////////////////////////////////////////////////
#if !defined(_CONTROLSDLG_H_)
#define _CONTROLSDLG_H_

#if _MSC_VER > 1000
#pragma once
#endif

#include "fang.h"
#include "resource.h"

class CKeyCaptureDlg : public CDialog
{
public:
	CKeyCaptureDlg( cchar *pszActionLabel, CWnd *pParent = NULL );

	enum { IDD = IDD_KEYCAPTURE };

	u32 m_nCode;	// captured fkbm code, valid after IDOK

protected:
	CString m_sActionLabel;

	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage( MSG *pMsg );
	BOOL Capture( u32 nCode );
};

class CControlsDlg : public CDialog
{
public:
	CControlsDlg( CWnd *pParent = NULL );

	enum { IDD = IDD_CONTROLS };

protected:
	struct Entry_t {
		BOOL bMenu;
		u32 nAction;
		CString sKeys;	// comma separated controls.ini key names
	};

	CListCtrl m_List;
	CArray<Entry_t, Entry_t &> m_aEntries;
	CString m_sIniPath;

	virtual void DoDataExchange( CDataExchange *pDX );
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	void LoadFromIni( void );
	void FillList( void );
	void RefreshRow( int nRow );
	int GetSelectedRow( void );
	void CaptureForSelected( BOOL bAdd );

	afx_msg void OnSetKey();
	afx_msg void OnAddKey();
	afx_msg void OnClearKeys();
	afx_msg void OnDefaults();
	afx_msg void OnDblClkList( NMHDR *pNMHDR, LRESULT *pResult );
	DECLARE_MESSAGE_MAP()
};

#endif
