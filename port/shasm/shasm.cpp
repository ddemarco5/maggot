//////////////////////////////////////////////////////////////////////////////////////
// shasm.cpp - Tiny ps.1.x / vs.1.x shader assembler.
//
// Replaces NVIDIA's nvasm for the Metal Arms PC port: assembles the .nvp/.nvv/.vsh
// sources in Lib/Fang2/dx into D3D SM1 token-stream bytecode, emitted as C headers
// (static const DWORD <symbol>[] = {...};).
//
// Supported surface (the union of what the Fang2 shaders use):
//   PS 1.1:  ps.1.1, def, tex, texcoord, texbem, texm3x2pad, texm3x2tex,
//            texm3x3pad, texm3x3tex, texm3x3vspec, mov, add, sub, mul, mad,
//            dp3, lrp, cnd  (+ _x2/_x4/_d2/_sat modifiers, '+' co-issue,
//            source mods: -x, 1-x, x_bx2, x_bias, .a/.rgb/.rgba masks)
//   VS 1.1:  vs.1.x, mov, add, sub, mul, mad, dp3, dp4, min, max, rcp, rsq,
//            sge, slt, dst, lit, m4x4  (c[N] and cN constants, oPos/oFog/oPts,
//            oD0/oD1, oT0-oT7)
//   Preprocessor: #include "file", object-like #define, ';' and '//' comments.
//
// DX9 compatibility: vs.1.0 sources are emitted as vs_1_1, and dcl_<usage>
// instructions are auto-generated for every input register the shader reads
// (mandatory in DX9). The register->usage mapping matches the DX8 vertex
// declaration converter in port/dx9shim/dx9shim.cpp.
//
// Usage: shasm <input.(nvp|nvv|vsh)> <output.h> <symbol>
//////////////////////////////////////////////////////////////////////////////////////

#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <map>

static std::string g_sSrcDir;

//////////////////////////////////////////////////////////////////////////////////////
// Source loading + preprocessing
//////////////////////////////////////////////////////////////////////////////////////

static bool _LoadLines( const std::string &sPath, std::vector<std::string> &aLines )
{
    FILE *pFile = fopen( sPath.c_str(), "rb" );
    if ( !pFile )
    {
        return false;
    }
    std::string sLine;
    int c;
    while ( (c = fgetc( pFile )) != EOF )
    {
        if ( c == '\r' ) continue;
        if ( c == '\n' ) { aLines.push_back( sLine ); sLine.clear(); }
        else sLine.push_back( (char)c );
    }
    if ( !sLine.empty() ) aLines.push_back( sLine );
    fclose( pFile );
    return true;
}

static void _StripComment( std::string &s )
{
    size_t n = s.find( ';' );
    if ( n != std::string::npos ) s.erase( n );
    n = s.find( "//" );
    if ( n != std::string::npos ) s.erase( n );
}

static std::string _Trim( const std::string &s )
{
    size_t a = s.find_first_not_of( " \t" );
    if ( a == std::string::npos ) return "";
    size_t b = s.find_last_not_of( " \t" );
    return s.substr( a, b - a + 1 );
}

// Recursively load + preprocess into a flat statement list.
static bool _Preprocess( const std::string &sPath, std::map<std::string,std::string> &defines, std::vector<std::string> &aOut )
{
    std::vector<std::string> aLines;
    if ( !_LoadLines( sPath, aLines ) )
    {
        fprintf( stderr, "shasm: cannot open %s\n", sPath.c_str() );
        return false;
    }

    for ( size_t i = 0; i < aLines.size(); i++ )
    {
        std::string s = aLines[i];
        _StripComment( s );
        s = _Trim( s );
        if ( s.empty() ) continue;

        if ( s[0] == '#' )
        {
            char szA[256] = {0}, szB[256] = {0};
            if ( sscanf( s.c_str(), "#include \"%255[^\"]\"", szA ) == 1 )
            {
                if ( !_Preprocess( g_sSrcDir + szA, defines, aOut ) )
                {
                    return false;
                }
            }
            else if ( sscanf( s.c_str(), "#define %255s %255[^\n]", szA, szB ) == 2 )
            {
                defines[szA] = _Trim( szB );
            }
            // bare "#define X" (no value) and anything else: ignore
            continue;
        }
        aOut.push_back( s );
    }
    return true;
}

