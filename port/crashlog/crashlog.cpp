//////////////////////////////////////////////////////////////////////////////////////
// crashlog.cpp - Crash and hang diagnostics for the PC port.
//
// Two facilities, both writing beside the executable and both relying only on
// the system dbghelp plus the .pdb the build already produces:
//
//   crash.log - written from an unhandled-exception filter: the exception
//               code/address and a symbolized stack walk. A call through a
//               NULL pointer leaves no frame to start from, so the walk
//               resumes at the return address on top of the stack.
//
//   hang.log  - written by a watchdog thread when the game loop stops calling
//               crashlog_Pet() for _HANG_TIMEOUT_MS. It suspends the game
//               thread, walks it, and lets it go again. This is how we get a
//               stack out of a wedged build without a debugger attached.
//
// Installed by a global constructor, so linking this file in is enough.
//////////////////////////////////////////////////////////////////////////////////////

#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>

#pragma comment( lib, "dbghelp.lib" )

// Level loads legitimately stall the loop for ~20s, so keep well clear of that.
#define _HANG_TIMEOUT_MS	45000

static volatile DWORD _nGameThreadId;
static volatile DWORD _nLastPetTicks;
static volatile LONG  _bHangReported;
static BOOL           _bSymbolsReady;

//////////////////////////////////////////////////////////////////////////////////////

static void _BuildLogPath( char *pszDest, const char *pszLeafName )
{
    GetModuleFileNameA( NULL, pszDest, MAX_PATH );
    char *pszSlash = strrchr( pszDest, '\\' );
    strcpy( pszSlash ? pszSlash + 1 : pszDest, pszLeafName );
}

static void _EnsureSymbols( void )
{
    if ( !_bSymbolsReady )
    {
        SymSetOptions( SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS );
        SymInitialize( GetCurrentProcess(), NULL, TRUE );
        _bSymbolsReady = TRUE;
    }
}

// The registers a stack walk starts from.
#if defined( _M_X64 )
    #define _MACHINE_TYPE       IMAGE_FILE_MACHINE_AMD64
    #define _CONTEXT_PC         Rip
    #define _CONTEXT_FRAME      Rbp
    #define _CONTEXT_STACK      Rsp
#else
    #define _MACHINE_TYPE       IMAGE_FILE_MACHINE_I386
    #define _CONTEXT_PC         Eip
    #define _CONTEXT_FRAME      Ebp
    #define _CONTEXT_STACK      Esp
#endif

