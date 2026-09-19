//////////////////////////////////////////////////////////////////////////////////////
// SoundDlg.h - PC port: the sound output setting ([AUDIO] OUTPUT).
//
// Picks how the game plays sound: the port's original DirectSound path
// ("Classic", stereo) or OpenAL Soft following Windows, on stereo speakers,
// headphones with HRTF 3D audio, or 5.1 / 7.1 surround (see fdx8openal.h).
// The audio system opens its device when the game starts, so a change applies
// the next time it does.
//////////////////////////////////////////////////////////////////////////////////////
#if !defined(_SOUNDDLG_H_)
#define _SOUNDDLG_H_

#if _MSC_VER > 1000
#pragma once
#endif

#include "fang.h"
#include "resource.h"

class CSoundDlg : public CDialog
{
public:
	CSoundDlg( CWnd *pParent = NULL );

	enum { IDD = IDD_SOUND };

protected:
	CComboBox m_ComboOutput;

	virtual void DoDataExchange( CDataExchange *pDX );
	virtual BOOL OnInitDialog();
	virtual void OnOK();
	afx_msg void OnSelChangeOutput();
	DECLARE_MESSAGE_MAP()

	void ShowDescription( void );
};

#endif