// Token-wise macro substitution (repeat until stable).
static std::string _Substitute( const std::string &sIn, const std::map<std::string,std::string> &defines )
{
    std::string s = sIn;
    for ( int nPass = 0; nPass < 8; nPass++ )
    {
        std::string sOut;
        bool bChanged = false;
        size_t i = 0;
        while ( i < s.size() )
        {
            if ( isalpha( (unsigned char)s[i] ) || s[i] == '_' )
            {
                size_t j = i;
                while ( j < s.size() && (isalnum( (unsigned char)s[j] ) || s[j] == '_') ) j++;
                std::string tok = s.substr( i, j - i );
                std::map<std::string,std::string>::const_iterator it = defines.find( tok );
                if ( it != defines.end() )
                {
                    sOut += it->second;
                    bChanged = true;
                }
                else
                {
                    sOut += tok;
                }
                i = j;
            }
            else
            {
                sOut.push_back( s[i++] );
            }
        }
        s = sOut;
        if ( !bChanged ) break;
    }
    return s;
}

//////////////////////////////////////////////////////////////////////////////////////
// Operand parsing
//////////////////////////////////////////////////////////////////////////////////////

// Canonical DX8 input register -> DX9 dcl usage (must match dx9shim.cpp).
static const struct { BYTE nUsage; BYTE nUsageIndex; } _aRegToUsage[17] =
{
    { D3DDECLUSAGE_POSITION,     0 }, { D3DDECLUSAGE_BLENDWEIGHT,  0 },
    { D3DDECLUSAGE_BLENDINDICES, 0 }, { D3DDECLUSAGE_NORMAL,       0 },
    { D3DDECLUSAGE_PSIZE,        0 }, { D3DDECLUSAGE_COLOR,        0 },
    { D3DDECLUSAGE_COLOR,        1 }, { D3DDECLUSAGE_TEXCOORD,     0 },
    { D3DDECLUSAGE_TEXCOORD,     1 }, { D3DDECLUSAGE_TEXCOORD,     2 },
    { D3DDECLUSAGE_TEXCOORD,     3 }, { D3DDECLUSAGE_TEXCOORD,     4 },
    { D3DDECLUSAGE_TEXCOORD,     5 }, { D3DDECLUSAGE_TEXCOORD,     6 },
    { D3DDECLUSAGE_TEXCOORD,     7 }, { D3DDECLUSAGE_POSITION,     1 },
    { D3DDECLUSAGE_NORMAL,       1 },
};

struct Operand_t
{
    DWORD nRegType;     // D3DSPR_*
    DWORD nRegNum;
    DWORD nWriteMask;   // dest
    DWORD nSwizzle;     // src (8 bits, 2 per component)
    DWORD nSrcMod;      // D3DSPSM_*
};

static bool g_bPixelShader = false;
static DWORD g_nInputRegsUsed = 0;   // bitmask of v# registers read (VS)

static int _CompIndex( char c )
{
    switch ( tolower( c ) )
    {
        case 'x': case 'r': return 0;
        case 'y': case 'g': return 1;
        case 'z': case 'b': return 2;
        case 'w': case 'a': return 3;
    }
    return -1;
}

