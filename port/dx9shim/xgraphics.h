//////////////////////////////////////////////////////////////////////////////////////
// xgraphics.h (dx9shim) - Replacement for the Xbox XDK XGraphics helpers that the
// Windows build of Fang2 uses at texture-load time.
//
// Only XGUnswizzleRect is required on Windows (Xbox LOAD_IN_PLACE textures are
// stored swizzled; the win loader unswizzles them into linear surfaces).
// XGSwizzleRect / XGSetTextureHeader are only referenced inside
// FANG_PLATFORM_XB blocks and are intentionally not provided here.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _DX9SHIM_XGRAPHICS_H_
#define _DX9SHIM_XGRAPHICS_H_ 1

#include <windows.h>

// Unswizzles a Morton/Z-order (swizzled) source rect into a linear destination.
//   pSource     - swizzled source image (tightly packed, full Width x Height)
//   Width/Height- source dimensions in texels (must be powers of two)
//   pRect       - subrect to copy (NULL = entire image)
//   pDest       - destination linear buffer
//   Pitch       - destination pitch in bytes (0 = Width * BytesPerPixel)
//   pPoint      - destination offset (NULL = 0,0)
//   BytesPerPixel - texel size in bytes (1, 2 or 4)
extern void WINAPI XGUnswizzleRect(
    LPCVOID pSource, DWORD Width, DWORD Height, const RECT *pRect,
    LPVOID pDest, DWORD Pitch, const POINT *pPoint, DWORD BytesPerPixel );

#endif // _DX9SHIM_XGRAPHICS_H_
