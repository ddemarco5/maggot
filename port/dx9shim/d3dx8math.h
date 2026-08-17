//////////////////////////////////////////////////////////////////////////////////////
// d3dx8math.h (dx9shim) - Minimal D3DX math types/functions used by Fang2.
//
// Only what the engine actually uses is implemented:
//   D3DXVECTOR3, D3DXVECTOR4, D3DXMATRIX,
//   D3DXMatrixMultiply, D3DXMatrixTranspose, D3DXMatrixInverse,
//   D3DXVec3Normalize
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _DX9SHIM_D3DX8MATH_H_
#define _DX9SHIM_D3DX8MATH_H_ 1

#include <d3d9.h>
#include <math.h>

typedef struct D3DXVECTOR3 : public D3DVECTOR
{
    D3DXVECTOR3() {}
    D3DXVECTOR3( float fx, float fy, float fz ) { x = fx; y = fy; z = fz; }
    D3DXVECTOR3( const D3DVECTOR &v ) { x = v.x; y = v.y; z = v.z; }

    operator float* () { return &x; }
    operator const float* () const { return &x; }

    D3DXVECTOR3 operator + ( const D3DXVECTOR3 &v ) const { return D3DXVECTOR3( x+v.x, y+v.y, z+v.z ); }
    D3DXVECTOR3 operator - ( const D3DXVECTOR3 &v ) const { return D3DXVECTOR3( x-v.x, y-v.y, z-v.z ); }
    D3DXVECTOR3 operator * ( float f ) const { return D3DXVECTOR3( x*f, y*f, z*f ); }
    D3DXVECTOR3 operator / ( float f ) const { float fInv = 1.0f/f; return D3DXVECTOR3( x*fInv, y*fInv, z*fInv ); }
    D3DXVECTOR3& operator += ( const D3DXVECTOR3 &v ) { x+=v.x; y+=v.y; z+=v.z; return *this; }
    D3DXVECTOR3& operator -= ( const D3DXVECTOR3 &v ) { x-=v.x; y-=v.y; z-=v.z; return *this; }
    D3DXVECTOR3& operator *= ( float f ) { x*=f; y*=f; z*=f; return *this; }
    D3DXVECTOR3 operator - () const { return D3DXVECTOR3( -x, -y, -z ); }
} D3DXVECTOR3, *LPD3DXVECTOR3;

typedef struct D3DXVECTOR4
{
    float x, y, z, w;

    D3DXVECTOR4() {}
    D3DXVECTOR4( float fx, float fy, float fz, float fw ) { x = fx; y = fy; z = fz; w = fw; }
    D3DXVECTOR4( const float *pf ) { x = pf[0]; y = pf[1]; z = pf[2]; w = pf[3]; }

    operator float* () { return &x; }
    operator const float* () const { return &x; }
} D3DXVECTOR4, *LPD3DXVECTOR4;

typedef struct D3DXMATRIX : public D3DMATRIX
{
    D3DXMATRIX() {}
    D3DXMATRIX( const D3DMATRIX &mat ) { *(D3DMATRIX *)this = mat; }
    D3DXMATRIX( float f11, float f12, float f13, float f14,
                float f21, float f22, float f23, float f24,
                float f31, float f32, float f33, float f34,
                float f41, float f42, float f43, float f44 )
    {
        _11 = f11; _12 = f12; _13 = f13; _14 = f14;
        _21 = f21; _22 = f22; _23 = f23; _24 = f24;
        _31 = f31; _32 = f32; _33 = f33; _34 = f34;
        _41 = f41; _42 = f42; _43 = f43; _44 = f44;
    }

    float& operator () ( UINT iRow, UINT iCol )       { return m[iRow][iCol]; }
    float  operator () ( UINT iRow, UINT iCol ) const { return m[iRow][iCol]; }

    operator float* () { return (float *)&_11; }
    operator const float* () const { return (const float *)&_11; }

    D3DXMATRIX& operator = ( const D3DMATRIX &mat ) { *(D3DMATRIX *)this = mat; return *this; }
} D3DXMATRIX, *LPD3DXMATRIX;

extern D3DXMATRIX*  D3DXMatrixMultiply ( D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2 );
extern D3DXMATRIX*  D3DXMatrixTranspose( D3DXMATRIX *pOut, const D3DXMATRIX *pM );
extern D3DXMATRIX*  D3DXMatrixInverse  ( D3DXMATRIX *pOut, float *pfDeterminant, const D3DXMATRIX *pM );
extern D3DXVECTOR3* D3DXVec3Normalize  ( D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV );

#endif // _DX9SHIM_D3DX8MATH_H_