// Parses "reg[.swiz]" with optional prefix modifiers already stripped.
static bool _ParseRegCore( std::string s, Operand_t &op )
{
    op.nRegType = (DWORD)-1;
    op.nRegNum = 0;

    s = _Trim( s );
    if ( s.empty() ) return false;

    std::string sSwiz;
    size_t nDot = s.find( '.' );
    if ( nDot != std::string::npos )
    {
        sSwiz = s.substr( nDot + 1 );
        s = _Trim( s.substr( 0, nDot ) );
    }

    if ( s == "oPos" )      { op.nRegType = D3DSPR_RASTOUT; op.nRegNum = 0; }
    else if ( s == "oFog" ) { op.nRegType = D3DSPR_RASTOUT; op.nRegNum = 1; }
    else if ( s == "oPts" ) { op.nRegType = D3DSPR_RASTOUT; op.nRegNum = 2; }
    else if ( s.size() >= 3 && s[0] == 'o' && s[1] == 'D' )
    {
        op.nRegType = D3DSPR_ATTROUT; op.nRegNum = atoi( s.c_str() + 2 );
    }
    else if ( s.size() >= 3 && s[0] == 'o' && s[1] == 'T' )
    {
        op.nRegType = D3DSPR_TEXCRDOUT; op.nRegNum = atoi( s.c_str() + 2 );
    }
    else if ( s[0] == 'r' )
    {
        op.nRegType = D3DSPR_TEMP; op.nRegNum = atoi( s.c_str() + 1 );
    }
    else if ( s[0] == 'v' )
    {
        op.nRegType = D3DSPR_INPUT; op.nRegNum = atoi( s.c_str() + 1 );
    }
    else if ( s[0] == 't' )
    {
        // VS: t is not used; PS: texture register
        op.nRegType = D3DSPR_TEXTURE; op.nRegNum = atoi( s.c_str() + 1 );
    }
    else if ( s[0] == 'c' )
    {
        op.nRegType = D3DSPR_CONST;
        if ( s.size() > 1 && s[1] == '[' )
        {
            op.nRegNum = atoi( s.c_str() + 2 );      // c[N]
        }
        else
        {
            op.nRegNum = atoi( s.c_str() + 1 );      // cN
        }
    }
    else
    {
        return false;
    }

    // Swizzle / write mask
    op.nWriteMask = D3DSP_WRITEMASK_ALL;
    op.nSwizzle = D3DVS_NOSWIZZLE;
    if ( !sSwiz.empty() )
    {
        // Write mask form
        DWORD nMask = 0;
        bool bMaskValid = true;
        for ( size_t i = 0; i < sSwiz.size(); i++ )
        {
            int nComp = _CompIndex( sSwiz[i] );
            if ( nComp < 0 ) { bMaskValid = false; break; }
            nMask |= (D3DSP_WRITEMASK_0 << nComp);
        }
        if ( bMaskValid && nMask )
        {
            op.nWriteMask = nMask;
        }

        // Swizzle form (incomplete swizzles repeat the last component)
        DWORD nComps[4];
        size_t nCount = 0;
        for ( size_t i = 0; i < sSwiz.size() && nCount < 4; i++ )
        {
            int nComp = _CompIndex( sSwiz[i] );
            if ( nComp < 0 ) return false;
            nComps[nCount++] = (DWORD)nComp;
        }
        if ( nCount == 0 ) return false;
        for ( size_t i = nCount; i < 4; i++ )
        {
            nComps[i] = nComps[nCount - 1];
        }
        op.nSwizzle = (nComps[0] << (D3DVS_SWIZZLE_SHIFT))
                    | (nComps[1] << (D3DVS_SWIZZLE_SHIFT + 2))
                    | (nComps[2] << (D3DVS_SWIZZLE_SHIFT + 4))
                    | (nComps[3] << (D3DVS_SWIZZLE_SHIFT + 6));
        op.nSwizzle &= D3DVS_SWIZZLE_MASK;
    }
    return true;
}

static bool _ParseSrc( std::string s, Operand_t &op )
{
    op.nSrcMod = D3DSPSM_NONE;
    s = _Trim( s );

    if ( s.size() > 2 && s.compare( 0, 2, "1-" ) == 0 )
    {
        op.nSrcMod = D3DSPSM_COMP;
        s = _Trim( s.substr( 2 ) );
    }
    else if ( !s.empty() && s[0] == '-' )
    {
        op.nSrcMod = D3DSPSM_NEG;
        s = _Trim( s.substr( 1 ) );
    }

    // Suffix modifiers: reg_bx2, reg_bias, reg_x2 (may carry swizzle after)
    size_t nUnd;
    if ( (nUnd = s.find( "_bx2" )) != std::string::npos )
    {
        op.nSrcMod = (op.nSrcMod == D3DSPSM_NEG) ? D3DSPSM_SIGNNEG : D3DSPSM_SIGN;
        s.erase( nUnd, 4 );
    }
    else if ( (nUnd = s.find( "_bias" )) != std::string::npos )
    {
        op.nSrcMod = (op.nSrcMod == D3DSPSM_NEG) ? D3DSPSM_BIASNEG : D3DSPSM_BIAS;
        s.erase( nUnd, 5 );
    }
    else if ( (nUnd = s.find( "_x2" )) != std::string::npos )
    {
        op.nSrcMod = (op.nSrcMod == D3DSPSM_NEG) ? D3DSPSM_X2NEG : D3DSPSM_X2;
        s.erase( nUnd, 3 );
    }

    if ( !_ParseRegCore( s, op ) )
    {
        return false;
    }
    if ( !g_bPixelShader && op.nRegType == D3DSPR_INPUT && op.nRegNum < 17 )
    {
        g_nInputRegsUsed |= (1u << op.nRegNum);
    }
    return true;
}

