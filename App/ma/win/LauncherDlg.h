//////////////////////////////////////////////////////////////////////////////////////
// LauncherDlg.h - PC port: the player-facing launcher.
//
// Started without "-dev", ma_win.exe keeps its development shell hidden and
// shows this instead: Play (the game's own front end), Video, Sound, Keyboard &
// Mouse and Exit. The shell still owns the engine and the game loop.
//////////////////////////////////////////////////////////////////////////////////////
#if !defined(_LAUNCHERDLG_H_)
#define _LAUNCHERDLG_H_

#if _MSC_VER > 1000
#pragma once
#endif

#include "resource.h"

class CMa_winDlg;

class CLauncherDlg : public CDialog
{
public:
	CLauncherDlg( CMa_winDlg *pShell, CWnd *pParent = NULL );

	enum { IDD = IDD_LAUNCHER };

protected:
	CMa_winDlg *m_pShell;
	HICON m_hIcon;
	CFont m_TitleFont, m_SubtitleFont;

	virtual BOOL OnInitDialog();
	afx_msg void OnVideo();
	afx_msg void OnControls();
	afx_msg void OnSound();
	DECLARE_MESSAGE_MAP()
};

#endif
