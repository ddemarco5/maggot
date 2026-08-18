//////////////////////////////////////////////////////////////////////////////////////
// crashlog.cpp - Unhandled-exception logger for the PC port.
//
// On any unhandled SEH exception, writes crash.log beside the executable with
// the exception code/address and a symbolized x86 stack walk (dbghelp), using
// the .pdb produced by the build. Installed by a global constructor, so simply
// linking this file into the exe enables it.
//////////////////////////////////////////////////////////////////////////////////////

#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>

#pragma comment( lib, "dbghelp.lib" )

static LONG WINAPI _CrashFilter( EXCEPTION_POINTERS *pInfo )
{
    char szPath[MAX_PATH];
    GetModuleFileNameA( NULL, szPath, MAX_PATH );
    char *pszSlash = strrchr( szPath, '\\' );
    strcpy( pszSlash ? pszSlash + 1 : szPath, "crash.log" );

    FILE *pFile = fopen( szPath, "wt" );
    if ( !pFile )
    {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    EXCEPTION_RECORD *pRec = pInfo->ExceptionRecord;
    fprintf( pFile, "Unhandled exception 0x%08lx at 0x%p\n",
             pRec->ExceptionCode, pRec->ExceptionAddress );
    if ( pRec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && pRec->NumberParameters >= 2 )
    {
        fprintf( pFile, "Access violation %s address 0x%p\n",
                 pRec->ExceptionInformation[0] ? "writing" : "reading",
                 (void *)pRec->ExceptionInformation[1] );
    }

    HANDLE hProcess = GetCurrentProcess();
    SymSetOptions( SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS );
    SymInitialize( hProcess, NULL, TRUE );

    CONTEXT Context = *pInfo->ContextRecord;
    STACKFRAME64 Frame;
    memset( &Frame, 0, sizeof( Frame ) );
    Frame.AddrPC.Offset    = Context.Eip;
    Frame.AddrPC.Mode      = AddrModeFlat;
    Frame.AddrFrame.Offset = Context.Ebp;
    Frame.AddrFrame.Mode   = AddrModeFlat;
    Frame.AddrStack.Offset = Context.Esp;
    Frame.AddrStack.Mode   = AddrModeFlat;

    // A call through a NULL pointer leaves nothing to walk from: the return
    // address is sitting on top of the stack, so start there instead.
    if ( Context.Eip == 0 )
    {
        const DWORD *pnStack = (const DWORD *)Context.Esp;

        if ( !IsBadReadPtr( pnStack, sizeof( DWORD ) ) )
        {
            fprintf( pFile, "Called through a NULL pointer; resuming the walk at the caller.\n" );
            Frame.AddrPC.Offset = pnStack[0];
            Context.Eip         = pnStack[0];
        }
    }

    fprintf( pFile, "\nStack:\n" );
    for ( int i = 0; i < 64; i++ )
    {
        if ( !StackWalk64( IMAGE_FILE_MACHINE_I386, hProcess, GetCurrentThread(),
                           &Frame, &Context, NULL, SymFunctionTableAccess64,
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

    fclose( pFile );
    return EXCEPTION_CONTINUE_SEARCH;   // let WER/debugger see it too
}

struct CrashLogInstaller_t
{
    CrashLogInstaller_t() { SetUnhandledExceptionFilter( _CrashFilter ); }
};
static CrashLogInstaller_t _CrashLogInstaller;