static DWORD _EmitDest( const Operand_t &op, DWORD nDstMod )
{
    return 0x80000000
         | ((op.nRegType << D3DSP_REGTYPE_SHIFT) & D3DSP_REGTYPE_MASK)
         | ((op.nRegType << D3DSP_REGTYPE_SHIFT2) & D3DSP_REGTYPE_MASK2)
         | (op.nRegNum & D3DSP_REGNUM_MASK)
         | op.nWriteMask
         | nDstMod;
}

static DWORD _EmitSrc( const Operand_t &op )
{
    return 0x80000000
         | ((op.nRegType << D3DSP_REGTYPE_SHIFT) & D3DSP_REGTYPE_MASK)
         | ((op.nRegType << D3DSP_REGTYPE_SHIFT2) & D3DSP_REGTYPE_MASK2)
         | (op.nRegNum & D3DSP_REGNUM_MASK)
         | op.nSwizzle
         | op.nSrcMod;
}

//////////////////////////////////////////////////////////////////////////////////////
// Instruction table
//////////////////////////////////////////////////////////////////////////////////////

struct OpInfo_t
{
    const char *szName;
    DWORD       nOpcode;
    int         nArgs;      // total operands incl. dest
    bool        bPS, bVS;
};

static const OpInfo_t _aOps[] =
{
    { "mov",          D3DSIO_MOV,          2, true,  true  },
    { "add",          D3DSIO_ADD,          3, true,  true  },
    { "sub",          D3DSIO_SUB,          3, true,  true  },
    { "mul",          D3DSIO_MUL,          3, true,  true  },
    { "mad",          D3DSIO_MAD,          4, true,  true  },
    { "dp3",          D3DSIO_DP3,          3, true,  true  },
    { "dp4",          D3DSIO_DP4,          3, false, true  },
    { "min",          D3DSIO_MIN,          3, false, true  },
    { "max",          D3DSIO_MAX,          3, false, true  },
    { "rcp",          D3DSIO_RCP,          2, false, true  },
    { "rsq",          D3DSIO_RSQ,          2, false, true  },
    { "sge",          D3DSIO_SGE,          3, false, true  },
    { "slt",          D3DSIO_SLT,          3, false, true  },
    { "dst",          D3DSIO_DST,          3, false, true  },
    { "lit",          D3DSIO_LIT,          2, false, true  },
    { "m4x4",         D3DSIO_M4x4,         3, false, true  },
    { "m4x3",         D3DSIO_M4x3,         3, false, true  },
    { "m3x3",         D3DSIO_M3x3,         3, false, true  },
    { "lrp",          D3DSIO_LRP,          4, true,  false },
    { "cnd",          D3DSIO_CND,          4, true,  false },
    { "tex",          D3DSIO_TEX,          1, true,  false },
    { "texcoord",     D3DSIO_TEXCOORD,     1, true,  false },
    { "texbem",       D3DSIO_TEXBEM,       2, true,  false },
    { "texm3x2pad",   D3DSIO_TEXM3x2PAD,   2, true,  false },
    { "texm3x2tex",   D3DSIO_TEXM3x2TEX,   2, true,  false },
    { "texm3x3pad",   D3DSIO_TEXM3x3PAD,   2, true,  false },
    { "texm3x3tex",   D3DSIO_TEXM3x3TEX,   2, true,  false },
    { "texm3x3vspec", D3DSIO_TEXM3x3VSPEC, 2, true,  false },
};

//////////////////////////////////////////////////////////////////////////////////////
// Assembler
//////////////////////////////////////////////////////////////////////////////////////

static bool _SplitArgs( const std::string &s, std::vector<std::string> &aArgs )
{
    std::string sCur;
    int nBracket = 0;
    for ( size_t i = 0; i < s.size(); i++ )
    {
        char c = s[i];
        if ( c == '[' ) nBracket++;
        if ( c == ']' ) nBracket--;
        if ( c == ',' && nBracket == 0 )
        {
            aArgs.push_back( _Trim( sCur ) );
            sCur.clear();
        }
        else
        {
            sCur.push_back( c );
        }
    }
    if ( !_Trim( sCur ).empty() )
    {
        aArgs.push_back( _Trim( sCur ) );
    }
    return true;
}