// Walks one thread's stack and writes it symbolized. The context is modified
// in place by StackWalk64, so callers must pass a copy they own.
static void _WriteStack( FILE *pFile, HANDLE hThread, CONTEXT *pContext )
{
    HANDLE hProcess = GetCurrentProcess();

    _EnsureSymbols();

    STACKFRAME64 Frame;
    memset( &Frame, 0, sizeof( Frame ) );
    Frame.AddrPC.Offset    = pContext->_CONTEXT_PC;
    Frame.AddrPC.Mode      = AddrModeFlat;
    Frame.AddrFrame.Offset = pContext->_CONTEXT_FRAME;
    Frame.AddrFrame.Mode   = AddrModeFlat;
    Frame.AddrStack.Offset = pContext->_CONTEXT_STACK;
    Frame.AddrStack.Mode   = AddrModeFlat;

    // A call through a NULL pointer leaves nothing to walk from: the return
    // address is sitting on top of the stack, so start there instead.
    if ( pContext->_CONTEXT_PC == 0 )
    {
        const DWORD_PTR *pnStack = (const DWORD_PTR *)pContext->_CONTEXT_STACK;

        if ( !IsBadReadPtr( pnStack, sizeof( DWORD_PTR ) ) )
        {
            fprintf( pFile, "Called through a NULL pointer; resuming the walk at the caller.\n" );
            Frame.AddrPC.Offset   = pnStack[0];
            pContext->_CONTEXT_PC = pnStack[0];

#if defined( _M_X64 )
            // x64 has no frame pointer chain. The walk unwinds from the stack
            // pointer, so it has to be where it was before the call.
            Frame.AddrStack.Offset += sizeof( DWORD_PTR );
            pContext->_CONTEXT_STACK += sizeof( DWORD_PTR );
#endif
        }
    }

    fprintf( pFile, "\nStack:\n" );

    for ( int i = 0; i < 64; i++ )
    {
        if ( !StackWalk64( _MACHINE_TYPE, hProcess, hThread,
                           &Frame, pContext, NULL, SymFunctionTableAccess64,
                           SymGetModuleBase64, NULL ) || !Frame.AddrPC.Offset )
        {
            break;
        }

        char szSymBuf[sizeof( SYMBOL_INFO ) + 256];
        SYMBOL_INFO *pSym = (SYMBOL_INFO *)szSymBuf;
        pSym->SizeOfStruct = sizeof( SYMBOL_INFO );
        pSym->MaxNameLen = 255;
        DWORD64 nDisp64 = 0;

        char szModName[MAX_PATH] = "?";
        DWORD64 nModBase = SymGetModuleBase64( hProcess, Frame.AddrPC.Offset );
        if ( nModBase )
        {
            GetModuleFileNameA( (HMODULE)(DWORD_PTR)nModBase, szModName, MAX_PATH );
            char *psz = strrchr( szModName, '\\' );
            if ( psz ) memmove( szModName, psz + 1, strlen( psz + 1 ) + 1 );
        }

        if ( SymFromAddr( hProcess, Frame.AddrPC.Offset, &nDisp64, pSym ) )
        {
            IMAGEHLP_LINE64 Line;
            Line.SizeOfStruct = sizeof( Line );
            DWORD nLineDisp = 0;

            if ( SymGetLineFromAddr64( hProcess, Frame.AddrPC.Offset, &nLineDisp, &Line ) )
            {
                fprintf( pFile, "  %2d %s!%s+0x%I64x  [%s:%lu]\n",
                         i, szModName, pSym->Name, nDisp64, Line.FileName, Line.LineNumber );
            }
            else
            {
                fprintf( pFile, "  %2d %s!%s+0x%I64x\n", i, szModName, pSym->Name, nDisp64 );
            }
        }
        else
        {
            fprintf( pFile, "  %2d %s+0x%I64x\n", i, szModName,
                     Frame.AddrPC.Offset - nModBase );
        }
    }
}

//////////////////////////////////////////////////////////////////////////////////////
// Crash reporting
//////////////////////////////////////////////////////////////////////////////////////

static volatile LONG _bCrashReported;

static void _WriteCrashReport( EXCEPTION_POINTERS *pInfo, const char *pszWhen )
{
    char szPath[MAX_PATH];
    _BuildLogPath( szPath, "crash.log" );

    FILE *pFile = fopen( szPath, "wt" );
    if ( !pFile )
    {
        return;
    }

    EXCEPTION_RECORD *pRec = pInfo->ExceptionRecord;
    fprintf( pFile, "%s exception 0x%08lx at 0x%p\n",
             pszWhen, pRec->ExceptionCode, pRec->ExceptionAddress );
    if ( pRec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && pRec->NumberParameters >= 2 )
    {
        fprintf( pFile, "Access violation %s address 0x%p\n",
                 pRec->ExceptionInformation[0] ? "writing" : "reading",
                 (void *)pRec->ExceptionInformation[1] );
    }

    CONTEXT Context = *pInfo->ContextRecord;
    _WriteStack( pFile, GetCurrentThread(), &Context );

    fclose( pFile );
}

static LONG WINAPI _CrashFilter( EXCEPTION_POINTERS *pInfo )
{
    if ( InterlockedExchange( (LONG *)&_bCrashReported, 1 ) == 0 )
    {
        _WriteCrashReport( pInfo, "Unhandled" );
    }

    return EXCEPTION_CONTINUE_SEARCH;   // let WER/debugger see it too
}

