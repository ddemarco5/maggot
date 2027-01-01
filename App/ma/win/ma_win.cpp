// ma_win.cpp : Defines the class behaviors for the application.
//

#include "stdafx.h"
#include "ma_win.h"
#include "ma_winDlg.h"
#include "fmovie2.h"
#include "frenderback.h"
#include "picturerun.h"
#include "rendererswitch.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

// public vars
cchar *Mawin_pszExeName;
BOOL Mawin_bAutoRun;
BOOL Mawin_bAutoPlay;
BOOL Mawin_bPlayerMode;
char Mawin_pszFullAppPath[256];

/////////////////////////////////////////////////////////////////////////////
// CMa_winApp

BEGIN_MESSAGE_MAP(CMa_winApp, CWinApp)
	//{{AFX_MSG_MAP(CMa_winApp)
	//}}AFX_MSG
//	ON_COMMAND(ID_HELP, CWinApp::OnHelp) removed to disable F1 trying to bring up the help file
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CMa_winApp construction

CMa_winApp::CMa_winApp()
{
	m_hMutex = NULL;			// PC port
	m_bOtherStarted = FALSE;	// PC port
	m_nOtherExitCode = 0;		// PC port
}

/////////////////////////////////////////////////////////////////////////////
// The one and only CMa_winApp object

CMa_winApp theApp;

/////////////////////////////////////////////////////////////////////////////
// CMa_winApp initialization

BOOL CMa_winApp::InitInstance()
{
//	afxMemDF |= (checkAlwaysMemDF);

	AfxEnableControlContainer();

	// Standard initialization
	// PC port: the same for the programs of both renderers, so that only one of them can run
	Mawin_pszExeName = "ma_win";
	Mawin_bAutoRun = FALSE;

	// grab the full module filename
	GetModuleFileName( NULL, Mawin_pszFullAppPath, 256 ); 

	// see if the autorun parameter has been passed in
	CString sAutoRun = "autorun";
	CString sCmdLine = m_lpCmdLine;
	sCmdLine.MakeLower();
	if( sCmdLine.Find( sAutoRun ) != -1 ) {
		Mawin_bAutoRun = TRUE;
	}

	// PC port: "play" (or -play, /play) runs the game like autorun but boots
	// into the retail front end rather than Development Mode.
	// Without "dev" (or "autorun", which boots Development Mode) players get the
	// launcher and never see the development shell.
	Mawin_bAutoPlay = FALSE;
	Mawin_bPlayerMode = !Mawin_bAutoRun;
	{
		int nPos = 0;
		CString sToken;
		while( ( sToken = sCmdLine.Tokenize( " \t", nPos ) ) != "" ) {
			sToken.TrimLeft( "-/" );
			if( sToken == "play" ) {
				Mawin_bAutoRun = TRUE;
				Mawin_bAutoPlay = TRUE;
				Mawin_bPlayerMode = TRUE;
			} else if( sToken == "dev" ) {
				Mawin_bPlayerMode = FALSE;
			}
		}
	}

	// PC port: "pictures" plays a level by itself and saves pictures (picturerun.h)
	cchar *pszPictureProblem;
	if( !picturerun_ReadCommandLine( __argc, __argv, &pszPictureProblem ) ) {
		::MessageBox( NULL, pszPictureProblem, "Picture run", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND );
		return FALSE;
	}
	if( picturerun_IsActive() ) {
		Mawin_bAutoRun = TRUE;
		Mawin_bAutoPlay = FALSE;
		Mawin_bPlayerMode = FALSE;
	}

	// PC port: the other program may have the renderer that the player wants. A picture run
	// waits for it, because whoever started it wants to know how it went.
	if( rendererswitch_StartOther( m_lpCmdLine, picturerun_IsActive(), &m_nOtherExitCode ) ) {
		m_bOtherStarted = TRUE;
		return FALSE;
	}

	// limit this app to 1 instance, if it is already running bring it forward
	// PC port: but a picture run can go on beside the game, or beside another run
	m_hMutex = ::CreateMutex( NULL, TRUE, Mawin_pszExeName );
	if( GetLastError() == ERROR_ALREADY_EXISTS && !picturerun_IsActive() ) {
		CWnd *pPrevWnd = CWnd::GetDesktopWindow()->GetWindow( GW_CHILD );
		while( pPrevWnd ) {
			if( ::GetProp( pPrevWnd->GetSafeHwnd(), Mawin_pszExeName )) {
				if( pPrevWnd->IsIconic() ) {
					pPrevWnd->ShowWindow( SW_RESTORE );
				}
				pPrevWnd->SetForegroundWindow();
				pPrevWnd->GetLastActivePopup()->SetForegroundWindow();
				return FALSE;
			}
			pPrevWnd = pPrevWnd->GetWindow( GW_HWNDNEXT );
		}
		::MessageBox( NULL, "This app is already running.\nIt could not be found to activate it, however.", "App Already Running", MB_OK );
		return FALSE;
	}

	// PC port: not every PC can use both renderers.
	cchar *pszProblem = frenderback_GetProblem();
	if( pszProblem ) {
		::MessageBox( NULL, CString( pszProblem ) + "\n\nTo play with Direct3D 9 instead, set RENDERER=dx9 under [VIDEO] in ma_win.ini.", "Graphics", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND );
		return FALSE;
	}

	// PC port: the movies need FFmpeg, which the game doesn't come with.
	pszProblem = fmovie2_GetProblem();
	if( pszProblem && !picturerun_IsActive() ) {
		::MessageBox( NULL, CString( pszProblem ) + "\n\nThe game will run without movies.", "Movies", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND );
	}

	CMa_winDlg dlg;
	m_pMainWnd = &dlg;
	int nResponse = dlg.DoModal();
	if (nResponse == IDOK)
	{
	}
	else if (nResponse == IDCANCEL)
	{
	}

	// Since the dialog has been closed, return FALSE so that we exit the
	//  application, rather than start the application's message pump.
	return FALSE;
}

int CMa_winApp::ExitInstance() {
	if( m_hMutex ) {
		CloseHandle( m_hMutex );
	}
	const int nExitCode = CWinApp::ExitInstance();
	if( m_bOtherStarted ) {
		return m_nOtherExitCode;	// PC port
	}
	return picturerun_IsActive() ? !picturerun_IsDone() : nExitCode;	// PC port
}