int main( int argc, char **argv )
{
    if ( argc != 4 )
    {
        fprintf( stderr, "usage: shasm <input> <output.h> <symbol>\n" );
        return 1;
    }

    std::string sIn = argv[1], sOut = argv[2], sSym = argv[3];

    size_t nSlash = sIn.find_last_of( "/\\" );
    g_sSrcDir = (nSlash == std::string::npos) ? "" : sIn.substr( 0, nSlash + 1 );

    std::map<std::string,std::string> defines;
    std::vector<std::string> aStmts;
    if ( !_Preprocess( sIn, defines, aStmts ) )
    {
        return 1;
    }

    std::vector<DWORD> aTokens;
    std::vector<DWORD> aBody;
    bool bVersionSeen = false;

    for ( size_t iStmt = 0; iStmt < aStmts.size(); iStmt++ )
    {
        std::string s = _Substitute( aStmts[iStmt], defines );
        s = _Trim( s );
        if ( s.empty() ) continue;

        // Version statement
        if ( s.compare( 0, 3, "ps." ) == 0 )
        {
            g_bPixelShader = true;
            bVersionSeen = true;
            continue;
        }
        if ( s.compare( 0, 3, "vs." ) == 0 )
        {
            g_bPixelShader = false;
            bVersionSeen = true;
            continue;
        }
        if ( !bVersionSeen )
        {
            fprintf( stderr, "shasm: %s: statement before version: %s\n", sIn.c_str(), s.c_str() );
            return 1;
        }

        // Co-issue
        DWORD nInstrFlags = 0;
        if ( s[0] == '+' )
        {
            nInstrFlags |= D3DSI_COISSUE;
            s = _Trim( s.substr( 1 ) );
        }

        // Opcode word
        size_t nSpace = s.find_first_of( " \t" );
        std::string sOp = (nSpace == std::string::npos) ? s : s.substr( 0, nSpace );
        std::string sArgs = (nSpace == std::string::npos) ? "" : _Trim( s.substr( nSpace ) );

        // def c#, f, f, f, f
        if ( sOp == "def" )
        {
            std::vector<std::string> aArgs;
            _SplitArgs( sArgs, aArgs );
            if ( aArgs.size() != 5 )
            {
                fprintf( stderr, "shasm: bad def: %s\n", s.c_str() );
                return 1;
            }
            Operand_t opDst;
            if ( !_ParseRegCore( aArgs[0], opDst ) || opDst.nRegType != D3DSPR_CONST )
            {
                fprintf( stderr, "shasm: bad def dest: %s\n", s.c_str() );
                return 1;
            }
            aBody.push_back( D3DSIO_DEF );
            aBody.push_back( _EmitDest( opDst, 0 ) );
            for ( int i = 1; i <= 4; i++ )
            {
                float f = (float)atof( aArgs[i].c_str() );
                DWORD nBits;
                memcpy( &nBits, &f, 4 );
                aBody.push_back( nBits );
            }
            continue;
        }

        // Instruction modifiers: op[_x2|_x4|_d2][_sat]
        DWORD nDstMod = 0;
        {
            size_t nPos;
            if ( (nPos = sOp.find( "_sat" )) != std::string::npos )
            {
                nDstMod |= D3DSPDM_SATURATE;
                sOp.erase( nPos, 4 );
            }
            if ( (nPos = sOp.find( "_x2" )) != std::string::npos )
            {
                nDstMod |= (1 << D3DSP_DSTSHIFT_SHIFT);
                sOp.erase( nPos, 3 );
            }
            else if ( (nPos = sOp.find( "_x4" )) != std::string::npos )
            {
                nDstMod |= (2 << D3DSP_DSTSHIFT_SHIFT);
                sOp.erase( nPos, 3 );
            }
            else if ( (nPos = sOp.find( "_d2" )) != std::string::npos )
            {
                nDstMod |= (0xF << D3DSP_DSTSHIFT_SHIFT);   // -1 in 4-bit signed
                sOp.erase( nPos, 3 );
            }
        }

        const OpInfo_t *pOp = NULL;
        for ( size_t i = 0; i < sizeof(_aOps)/sizeof(_aOps[0]); i++ )
        {
            if ( sOp == _aOps[i].szName &&
                 ((g_bPixelShader && _aOps[i].bPS) || (!g_bPixelShader && _aOps[i].bVS)) )
            {
                pOp = &_aOps[i];
                break;
            }
        }
        if ( !pOp )
        {
            fprintf( stderr, "shasm: %s: unknown op '%s' in: %s\n", sIn.c_str(), sOp.c_str(), s.c_str() );
            return 1;
        }

        std::vector<std::string> aArgs;
        _SplitArgs( sArgs, aArgs );
        if ( (int)aArgs.size() != pOp->nArgs )
        {
            fprintf( stderr, "shasm: %s: op '%s' expects %d operands, got %d: %s\n",
                     sIn.c_str(), pOp->szName, pOp->nArgs, (int)aArgs.size(), s.c_str() );
            return 1;
        }

        Operand_t opDst;
        if ( !_ParseRegCore( aArgs[0], opDst ) )
        {
            fprintf( stderr, "shasm: %s: bad dest in: %s\n", sIn.c_str(), s.c_str() );
            return 1;
        }

        // DX8 allowed masked writes to the scalar rastout registers (oFog.x,
        // oPts.x); the DX9 validator requires them unmasked.
        if ( opDst.nRegType == D3DSPR_RASTOUT && opDst.nRegNum != 0 )
        {
            opDst.nWriteMask = D3DSP_WRITEMASK_ALL;
        }

        // vs_1_1 has no SUB (it arrived in vs_2_0); nvasm expanded it to an
        // ADD with the second source negated. Do the same.
        DWORD nOpcode = pOp->nOpcode;
        bool bNegateLastSrc = false;
        if ( !g_bPixelShader && nOpcode == D3DSIO_SUB )
        {
            nOpcode = D3DSIO_ADD;
            bNegateLastSrc = true;
        }

        aBody.push_back( nOpcode | nInstrFlags );
        aBody.push_back( _EmitDest( opDst, nDstMod ) );
        for ( int i = 1; i < pOp->nArgs; i++ )
        {
            Operand_t opSrc;
            if ( !_ParseSrc( aArgs[i], opSrc ) )
            {
                fprintf( stderr, "shasm: %s: bad source '%s' in: %s\n", sIn.c_str(), aArgs[i].c_str(), s.c_str() );
                return 1;
            }
            if ( bNegateLastSrc && i == pOp->nArgs - 1 )
            {
                opSrc.nSrcMod = (opSrc.nSrcMod == D3DSPSM_NEG) ? D3DSPSM_NONE : D3DSPSM_NEG;
            }
            aBody.push_back( _EmitSrc( opSrc ) );
        }
    }

    // Header: version token (+ dcls for VS)
    if ( g_bPixelShader )
    {
        aTokens.push_back( D3DPS_VERSION( 1, 1 ) );
    }
    else
    {
        aTokens.push_back( D3DVS_VERSION( 1, 1 ) );
        for ( DWORD nReg = 0; nReg < 17; nReg++ )
        {
            if ( g_nInputRegsUsed & (1u << nReg) )
            {
                aTokens.push_back( D3DSIO_DCL );
                aTokens.push_back( 0x80000000
                                 | (DWORD)_aRegToUsage[nReg].nUsage
                                 | ((DWORD)_aRegToUsage[nReg].nUsageIndex << D3DSP_DCL_USAGEINDEX_SHIFT) );
                Operand_t opDcl;
                opDcl.nRegType = D3DSPR_INPUT;
                opDcl.nRegNum = nReg;
                opDcl.nWriteMask = D3DSP_WRITEMASK_ALL;
                aTokens.push_back( _EmitDest( opDcl, 0 ) );
            }
        }
    }
    aTokens.insert( aTokens.end(), aBody.begin(), aBody.end() );
    aTokens.push_back( 0x0000FFFF ); // end token

    // Emit header
    FILE *pOut = fopen( sOut.c_str(), "wb" );
    if ( !pOut )
    {
        fprintf( stderr, "shasm: cannot write %s\n", sOut.c_str() );
        return 1;
    }
    fprintf( pOut, "// Generated by shasm from %s. Do not edit.\n", sIn.c_str() );
    fprintf( pOut, "static const DWORD %s[] =\n{\n", sSym.c_str() );
    for ( size_t i = 0; i < aTokens.size(); i++ )
    {
        if ( (i & 7) == 0 ) fprintf( pOut, "    " );
        fprintf( pOut, "0x%08lx,%s", (unsigned long)aTokens[i], ((i & 7) == 7 || i + 1 == aTokens.size()) ? "\n" : " " );
    }
    fprintf( pOut, "};\n" );
    fclose( pOut );

    printf( "shasm: %s -> %s (%u tokens)\n", sIn.c_str(), sOut.c_str(), (unsigned)aTokens.size() );
    return 0;
}