// The game thread runs under MFC, whose message loop can catch structured
// exceptions before the unhandled filter above ever sees them - the process
// then unwinds and exits with no report written. A first-chance vectored
// handler runs before any of that, so the fault gets recorded either way.
// Only hard faults are logged, and the exception is always passed along
// untouched so normal handling is unaffected.
static LONG CALLBACK _VectoredHandler( EXCEPTION_POINTERS *pInfo )
{
    DWORD nCode = pInfo->ExceptionRecord->ExceptionCode;

    // Anything with the severity bits set to "error" is fatal enough to want a
    // report - that covers heap corruption (0xC0000374) and stack overflow as
    // well as the obvious access violations. C++ exceptions and the debugger
    // notifications are stepped over, since those are used deliberately.
    if ( ( nCode & 0xF0000000 ) == 0xC0000000 &&
         nCode != 0xE06D7363 /*C++ EH*/ &&
         nCode != EXCEPTION_BREAKPOINT &&
         nCode != EXCEPTION_SINGLE_STEP )
    {
        if ( InterlockedExchange( (LONG *)&_bCrashReported, 1 ) == 0 )
        {
            _WriteCrashReport( pInfo, "First-chance" );
        }
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

//////////////////////////////////////////////////////////////////////////////////////
// Hang watchdog
//////////////////////////////////////////////////////////////////////////////////////

// Called once per game-loop iteration to say the loop is still turning.
extern "C" void crashlog_Pet( void )
{
    _nGameThreadId = GetCurrentThreadId();
    _nLastPetTicks = GetTickCount();
    _bHangReported = 0;
}

static DWORD WINAPI _WatchdogThread( LPVOID pParam )
{
    (void)pParam;

    for ( ;; )
    {
        Sleep( 1000 );

        DWORD nThreadId = _nGameThreadId;

        if ( !nThreadId || _bHangReported )
        {
            continue;   // loop has not started yet, or this hang is already reported
        }

        if ( ( GetTickCount() - _nLastPetTicks ) < _HANG_TIMEOUT_MS )
        {
            continue;
        }

        if ( InterlockedExchange( (LONG *)&_bHangReported, 1 ) != 0 )
        {
            continue;
        }

        HANDLE hThread = OpenThread( THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
                                     FALSE, nThreadId );
        if ( !hThread )
        {
            continue;
        }

        if ( SuspendThread( hThread ) != (DWORD)-1 )
        {
            CONTEXT Context;
            memset( &Context, 0, sizeof( Context ) );
            Context.ContextFlags = CONTEXT_FULL;

            if ( GetThreadContext( hThread, &Context ) )
            {
                char szPath[MAX_PATH];
                _BuildLogPath( szPath, "hang.log" );

                FILE *pFile = fopen( szPath, "wt" );
                if ( pFile )
                {
                    fprintf( pFile, "Game loop has not ticked for %lu ms - stack of thread %lu:\n",
                             (unsigned long)( GetTickCount() - _nLastPetTicks ),
                             (unsigned long)nThreadId );
                    _WriteStack( pFile, hThread, &Context );
                    fclose( pFile );
                }
            }

            ResumeThread( hThread );
        }

        CloseHandle( hThread );
    }
}

//////////////////////////////////////////////////////////////////////////////////////

struct CrashLogInstaller_t
{
    CrashLogInstaller_t()
    {
        SetUnhandledExceptionFilter( _CrashFilter );
        AddVectoredExceptionHandler( 1 /*call first*/, _VectoredHandler );

        DWORD nThreadId;
        HANDLE hThread = CreateThread( NULL, 0, _WatchdogThread, NULL, 0, &nThreadId );
        if ( hThread )
        {
            CloseHandle( hThread );
        }
    }
};
static CrashLogInstaller_t _CrashLogInstaller;
