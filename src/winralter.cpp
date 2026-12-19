// winralter.cpp: Defines the class behaviors for the application

#include "winralter.h"
#include "winralter_dlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

namespace winralter {
	namespace {
		BOOL CALLBACK find_winralter_dialog(HWND window, LPARAM context) {
			if (::GetPropW(window, winralter_dialog_property) == nullptr)
				return TRUE;

			*reinterpret_cast<HWND*>(context) = window;
			return FALSE;
		}
	}


	UINT WM_WINRALTER_ACTIVATE =
		::RegisterWindowMessageW(L"winralter.activate.1");
	BEGIN_MESSAGE_MAP(CWinRAlterApp, CWinApp)
		//{{AFX_MSG_MAP(CWinRAlterApp)
		//}}AFX_MSG
		//ON_COMMAND(ID_HELP, CWinApp::OnHelp)	
	END_MESSAGE_MAP()

	CWinRAlterApp::CWinRAlterApp() { }

	/* The one and only CWinRAlterApp object */
	CWinRAlterApp the_app;

	BOOL CWinRAlterApp::InitInstance() {
		// Standard initialization

#ifdef _AFXDLL
	// CWinApp::Enable3dControls is no longer needed.You should remove this call
	// Enable3dControls();			// Call this when using MFC in a shared DLL
#else
		Enable3dControlsStatic();	// Call this when linking to MFC statically
#endif
		// All launchers obtain the same event before checking the instance mutex.
		const HANDLE ready = ::CreateEventW(
			nullptr, TRUE, FALSE, L"Local\\WinRAlter.DialogReady");
		if (ready == nullptr)
			return FALSE;

		const HANDLE instance = ::CreateMutexW(
			nullptr, FALSE, L"Local\\WinRAlter.SingleInstance");
		const DWORD mutex_error = ::GetLastError();
		if (instance == nullptr) {
			::CloseHandle(ready);
			return FALSE;
		}

		if (mutex_error == ERROR_ALREADY_EXISTS) {
			if (::WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0) {
				HWND window = nullptr;
				::EnumWindows(find_winralter_dialog, reinterpret_cast<LPARAM>(&window));
				DWORD process_id = 0;
				if (window && ::GetWindowThreadProcessId(window, &process_id)) {
					::AllowSetForegroundWindow(process_id);
					::PostMessageW(window, WM_WINRALTER_ACTIVATE, 0, 0);
				}
			}
			::CloseHandle(instance);
			::CloseHandle(ready);
			return FALSE;
		}

		cwinralter_dlg dlg(ready);
		m_pMainWnd = &dlg;
		dlg.DoModal();
		::ResetEvent(ready);
		::CloseHandle(instance);
		::CloseHandle(ready);
		/* Since the dialog has been closed, return FALSE so that we exit the
		   application, rather than start the application's message pump		*/
		return false;
	} // InitInstance
}