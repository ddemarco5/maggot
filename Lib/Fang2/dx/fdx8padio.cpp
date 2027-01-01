//////////////////////////////////////////////////////////////////////////////////////
// fdx8padio.cpp - 
//
// Author: Albert Yale
//////////////////////////////////////////////////////////////////////////////////////
// THIS CODE IS PROPRIETARY PROPERTY OF SWINGIN' APE STUDIOS, INC.
// Copyright (c) 2001
//
// The contents of this file may not be disclosed to third
// parties, copied or duplicated in any form, in whole or in part,
// without the prior written permission of Swingin' Ape Studios, Inc.
//////////////////////////////////////////////////////////////////////////////////////
// Modification History:
//
// Date     Who         Description
// -------- ----------  --------------------------------------------------------------
// 11/16/01 ayale       Created.
//////////////////////////////////////////////////////////////////////////////////////

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#include <stdio.h>
#include <afxwin.h>
#include <dinput.h>
#include <xinput.h>

#include "fang.h"
#include "fmath.h"
#include "fres.h"
#include "fclib.h"
#include "fpadio.h"
#include "fkbm.h"

// PC port: was in fdx8.h, which has all of Direct3D. DirectInput needs only this.
#define FDX8_SAFE_RELEASE(p)	{ if(p) { (p)->Release(); (p)=NULL; } }



#define _AXIS_RANGE_MAX						1000
#define _OO_AXIS_RANGE_MAX					( 1.0f / ( (f32)( _AXIS_RANGE_MAX ) ) )

#define _SLOWEST_SAMPLING_RATE_SUPPORTED	10
#define _FASTEST_SAMPLING_RATE_SUPPORTED	90

#define _DEADZONE_STICKS					0.2f
#define _OO_ONE_MINUS_DEADZONE				( 1.0f / ( 1.0f - _DEADZONE_STICKS ) )


//// PC port: built-in mapping for modern game controllers.
//
// The original Windows build only produced a usable pad if a developer first
// filled in the shell's "Input Setup" dialog, which stores a per-physical-input
// translation table. With that table empty, the sampler dropped raw DirectInput
// values into the slots the game reads as canonical Xbox inputs, so buttons
// landed on unrelated actions. The default mapping below removes that setup
// step for any controller presenting the layout that XInput-class devices use
// when enumerated through DirectInput. A configured Input Setup map still wins.

#define _OFS_NONE							0xFF

// Index of a DIJOYSTATE2 axis field, in s32 units (how auAxesOffset is stored).
#define _DIJOFS_INDEX( FIELD )				( (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, FIELD ) ) >> 2 ) )

#define _AXIS_PRESENT_X						0x01
#define _AXIS_PRESENT_Y						0x02
#define _AXIS_PRESENT_Z						0x04
#define _AXIS_PRESENT_RX					0x08
#define _AXIS_PRESENT_RY					0x10
#define _AXIS_PRESENT_RZ					0x20

// Button ordering shared by XInput-class controllers under DirectInput.
#define _PAD_BUTTON_A						0
#define _PAD_BUTTON_B						1
#define _PAD_BUTTON_X						2
#define _PAD_BUTTON_Y						3
#define _PAD_BUTTON_SHOULDER_LEFT			4
#define _PAD_BUTTON_SHOULDER_RIGHT			5
#define _PAD_BUTTON_BACK					6
#define _PAD_BUTTON_START					7
#define _PAD_BUTTON_STICK_LEFT				8
#define _PAD_BUTTON_STICK_RIGHT				9
//
////


typedef struct {
	BOOL bEnumerated, bAcquired;
	LPDIRECTINPUTDEVICE8 poDIDevice;

	FPadio_DeviceInfo_t oInfo;

	u32 uAxis, uButtons;

	u8 auAxesOffset[ 8 ]; // Can't have more than 8 axes.

	// Default-mapping state (see _ResolveDefaultPadMapping):
	u32 uPOVs;								// POV hats the device reports
	u32 uAxisPresentMask;					// _AXIS_PRESENT_* bits seen while enumerating axes
	BOOL bUseDefaultMap;					// TRUE=fill canonical slots from the layout below
	u8 nOfsStickLeftX, nOfsStickLeftY;		// DIJOYSTATE2 s32 indices (_OFS_NONE if absent)
	u8 nOfsStickRightX, nOfsStickRightY;
	u8 nOfsTriggerAxis;						// both analog triggers summed onto one axis
} _Device_t;

typedef struct {
	u32 uCurrentDeviceIndex, uAxisIndex;
} _EnumAxesCallbackParam_t;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// Module.
static BOOL _bModuleStarted = FALSE;
static BOOL _bModuleInstalled = FALSE;

// Devices.
static _Device_t _aoDevices[ FPADIO_MAX_DEVICES ];

// Input Emulation.
static u32 _auInputEmulationPlatform[ FPADIO_MAX_DEVICES ], _auInputEmulationMap[ FPADIO_MAX_INPUTS ];

// Handles.
static LPDIRECTINPUT8 _pDInput;

// Double sample buffers.
static FPadio_Sample_t **_papaoSamplesA;
static FPadio_Sample_t **_papaoSamplesB;
static FPadio_Sample_t **_papaoCurrentSamples;
static u32 _uValidSamples;
static u32 _uMiliSecBetweenSamples, _uSamplesPerBuffer;

// Thread.
static HANDLE _hPollingThread, _hPollingThreadMutex, _hSamplesAndDevicesMutex;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

static DWORD WINAPI _fpadio_SamplingThread( LPVOID pParam );
static BOOL CALLBACK _EnumDevicesCallback( LPCDIDEVICEINSTANCE pDevInst, LPVOID pParam );
static BOOL CALLBACK _EnumAxesCallback( LPCDIDEVICEOBJECTINSTANCE pDevInst, LPVOID pParam );

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
// PC port: XInput.
//
// Through DirectInput an Xbox-class controller sums both triggers onto one axis
// (holding both cancels out) and cannot rumble. XInput pads are therefore read
// through XInput and fill the port slots first, in user order; remaining
// DirectInput pads follow. Slots are assigned on every poll, so a single
// controller is always port 0 and controllers can be plugged in at any time.
// DirectInput skips devices that XInput already owns. XInput is loaded at run
// time so the build needs no import library. The shell's Input Setup dialog
// (no emulation platform) keeps raw DirectInput devices and skips XInput.

#define _XINPUT_USER_COUNT					4
#define _XINPUT_PROBE_INTERVAL_MS			1000	// probing an empty user is slow; don't do it every sample

typedef DWORD (WINAPI *_XInputGetStateFcn_t)( DWORD dwUserIndex, XINPUT_STATE *pState );
typedef DWORD (WINAPI *_XInputSetStateFcn_t)( DWORD dwUserIndex, XINPUT_VIBRATION *pVibration );

static HMODULE _hXInputDll;
static _XInputGetStateFcn_t _pFcnXInputGetState;
static _XInputSetStateFcn_t _pFcnXInputSetState;
static BOOL _abXInputConnected[ _XINPUT_USER_COUNT ];
static DWORD _adwXInputNextProbe[ _XINPUT_USER_COUNT ];
static WORD _aawXInputSentVibe[ _XINPUT_USER_COUNT ][ 2 ];

static s32 _anSlotXInputUser[ FPADIO_MAX_DEVICES ];		// XInput user index in each port slot, or -1
static s32 _anSlotDIDevice[ FPADIO_MAX_DEVICES ];		// _aoDevices index in each port slot, or -1
static f32 _aafSlotVibe[ FPADIO_MAX_DEVICES ][ 2 ];		// [0] coarse (low-frequency motor), [1] fine

static void _LoadXInput( void ) {
	static const char *apszDlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };

	for( u32 i = 0; i < sizeof( apszDlls ) / sizeof( apszDlls[ 0 ] ); ++i ) {
		_hXInputDll = LoadLibraryA( apszDlls[ i ] );
		if( _hXInputDll ) {
			_pFcnXInputGetState = (_XInputGetStateFcn_t)GetProcAddress( _hXInputDll, "XInputGetState" );
			_pFcnXInputSetState = (_XInputSetStateFcn_t)GetProcAddress( _hXInputDll, "XInputSetState" );
			if( _pFcnXInputGetState ) {
				DEVPRINTF( "[ FPADIO ] Using %s for Xbox-class controllers.\n", apszDlls[ i ] );
				return;
			}
			FreeLibrary( _hXInputDll );
			_hXInputDll = NULL;
		}
	}
	_pFcnXInputGetState = NULL;
	_pFcnXInputSetState = NULL;
	DEVPRINTF( "[ FPADIO ] XInput not available - all controllers go through DirectInput.\n" );
}

static void _UnloadXInput( void ) {
	if( _pFcnXInputSetState ) {
		XINPUT_VIBRATION oStop = { 0, 0 };
		for( u32 i = 0; i < _XINPUT_USER_COUNT; ++i ) {
			if( _aawXInputSentVibe[ i ][ 0 ] || _aawXInputSentVibe[ i ][ 1 ] ) {
				_pFcnXInputSetState( i, &oStop );
			}
		}
	}
	if( _hXInputDll ) {
		FreeLibrary( _hXInputDll );
	}
	_hXInputDll = NULL;
	_pFcnXInputGetState = NULL;
	_pFcnXInputSetState = NULL;
	fang_MemZero( _abXInputConnected, sizeof( _abXInputConnected ) );
	fang_MemZero( _aawXInputSentVibe, sizeof( _aawXInputSentVibe ) );
}

// XInput-class devices expose "IG_" in their DirectInput device path.
static BOOL _IsXInputDevice( LPDIRECTINPUTDEVICE8 poDIDevice ) {
	DIPROPGUIDANDPATH oProp;
	fang_MemZero( &oProp, sizeof( oProp ) );
	oProp.diph.dwSize = sizeof( DIPROPGUIDANDPATH );
	oProp.diph.dwHeaderSize = sizeof( DIPROPHEADER );
	oProp.diph.dwHow = DIPH_DEVICE;

	if( FAILED( poDIDevice->GetProperty( DIPROP_GUIDANDPATH, &oProp.diph ) ) ) {
		return FALSE;
	}
	return ( wcsstr( oProp.wszPath, L"IG_" ) || wcsstr( oProp.wszPath, L"ig_" ) ) ? TRUE : FALSE;
}


static FINLINE void _RenormalizeStick( f32 &rfX, f32 &rfY ) {
	f32 fMag2, fAngle, fMultipler, fSin, fCos;

	// fixup the right x,y axis
	fMag2 = ( rfX * rfX ) + ( rfY * rfY );
	if( fMag2 > 0.0f ) {
		// Get the angle that x y represents.
		fAngle = fmath_Atan( rfY, rfX );

		fmath_SinCos( fAngle, &fSin, &fCos );
		fMultipler = fmath_Inv( FMATH_MAX( FMATH_FABS( fSin ), FMATH_FABS( fCos ) ) );
		fMultipler *= _OO_ONE_MINUS_DEADZONE;

		rfX *= fMultipler;
		rfY *= fMultipler;

		// see if we need to clamp the length
		fMag2 = ( rfX * rfX ) + ( rfY * rfY );
		if( fMag2 > 1.0f ) {
			fMultipler = fmath_InvSqrt( fMag2 );
			rfX *= fMultipler;
			rfY *= fMultipler;
		}							
	}
}

static FINLINE void _ApplyDeadzone( f32 &rfValue ) {
	
	if( rfValue < -_DEADZONE_STICKS ) {
		rfValue += _DEADZONE_STICKS;
	} else if( rfValue > _DEADZONE_STICKS ) {
		rfValue -= _DEADZONE_STICKS;
	} else {
		rfValue = 0.0f;
	}
}

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// Works out how a controller's axes and hat correspond to the canonical pad
// layout the game reads. Called once per device at install time.
static void _ResolveDefaultPadMapping( _Device_t *poDevice ) {

	poDevice->nOfsStickLeftX  = _OFS_NONE;
	poDevice->nOfsStickLeftY  = _OFS_NONE;
	poDevice->nOfsStickRightX = _OFS_NONE;
	poDevice->nOfsStickRightY = _OFS_NONE;
	poDevice->nOfsTriggerAxis = _OFS_NONE;

	// Left stick sits on X/Y for every gamepad.
	if( poDevice->uAxisPresentMask & _AXIS_PRESENT_X ) {
		poDevice->nOfsStickLeftX = _DIJOFS_INDEX( lX );
	}
	if( poDevice->uAxisPresentMask & _AXIS_PRESENT_Y ) {
		poDevice->nOfsStickLeftY = _DIJOFS_INDEX( lY );
	}

	if( ( poDevice->uAxisPresentMask & _AXIS_PRESENT_RX ) && ( poDevice->uAxisPresentMask & _AXIS_PRESENT_RY ) ) {
		// XInput-class layout: right stick on Rx/Ry, both triggers summed onto Z.
		poDevice->nOfsStickRightX = _DIJOFS_INDEX( lRx );
		poDevice->nOfsStickRightY = _DIJOFS_INDEX( lRy );

		if( poDevice->uAxisPresentMask & _AXIS_PRESENT_Z ) {
			poDevice->nOfsTriggerAxis = _DIJOFS_INDEX( lZ );
		}
	} else if( ( poDevice->uAxisPresentMask & _AXIS_PRESENT_Z ) && ( poDevice->uAxisPresentMask & _AXIS_PRESENT_RZ ) ) {
		// DirectInput-native layout: right stick on Z/Rz. Such pads report their
		// triggers as ordinary buttons, so there is no analog trigger axis.
		poDevice->nOfsStickRightX = _DIJOFS_INDEX( lZ );
		poDevice->nOfsStickRightY = _DIJOFS_INDEX( lRz );
	}

	poDevice->bUseDefaultMap = TRUE;

	DEVPRINTF( "[ FPADIO ] Default mapping for \"%s\": %u axes, %u buttons, %u hat(s).\n",
			   poDevice->oInfo.szName, poDevice->uAxis, poDevice->uButtons, poDevice->uPOVs );

	if( poDevice->nOfsStickRightX == _OFS_NONE ) {
		DEVPRINTF( "[ FPADIO ]   Right stick not recognized - map this pad with the shell's Input Setup.\n" );
	}
	if( poDevice->nOfsTriggerAxis == _OFS_NONE ) {
		DEVPRINTF( "[ FPADIO ]   No analog trigger axis - firing will be unbound.\n" );
	}
	if( poDevice->uPOVs == 0 ) {
		DEVPRINTF( "[ FPADIO ]   No D-pad hat - D-pad actions will be unbound.\n" );
	}

} // _ResolveDefaultPadMapping

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// Fills the canonical pad slots the game reads from a raw DirectInput state,
// using the layout worked out by _ResolveDefaultPadMapping().
static void _SampleDefaultPad( const _Device_t *poDevice, const DIJOYSTATE2 *poState, f32 *pafInputValues ) {
	const s32 *pnAxisValues = (const s32 *)poState;
	f32 fX, fY;
	u32 uTemp;

	for( uTemp = 0; uTemp < FPADIO_MAX_INPUTS; ++uTemp ) {
		pafInputValues[ uTemp ] = 0.0f;
	}

	//// Sticks. DirectInput grows Y downward; the game wants up.
	//
	fX = ( poDevice->nOfsStickLeftX != _OFS_NONE ) ? (  (f32)pnAxisValues[ poDevice->nOfsStickLeftX ] * _OO_AXIS_RANGE_MAX ) : 0.0f;
	fY = ( poDevice->nOfsStickLeftY != _OFS_NONE ) ? ( -(f32)pnAxisValues[ poDevice->nOfsStickLeftY ] * _OO_AXIS_RANGE_MAX ) : 0.0f;
	_ApplyDeadzone( fX );
	_ApplyDeadzone( fY );
	_RenormalizeStick( fX, fY );
	pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_X - 1 ) ] = fX;
	pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_Y - 1 ) ] = fY;

	fX = ( poDevice->nOfsStickRightX != _OFS_NONE ) ? (  (f32)pnAxisValues[ poDevice->nOfsStickRightX ] * _OO_AXIS_RANGE_MAX ) : 0.0f;
	fY = ( poDevice->nOfsStickRightY != _OFS_NONE ) ? ( -(f32)pnAxisValues[ poDevice->nOfsStickRightY ] * _OO_AXIS_RANGE_MAX ) : 0.0f;
	_ApplyDeadzone( fX );
	_ApplyDeadzone( fY );
	_RenormalizeStick( fX, fY );
	pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_X - 1 ) ] = fX;
	pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_Y - 1 ) ] = fY;
	//
	////

	//// Triggers. XInput-class pads sum both onto a single axis, so holding
	//// both at once cancels them out - a limitation of this reporting mode.
	//
	if( poDevice->nOfsTriggerAxis != _OFS_NONE ) {
		f32 fTriggers = (f32)pnAxisValues[ poDevice->nOfsTriggerAxis ] * _OO_AXIS_RANGE_MAX;

		if( fTriggers > 0.0f ) {
			pafInputValues[ ( FPADIO_INPUT_TRIGGER_LEFT - 1 ) ] = fTriggers;
		} else if( fTriggers < 0.0f ) {
			pafInputValues[ ( FPADIO_INPUT_TRIGGER_RIGHT - 1 ) ] = -fTriggers;
		}
	}
	//
	////

	//// D-pad. Hat position arrives in hundredths of a degree, clockwise from
	//// north, with the low word set to 0xFFFF while centered.
	//
	if( poDevice->uPOVs && ( LOWORD( poState->rgdwPOV[ 0 ] ) != 0xFFFF ) ) {
		u32 uAngle = poState->rgdwPOV[ 0 ] % 36000;

		if( uAngle > 0 && uAngle < 18000 ) {
			pafInputValues[ ( FPADIO_INPUT_DPAD_X - 1 ) ] = 1.0f;
		} else if( uAngle > 18000 ) {
			pafInputValues[ ( FPADIO_INPUT_DPAD_X - 1 ) ] = -1.0f;
		}

		if( uAngle < 9000 || uAngle > 27000 ) {
			pafInputValues[ ( FPADIO_INPUT_DPAD_Y - 1 ) ] = 1.0f;
		} else if( uAngle > 9000 && uAngle < 27000 ) {
			pafInputValues[ ( FPADIO_INPUT_DPAD_Y - 1 ) ] = -1.0f;
		}
	}
	//
	////

	//// Buttons. The Xbox pad this game shipped on carried White and Black
	//// buttons where a modern controller has its shoulder buttons.
	//
	#define _PAD_BUTTON_STATE( BUTTON )		( ( ( (u32)(BUTTON) < poDevice->uButtons ) && ( poState->rgbButtons[ (BUTTON) ] & 0x80 ) ) ? 1.0f : 0.0f )

	pafInputValues[ ( FPADIO_INPUT_CROSS_BOTTOM           - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_A );
	pafInputValues[ ( FPADIO_INPUT_CROSS_RIGHT            - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_B );
	pafInputValues[ ( FPADIO_INPUT_CROSS_LEFT             - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_X );
	pafInputValues[ ( FPADIO_INPUT_CROSS_TOP              - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_Y );
	pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_WHITE       - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_SHOULDER_LEFT );
	pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_BLACK       - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_SHOULDER_RIGHT );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_BACK        - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_BACK );
	pafInputValues[ ( FPADIO_INPUT_START                  - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_START );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_LEFT  - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_STICK_LEFT );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_RIGHT - 1 ) ] = _PAD_BUTTON_STATE( _PAD_BUTTON_STICK_RIGHT );

	#undef _PAD_BUTTON_STATE
	//
	////

} // _SampleDefaultPad

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// PC port: fills the canonical pad slots from an XInput pad. Same deadzone and
// stick shaping as the DirectInput path, so both feel identical.
static void _SampleXInputPad( const XINPUT_GAMEPAD *poPad, f32 *pafInputValues ) {
	f32 fX, fY;
	u32 uTemp;

	for( uTemp = 0; uTemp < FPADIO_MAX_INPUTS; ++uTemp ) {
		pafInputValues[ uTemp ] = 0.0f;
	}

	#define _STICK( VALUE )		( ( (VALUE) < 0 ) ? ( (f32)(VALUE) / 32768.0f ) : ( (f32)(VALUE) / 32767.0f ) )
	#define _TRIGGER( VALUE )	( ( (VALUE) > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) ? ( (f32)( (VALUE) - XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) / (f32)( 255 - XINPUT_GAMEPAD_TRIGGER_THRESHOLD ) ) : 0.0f )
	#define _BUTTON( MASK )		( ( poPad->wButtons & (MASK) ) ? 1.0f : 0.0f )

	// XInput Y already grows upward, as the game wants.
	fX = _STICK( poPad->sThumbLX );
	fY = _STICK( poPad->sThumbLY );
	_ApplyDeadzone( fX );
	_ApplyDeadzone( fY );
	_RenormalizeStick( fX, fY );
	pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_X - 1 ) ] = fX;
	pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_Y - 1 ) ] = fY;

	fX = _STICK( poPad->sThumbRX );
	fY = _STICK( poPad->sThumbRY );
	_ApplyDeadzone( fX );
	_ApplyDeadzone( fY );
	_RenormalizeStick( fX, fY );
	pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_X - 1 ) ] = fX;
	pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_Y - 1 ) ] = fY;

	pafInputValues[ ( FPADIO_INPUT_TRIGGER_LEFT  - 1 ) ] = _TRIGGER( poPad->bLeftTrigger );
	pafInputValues[ ( FPADIO_INPUT_TRIGGER_RIGHT - 1 ) ] = _TRIGGER( poPad->bRightTrigger );

	pafInputValues[ ( FPADIO_INPUT_DPAD_X - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_DPAD_RIGHT ) - _BUTTON( XINPUT_GAMEPAD_DPAD_LEFT );
	pafInputValues[ ( FPADIO_INPUT_DPAD_Y - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_DPAD_UP ) - _BUTTON( XINPUT_GAMEPAD_DPAD_DOWN );

	// The Xbox pad's White and Black buttons sit where modern shoulder buttons are.
	pafInputValues[ ( FPADIO_INPUT_CROSS_BOTTOM           - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_A );
	pafInputValues[ ( FPADIO_INPUT_CROSS_RIGHT            - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_B );
	pafInputValues[ ( FPADIO_INPUT_CROSS_LEFT             - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_X );
	pafInputValues[ ( FPADIO_INPUT_CROSS_TOP              - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_Y );
	pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_WHITE       - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_LEFT_SHOULDER );
	pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_BLACK       - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_RIGHT_SHOULDER );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_BACK        - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_BACK );
	pafInputValues[ ( FPADIO_INPUT_START                  - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_START );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_LEFT  - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_LEFT_THUMB );
	pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_RIGHT - 1 ) ] = _BUTTON( XINPUT_GAMEPAD_RIGHT_THUMB );

	#undef _STICK
	#undef _TRIGGER
	#undef _BUTTON

} // _SampleXInputPad

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL CALLBACK _EnumDevicesCallback( LPCDIDEVICEINSTANCE pDevInst, LPVOID pParam )
{
	u32 *puDeviceIndex = (u32 *)pParam;
	_Device_t *poTempDevice = &( _aoDevices[ *puDeviceIndex ] );

	if( FPADIO_MAX_DEVICES <= *puDeviceIndex )
	{
		return DIENUM_STOP;
	}

	if( FAILED( _pDInput->CreateDevice( pDevInst->guidInstance, &( poTempDevice->poDIDevice ), NULL ) ) )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: CreateDevice() failed for device #%u (\"%s\") !!!\n", __LINE__, *puDeviceIndex, pDevInst->tszInstanceName );
		return DIENUM_CONTINUE;
	}

	// PC port: XInput reads these itself (separate triggers, rumble).
	if( _pFcnXInputGetState && _IsXInputDevice( poTempDevice->poDIDevice ) )
	{
		DEVPRINTF( "[ FPADIO ] \"%s\" is an XInput controller - reading it through XInput.\n", pDevInst->tszInstanceName );
		FDX8_SAFE_RELEASE( poTempDevice->poDIDevice );
		return DIENUM_CONTINUE;
	}

	poTempDevice->bEnumerated = TRUE;

#ifdef _UNICODE
	WideCharToMultiByte( CP_THREAD_ACP, WC_NO_BEST_FIT_CHARS, pDevInst->tszInstanceName, _tcslen( pDevInst->tszInstanceName ), poTempDevice->oInfo.szName, sizeof( poTempDevice->oInfo.szName ), NULL, NULL );
#else
	fclib_strcpy( poTempDevice->oInfo.szName, pDevInst->tszInstanceName );
#endif

	poTempDevice->oInfo.oeID = FPADIO_INPUT_DX_GAMEPAD;

	++(*puDeviceIndex);

	return DIENUM_CONTINUE;

} // _EnumDevicesCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL CALLBACK _EnumAxesCallback( LPCDIDEVICEOBJECTINSTANCE pDevInst, LPVOID pParam )
{
	_Device_t *poTempDevice = &( _aoDevices[ ((_EnumAxesCallbackParam_t *)pParam)->uCurrentDeviceIndex ] );
	u32 *puAxisIndex = &( ((_EnumAxesCallbackParam_t *)pParam)->uAxisIndex );

	//// Set axis range.
	//
	DIPROPRANGE oPropRange;

	oPropRange.diph.dwSize       = sizeof( DIPROPRANGE );
	oPropRange.diph.dwHeaderSize = sizeof( DIPROPHEADER );
	oPropRange.diph.dwHow        = DIPH_BYID;
	oPropRange.diph.dwObj        = pDevInst->dwType;
	oPropRange.lMin              = - _AXIS_RANGE_MAX;
	oPropRange.lMax              = + _AXIS_RANGE_MAX;

	if( FAILED( poTempDevice->poDIDevice->SetProperty( DIPROP_RANGE, &oPropRange.diph ) ) )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: SetProperty() failed for axis #%u of device #%u !!!\n", __LINE__, *puAxisIndex, ((_EnumAxesCallbackParam_t *)pParam)->uCurrentDeviceIndex );
		return DIENUM_CONTINUE;
	}
	//
	////

	//// Get axis offset in DIJOYSTATE2.
	//
	if( pDevInst->guidType == GUID_XAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lX ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_X;
	}
	else if( pDevInst->guidType == GUID_YAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lY ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_Y;
	}
	else if( pDevInst->guidType == GUID_ZAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lZ ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_Z;
	}
	else if( pDevInst->guidType == GUID_RxAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lRx ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_RX;
	}
	else if( pDevInst->guidType == GUID_RyAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lRy ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_RY;
	}
	else if( pDevInst->guidType == GUID_RzAxis )
	{
		poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, lRz ) ) >> 2 );
		poTempDevice->uAxisPresentMask |= _AXIS_PRESENT_RZ;
	}
	else if( pDevInst->guidType == GUID_Slider )
	{
		u32 uCount = 0;

		for( ; uCount < *puAxisIndex; ++uCount )
		{
			if( poTempDevice->auAxesOffset[ uCount ] == (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, rglSlider ) ) >> 2 ) )
			{
				poTempDevice->auAxesOffset[ *puAxisIndex ] = 1 + (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, rglSlider ) ) >> 2 );
				break;
			}
		}

		if( uCount == *puAxisIndex )
		{
			poTempDevice->auAxesOffset[ *puAxisIndex ] = (u8)( (u32)( FANG_OFFSETOF( DIJOYSTATE2, rglSlider ) ) >> 2 );
		}
	}
else
{
FASSERT_NOW_MSG( "THIS IS VERY BAD!!" );
}
	//
	////

	++( *puAxisIndex );

	return DIENUM_CONTINUE;

} // _EnumAxesCallback

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL fpadio_ModuleStartup( void )
{
	FASSERT_MSG( ! _bModuleStarted, "[ FPADIO ] Error: System already started !!!" );

	_bModuleStarted = TRUE;
	_bModuleInstalled = FALSE;

	return TRUE;

} // fpadio_ModuleStartup

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fpadio_ModuleShutdown( void )
{
	fpadio_Uninstall();

	_bModuleStarted = FALSE;

} // fpadio_ModuleShutdown

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

FPadio_Error_e fpadio_Install( const FPadio_Init_t *poInit /* = NULL */ )
{
	FASSERT_MSG( _bModuleStarted,            "[ FPADIO ] Error: System not started !!!" );
	FASSERT_MSG( ! _bModuleInstalled,        "[ FPADIO ] Error: System already installed !!!" );
	FASSERT_MSG( poInit,                     "[ FPADIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( poInit->DX8ONLY_ohInstance, "[ FPADIO ] Error: NULL handle !!!" );
	FASSERT_MSG( poInit->DX8ONLY_ohWnd,      "[ FPADIO ] Error: NULL handle !!!" );
	FASSERT_MSG( poInit->DX8ONLY_uInputEmulationPlatform <= FPADIO_INPUT_EMULATION_PLATFORM_GC,
											 "[ FPADIO ] Error: Platform ID invalid !!!" );

	//// Clamping Fang_ConfigDefs values.
	//
	FMATH_CLAMP( Fang_ConfigDefs.nPadio_MaxSamplesPerSec, _SLOWEST_SAMPLING_RATE_SUPPORTED, _FASTEST_SAMPLING_RATE_SUPPORTED );

	_uMiliSecBetweenSamples = ( 1000 / Fang_ConfigDefs.nPadio_MaxSamplesPerSec );
	//
	////

	////
	//
	_hPollingThreadMutex = CreateMutex( NULL, TRUE, NULL );
	if( ! _hPollingThreadMutex )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: CreateMutex() failed !!!\n", __LINE__ );
		return FPADIO_ERROR;
	}

	_hSamplesAndDevicesMutex = CreateMutex( NULL, FALSE, NULL );
	if( ! _hSamplesAndDevicesMutex )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: CreateMutex() failed !!!\n", __LINE__ );
		CloseHandle( _hPollingThreadMutex );
		return FPADIO_ERROR;
	}
	//
	////

	u32 uIndex;

	//// Allocate buffers memory.
	//
	_uSamplesPerBuffer = ( Fang_ConfigDefs.nPadio_MaxSamplesPerSec / _SLOWEST_SAMPLING_RATE_SUPPORTED );
	if( ( _uSamplesPerBuffer * _SLOWEST_SAMPLING_RATE_SUPPORTED ) != Fang_ConfigDefs.nPadio_MaxSamplesPerSec )
	{
		++_uSamplesPerBuffer;
	}

	FResFrame_t oTempResFrame = fres_GetFrame();

	////
	//
	_papaoSamplesA = (FPadio_Sample_t **)fres_Alloc( sizeof( FPadio_Sample_t * ) * FPADIO_MAX_DEVICES );
	_papaoSamplesB = (FPadio_Sample_t **)fres_Alloc( sizeof( FPadio_Sample_t * ) * FPADIO_MAX_DEVICES );
	if( ! ( _papaoSamplesA && _papaoSamplesB ) )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: Can't allocate memory for buffers !!!\n", __LINE__ );
		CloseHandle( _hPollingThreadMutex );
		CloseHandle( _hSamplesAndDevicesMutex );
		return FPADIO_ERROR;
	}

	for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		_papaoSamplesA[ uIndex ] = (FPadio_Sample_t *)fres_AllocAndZero( sizeof( FPadio_Sample_t ) * _uSamplesPerBuffer );
		_papaoSamplesB[ uIndex ] = (FPadio_Sample_t *)fres_AllocAndZero( sizeof( FPadio_Sample_t ) * _uSamplesPerBuffer );

		if( ! ( _papaoSamplesA[ uIndex ] && _papaoSamplesB[ uIndex ] ) )
		{
			DEVPRINTF( "[ FPADIO ] Error %u: Can't allocate memory for buffers !!!\n", __LINE__ );
			fres_ReleaseFrame( oTempResFrame );
			CloseHandle( _hPollingThreadMutex );
			CloseHandle( _hSamplesAndDevicesMutex );
			return FPADIO_ERROR;
		}
	}
	//
	////

	_papaoCurrentSamples = _papaoSamplesA;
	_uValidSamples = 0;
	//
	//// Allocate buffers memory.

	////
	//
	DWORD dwThreadID;
	_hPollingThread = CreateThread( NULL, 0, _fpadio_SamplingThread, NULL, CREATE_SUSPENDED, &dwThreadID );
	if( ! _hPollingThread )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: CreateThread() failed !!!\n", __LINE__ );
		fres_ReleaseFrame( oTempResFrame );
		CloseHandle( _hPollingThreadMutex );
		CloseHandle( _hSamplesAndDevicesMutex );
		return FPADIO_ERROR;
	}
	SetThreadPriority( _hPollingThread, THREAD_PRIORITY_ABOVE_NORMAL );
	//
	////

	fang_MemZero( _aoDevices, sizeof( _aoDevices ) );

	DWORD dwExitCode;

	////
	//
	if( FAILED( DirectInput8Create( (HINSTANCE)poInit->DX8ONLY_ohInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (VOID**)&_pDInput, NULL ) ) )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: DirectInput8Create() failed !!!\n", __LINE__ );
		ReleaseMutex( _hPollingThreadMutex );
		ResumeThread( _hPollingThread );
		do
		{
			Sleep( 10 );
			GetExitCodeThread( _hPollingThread, &dwExitCode );

		} while( STILL_ACTIVE == dwExitCode );
		CloseHandle( _hPollingThreadMutex );
		CloseHandle( _hSamplesAndDevicesMutex );
		fres_ReleaseFrame( oTempResFrame );
		return FPADIO_ERROR;
	}
	//
	////

	////
	//
	// PC port: XInput for Xbox-class controllers, except for the Input Setup
	// dialog, which needs raw DirectInput devices.
	for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		_anSlotXInputUser[ uIndex ] = -1;
		_anSlotDIDevice[ uIndex ] = -1;
		_aafSlotVibe[ uIndex ][ 0 ] = _aafSlotVibe[ uIndex ][ 1 ] = 0.0f;
	}
	fang_MemZero( _adwXInputNextProbe, sizeof( _adwXInputNextProbe ) );
	if( FPADIO_INPUT_EMULATION_PLATFORM_NONE != poInit->DX8ONLY_uInputEmulationPlatform )
	{
		_LoadXInput();
		fkbm_Install();
	}

	u32 uCount = 0;
	if( FAILED( _pDInput->EnumDevices( DI8DEVCLASS_GAMECTRL, _EnumDevicesCallback, &uCount, DIEDFL_ATTACHEDONLY ) ) )
	{
		DEVPRINTF( "[ FPADIO ] Error %u: EnumDevices() failed !!!\n", __LINE__ );
		ReleaseMutex( _hPollingThreadMutex );
		ResumeThread( _hPollingThread );
		do
		{
			Sleep( 10 );
			GetExitCodeThread( _hPollingThread, &dwExitCode );

		} while( STILL_ACTIVE == dwExitCode );
		CloseHandle( _hPollingThreadMutex );
		CloseHandle( _hSamplesAndDevicesMutex );
		FDX8_SAFE_RELEASE( _pDInput );
		_UnloadXInput();
		fkbm_Uninstall();
		fres_ReleaseFrame( oTempResFrame );
		return FPADIO_ERROR;
	}

	if( ! uCount )
	{
		// PC port: don't hard-fail when no DirectInput controller is attached.
		// XInput pads are picked up by the sampling thread whenever they appear;
		// the original dev build refused to start here.
		DEVPRINTF( "[ FPADIO ] No DirectInput-only controllers attached.\n" );
	}
	//
	////

	u32 uTemp;

	////
	//
	HWND hWnd = (HWND)poInit->DX8ONLY_ohWnd;

	DIDEVCAPS oDevCaps;
	oDevCaps.dwSize = sizeof( DIDEVCAPS );
	_EnumAxesCallbackParam_t oEnumAxesCallbackParam;

	for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		if( _aoDevices[ uIndex ].bEnumerated )
		{
			//// Gamepad data format.
			//
			if( FAILED( _aoDevices[ uIndex ].poDIDevice->SetDataFormat( &c_dfDIJoystick2 ) ) )
			{
				DEVPRINTF( "[ FPADIO ] Error %u: SetDataFormat() failed for device #%u !!!\n", __LINE__, uIndex );
				FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
				_aoDevices[ uIndex ].bEnumerated = FALSE;
				continue;
			}
			//
			////

			//// Cooperative level.
			//
			if( FAILED( _aoDevices[ uIndex ].poDIDevice->SetCooperativeLevel( hWnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND ) ) )
			{
				DEVPRINTF( "[ FPADIO ] Error %u: SetCooperativeLevel() failed for device #%u !!!\n", __LINE__, uIndex );
				FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
				_aoDevices[ uIndex ].bEnumerated = FALSE;
				continue;
			}
			//
			////

			//// Capabilities.
			//
			if( FAILED( _aoDevices[ uIndex ].poDIDevice->GetCapabilities( &oDevCaps ) ) )
			{
				DEVPRINTF( "[ FPADIO ] Error %u: GetCapabilities() failed for device #%u !!!\n", __LINE__, uIndex );
				FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
				_aoDevices[ uIndex ].bEnumerated = FALSE;
				continue;
			}

			_aoDevices[ uIndex ].uPOVs    = oDevCaps.dwPOVs;
			_aoDevices[ uIndex ].uAxis    = FMATH_MIN( oDevCaps.dwAxes, 6 ); // Use, at the most, the first 6 axes.
			_aoDevices[ uIndex ].uButtons = FMATH_MIN( oDevCaps.dwButtons, ( FPADIO_MAX_INPUTS - oDevCaps.dwAxes ) ); // Use, at the most, the first ( FPADIO_MAX_INPUTS - oDevCaps.dwAxes ) buttons.

			////
			//
			_aoDevices[ uIndex ].oInfo.uInputs = _aoDevices[ uIndex ].uAxis + _aoDevices[ uIndex ].uButtons;

			for( uTemp = 0; uTemp < _aoDevices[ uIndex ].uAxis; ++uTemp )
			{
				_aoDevices[ uIndex ].oInfo.aeInputIDs[ uTemp ] = FPADIO_INPUT_DX_AXIS;
			}

			for( ; uTemp < _aoDevices[ uIndex ].oInfo.uInputs; ++uTemp )
			{
				_aoDevices[ uIndex ].oInfo.aeInputIDs[ uTemp ] = FPADIO_INPUT_DX_BUTTON;
			}
			//
			////
			//
			//// Capabilities.

			oEnumAxesCallbackParam.uAxisIndex = 0;
			oEnumAxesCallbackParam.uCurrentDeviceIndex = uIndex;
			if( FAILED( _aoDevices[ uIndex ].poDIDevice->EnumObjects( _EnumAxesCallback, &oEnumAxesCallbackParam, DIDFT_AXIS ) ) )
			{
				DEVPRINTF( "[ FPADIO ] Error %u: EnumObjects() failed for device #%u !!!\n", __LINE__, uIndex );
				FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
				_aoDevices[ uIndex ].bEnumerated = FALSE;
				continue;
			}

			//// Acquire.
			//
			if( FAILED( _aoDevices[ uIndex ].poDIDevice->Acquire() ) )
			{
				DEVPRINTF( "[ FPADIO ] Error %u: Acquire() failed for device #%u !!!\n", __LINE__, uIndex );
				FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
				_aoDevices[ uIndex ].bEnumerated = FALSE;
				continue;
			}
			_aoDevices[ uIndex ].bAcquired = TRUE;
			//
			////
		}
	}
	//
	////

	////
	//
	for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		if( ( _aoDevices[ uIndex ].bAcquired ) &&
			( FPADIO_INPUT_EMULATION_PLATFORM_NONE != poInit->DX8ONLY_uInputEmulationPlatform ) &&
			// PC port: an unset emulation device name means "no emulation";
			// the original strstr(name, "") matched every device and then
			// asserted on the zero-length string.
			( poInit->DX8ONLY_pszInputEmulationDevName ) &&
			( *( poInit->DX8ONLY_pszInputEmulationDevName ) ) &&
			( strstr( _aoDevices[ uIndex ].oInfo.szName, (char *)poInit->DX8ONLY_pszInputEmulationDevName ) ) )
		{
			FASSERT_MSG( poInit->DX8ONLY_pauInputEmulationMap,          "[ FPADIO ] Error: NULL pointer !!!" );

			_auInputEmulationPlatform[ uIndex ] = poInit->DX8ONLY_uInputEmulationPlatform;

			if( FPADIO_INPUT_EMULATION_PLATFORM_XB == _auInputEmulationPlatform[ uIndex ] ) // XB
			{
				for( uTemp = 0; uTemp < 6; ++uTemp )
				{
					_auInputEmulationMap[ uTemp ] = poInit->DX8ONLY_pauInputEmulationMap[ uTemp + 24 ];
				}

				for( uTemp = 0; uTemp < 13; ++uTemp )
				{
					_auInputEmulationMap[ uTemp + 6 ] = poInit->DX8ONLY_pauInputEmulationMap[ uTemp ];
				}

				_aoDevices[ uIndex ].oInfo.uInputs = FPADIO_MAX_INPUTS;
			}
			else if( FPADIO_INPUT_EMULATION_PLATFORM_GC == _auInputEmulationPlatform[ uIndex ] ) // GC
			{
				for( uTemp = 0; uTemp < 6; ++uTemp )
				{
					_auInputEmulationMap[ uTemp ] = poInit->DX8ONLY_pauInputEmulationMap[ uTemp + 30 ];
				}

				for( uTemp = 0; uTemp < 11; ++uTemp )
				{
					_auInputEmulationMap[ uTemp + 6 ] = poInit->DX8ONLY_pauInputEmulationMap[ uTemp + 13 ];
				}

				_aoDevices[ uIndex ].oInfo.uInputs = ( FPADIO_MAX_INPUTS - 2 );
			}
			else
			{
				FASSERT_NOW_MSG( "[ FPADIO ] Error: Unsupported platform emulation specified !!!" );
			}
		}
		else
		{
			_auInputEmulationPlatform[ uIndex ] = FPADIO_INPUT_EMULATION_PLATFORM_NONE;

			// PC port: the game asks for an emulated console pad, so with no
			// Input Setup map configured fall back to the built-in mapping for
			// modern controllers. The Input Setup dialog itself passes
			// PLATFORM_NONE and keeps the raw per-input path it needs to let
			// the user identify physical inputs.
			if( ( FPADIO_INPUT_EMULATION_PLATFORM_NONE != poInit->DX8ONLY_uInputEmulationPlatform ) &&
				( _aoDevices[ uIndex ].bAcquired ) )
			{
				_ResolveDefaultPadMapping( &( _aoDevices[ uIndex ] ) );
			}
		}
	}
	//
	////

	_bModuleInstalled = TRUE;

	ResumeThread( _hPollingThread );

	return FPADIO_NO_ERROR;

} // fpadio_Install

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fpadio_Uninstall( void )
{
	if( ! _bModuleInstalled )
	{
		return;
	}

	ReleaseMutex( _hPollingThreadMutex );

	DWORD dwExitCode;
	do
	{
		Sleep( 10 );
		GetExitCodeThread( _hPollingThread, &dwExitCode );

	} while( STILL_ACTIVE == dwExitCode );

	for( u32 uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		if( _aoDevices[ uIndex ].bAcquired )
		{
			_aoDevices[ uIndex ].poDIDevice->Unacquire();
			FDX8_SAFE_RELEASE( _aoDevices[ uIndex ].poDIDevice );
		}
	}

	FDX8_SAFE_RELEASE( _pDInput );

	_UnloadXInput();
	fkbm_Uninstall();

	CloseHandle( _hPollingThreadMutex );
	CloseHandle( _hSamplesAndDevicesMutex );

	_bModuleInstalled = FALSE;

} // fpadio_Uninstall

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BOOL fpadio_IsInstalled( void )
{
	return _bModuleInstalled;

} // fpadio_IsInstalled

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// PC port: rumble. fforce (fxbforce.cpp, shared with the Xbox build) reports a
// coarse and a fine motor level per port; XInput pads get them as the low- and
// high-frequency motors. DirectInput pads do not rumble.
void fpadio_SetForcefeedback_XB( u32 uDeviceIndex, f32 fUnitVibeCoarse, f32 fUnitVibeFine )
{
	if( ! _bModuleInstalled || ( uDeviceIndex >= FPADIO_MAX_DEVICES ) )
	{
		return;
	}

	FMATH_CLAMP( fUnitVibeCoarse, 0.0f, 1.0f );
	FMATH_CLAMP( fUnitVibeFine, 0.0f, 1.0f );
	_aafSlotVibe[ uDeviceIndex ][ 0 ] = fUnitVibeCoarse;
	_aafSlotVibe[ uDeviceIndex ][ 1 ] = fUnitVibeFine;

} // fpadio_SetForcefeedback_XB

void fpadio_ApplyAllForcefeedbacks( void )
{
	FASSERT_MSG( _bModuleInstalled, "[ FPADIO ] Error: System not installed !!!" );

	if( ! _pFcnXInputSetState )
	{
		return;
	}

	WORD aawWanted[ _XINPUT_USER_COUNT ][ 2 ];
	u32 uIndex;

	fang_MemZero( aawWanted, sizeof( aawWanted ) );

	WaitForSingleObject( _hSamplesAndDevicesMutex, INFINITE );
	for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex )
	{
		s32 nUser = _anSlotXInputUser[ uIndex ];
		if( nUser >= 0 && nUser < _XINPUT_USER_COUNT )
		{
			aawWanted[ nUser ][ 0 ] = (WORD)fmath_FloatToU32( _aafSlotVibe[ uIndex ][ 0 ] * 65535.0f );
			aawWanted[ nUser ][ 1 ] = (WORD)fmath_FloatToU32( _aafSlotVibe[ uIndex ][ 1 ] * 65535.0f );
		}
	}
	ReleaseMutex( _hSamplesAndDevicesMutex );

	for( uIndex = 0; uIndex < _XINPUT_USER_COUNT; ++uIndex )
	{
		if( ( aawWanted[ uIndex ][ 0 ] != _aawXInputSentVibe[ uIndex ][ 0 ] ) || ( aawWanted[ uIndex ][ 1 ] != _aawXInputSentVibe[ uIndex ][ 1 ] ) )
		{
			XINPUT_VIBRATION oVibe;
			oVibe.wLeftMotorSpeed  = aawWanted[ uIndex ][ 0 ];
			oVibe.wRightMotorSpeed = aawWanted[ uIndex ][ 1 ];
			if( ERROR_SUCCESS == _pFcnXInputSetState( uIndex, &oVibe ) )
			{
				_aawXInputSentVibe[ uIndex ][ 0 ] = oVibe.wLeftMotorSpeed;
				_aawXInputSentVibe[ uIndex ][ 1 ] = oVibe.wRightMotorSpeed;
			}
		}
	}

} // fpadio_ApplyAllForcefeedbacks

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fpadio_GetSamples( u32 *puValidSamples, FPadio_Sample_t ***ppapaoSamples )
{
	FASSERT_MSG( _bModuleInstalled, "[ FPADIO ] Error: System not installed !!!" );
	FASSERT_MSG( puValidSamples,    "[ FPADIO ] Error: NULL pointer !!!" );
	FASSERT_MSG( ppapaoSamples,     "[ FPADIO ] Error: NULL pointer !!!" );

	WaitForSingleObject( _hSamplesAndDevicesMutex, INFINITE );

	*puValidSamples = _uValidSamples;
	_uValidSamples = 0;
	*ppapaoSamples = _papaoCurrentSamples;
	_papaoCurrentSamples = ( _papaoSamplesA == _papaoCurrentSamples ) ? _papaoSamplesB : _papaoSamplesA;

	ReleaseMutex( _hSamplesAndDevicesMutex );

} // fpadio_GetSamples

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

void fpadio_GetDeviceInfo( u32 uDeviceIndex, FPadio_DeviceInfo_t *poDeviceInfo )
{
	FASSERT_MSG( _bModuleInstalled,                 "[ FPADIO ] Error: System not installed !!!" );
	FASSERT_MSG( FPADIO_MAX_DEVICES > uDeviceIndex, "[ FPADIO ] Error: Invalid device index !!!" );
	FASSERT_MSG( poDeviceInfo,                      "[ FPADIO ] Error: NULL pointer !!!" );

	WaitForSingleObject( _hSamplesAndDevicesMutex, INFINITE );

	// PC port: port slots are reassigned as controllers come and go.
	if( _anSlotXInputUser[ uDeviceIndex ] >= 0 )
	{
		fang_MemZero( poDeviceInfo, sizeof( *poDeviceInfo ) );
		sprintf( poDeviceInfo->szName, "XInput Controller %d", _anSlotXInputUser[ uDeviceIndex ] + 1 );
		poDeviceInfo->oeID = FPADIO_INPUT_DX_GAMEPAD;
		poDeviceInfo->uInputs = FPADIO_MAX_INPUTS;
		for( u32 uInput = 0; uInput < FPADIO_MAX_INPUTS; ++uInput )
		{
			poDeviceInfo->aeInputIDs[ uInput ] = (FPadio_InputID_e)( uInput + 1 );
		}
	}
	else if( _anSlotDIDevice[ uDeviceIndex ] >= 0 )
	{
		fang_MemCopy( poDeviceInfo, &( _aoDevices[ _anSlotDIDevice[ uDeviceIndex ] ].oInfo ), sizeof( *poDeviceInfo ) );
	}
	else
	{
		fang_MemCopy( poDeviceInfo, &( _aoDevices[ uDeviceIndex ].oInfo ), sizeof( _aoDevices[ uDeviceIndex ].oInfo ) );
	}

	ReleaseMutex( _hSamplesAndDevicesMutex );

} // fpadio_GetDeviceInfo

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

// PC port: samples one DirectInput device (the original per-device body of the
// sampling thread). Returns FALSE if the device is gone.
static BOOL _SampleDirectInputDevice( u32 uIndex, f32 *pafInputValues ) {
	_Device_t *poTempDevice = &( _aoDevices[ uIndex ] );
	DIJOYSTATE2 oTempState;
	u32 uTemp, uCount;
	f32 fX, fY;

				//// Sample.
				if( FAILED( poTempDevice->poDIDevice->Poll() ) ) {
					DEVPRINTF( "[ FPADIO ] Error %u: Poll() failed !!!\n", __LINE__ );
					poTempDevice->poDIDevice->Unacquire();
					FDX8_SAFE_RELEASE( poTempDevice->poDIDevice );
					poTempDevice->bAcquired = FALSE;
					return FALSE;
				}

				//// Get values.
				if( FAILED( poTempDevice->poDIDevice->GetDeviceState( sizeof( DIJOYSTATE2 ), &oTempState ) ) ) {
					DEVPRINTF( "[ FPADIO ] Error %u: GetDeviceState() failed !!!\n", __LINE__ );
					poTempDevice->poDIDevice->Unacquire();
					FDX8_SAFE_RELEASE( poTempDevice->poDIDevice );
					poTempDevice->bAcquired = FALSE;
					return FALSE;
				}

				// PC port: modern controllers go through the built-in mapping
				// instead of the dev Input Setup translation table.
				if( poTempDevice->bUseDefaultMap ) {
					_SampleDefaultPad( poTempDevice, &oTempState, pafInputValues );
					return TRUE;
				}


				/////////////
				// LEFT STICK
				/////////////

				// Left X
				if( _auInputEmulationMap[0] ) {
					fX = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[0] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					_ApplyDeadzone( fX );						
				} else {
					fX = 0.0f;
				}
				// Left Y
				if( _auInputEmulationMap[1] ) {
					fY = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[1] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					fY = -fY;												
					_ApplyDeadzone( fY );
				} else {
					fY = 0.0f;
				}
				// Fixup the left x,y axis
				_RenormalizeStick( fX, fY );
				// Record the values
				pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_X - 1 ) ] = fX;
				pafInputValues[ ( FPADIO_INPUT_STICK_LEFT_Y - 1 ) ] = fY;


				///////////////
				// RIGHT STICK
				///////////////

				// Right X
				if( _auInputEmulationMap[2] ) {
					fX = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[2] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					_ApplyDeadzone( fX );						
				} else {
					fX = 0.0f;
				}
				// Right Y
				if( _auInputEmulationMap[3] ) {
					fY = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[3] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					fY = -fY;												
					_ApplyDeadzone( fY );
				} else {
					fY = 0.0f;
				}
				// Fixup the right x,y axis
				_RenormalizeStick( fX, fY );
				// Record the values
				pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_X - 1 ) ] = fX;
				pafInputValues[ ( FPADIO_INPUT_STICK_RIGHT_Y - 1 ) ] = fY;
			
				
				////////////
				// D PAD
				////////////
				
				// x
				if( _auInputEmulationMap[4] ) {
					fX = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[4] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					_ApplyDeadzone( fX );
					pafInputValues[ ( FPADIO_INPUT_DPAD_X - 1 ) ] = fX * _OO_ONE_MINUS_DEADZONE;
				} else {
					pafInputValues[ ( FPADIO_INPUT_DPAD_X - 1 ) ] = 0.0f;
				}
				// y
				if( _auInputEmulationMap[5] ) {
					fY = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ _auInputEmulationMap[5] - 1 ] ] ) * _OO_AXIS_RANGE_MAX );
					fY = -fY;
					_ApplyDeadzone( fY );
					pafInputValues[ ( FPADIO_INPUT_DPAD_Y - 1 ) ] = fY * _OO_ONE_MINUS_DEADZONE;
				}
				else
				{
					pafInputValues[ ( FPADIO_INPUT_DPAD_Y - 1 ) ] = 0.0f;
				}

				if( FPADIO_INPUT_EMULATION_PLATFORM_XB == _auInputEmulationPlatform[ uIndex ] ) {
					// XB

					// handle the buttons
					pafInputValues[ ( FPADIO_INPUT_RESET                  - 1 ) ] = _auInputEmulationMap[  6 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  6 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_START                  - 1 ) ] = _auInputEmulationMap[  7 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  7 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_BACK        - 1 ) ] = _auInputEmulationMap[  8 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  8 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_BLACK       - 1 ) ] = _auInputEmulationMap[  9 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  9 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_XB_ABUTTON_WHITE       - 1 ) ] = _auInputEmulationMap[ 10 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 10 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_BOTTOM           - 1 ) ] = _auInputEmulationMap[ 11 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 11 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_RIGHT            - 1 ) ] = _auInputEmulationMap[ 12 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 12 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_LEFT             - 1 ) ] = _auInputEmulationMap[ 13 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 13 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_TOP              - 1 ) ] = _auInputEmulationMap[ 14 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 14 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_TRIGGER_LEFT           - 1 ) ] = _auInputEmulationMap[ 15 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 15 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_TRIGGER_RIGHT          - 1 ) ] = _auInputEmulationMap[ 16 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 16 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_LEFT  - 1 ) ] = _auInputEmulationMap[ 17 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 17 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_XB_DBUTTON_STICK_RIGHT - 1 ) ] = _auInputEmulationMap[ 18 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 18 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;

				} else if( FPADIO_INPUT_EMULATION_PLATFORM_GC == _auInputEmulationPlatform[ uIndex ] ) {
					// GC

					// handle the buttons
					pafInputValues[ ( FPADIO_INPUT_RESET                    - 1 ) ] = _auInputEmulationMap[  6 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  6 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_START                    - 1 ) ] = _auInputEmulationMap[  7 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  7 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_BOTTOM             - 1 ) ] = _auInputEmulationMap[  8 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  8 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_LEFT               - 1 ) ] = _auInputEmulationMap[  9 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[  9 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_RIGHT              - 1 ) ] = _auInputEmulationMap[ 10 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 10 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_CROSS_TOP                - 1 ) ] = _auInputEmulationMap[ 11 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 11 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_GC_DBUTTON_TRIGGER_Z     - 1 ) ] = _auInputEmulationMap[ 12 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 12 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_TRIGGER_LEFT             - 1 ) ] = _auInputEmulationMap[ 13 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 13 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_TRIGGER_RIGHT            - 1 ) ] = _auInputEmulationMap[ 14 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 14 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_GC_DBUTTON_TRIGGER_RIGHT - 1 ) ] = _auInputEmulationMap[ 15 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 15 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;
					pafInputValues[ ( FPADIO_INPUT_GC_DBUTTON_TRIGGER_LEFT  - 1 ) ] = _auInputEmulationMap[ 16 ] ? ( ( oTempState.rgbButtons[ _auInputEmulationMap[ 16 ] - 1 ] & 0x80 ) ? 1.0f : 0.0f ) : 0.0f;

				} else {
					// UNKNOWN PLATFORM

					//// Axes.
					for( uTemp = 0; uTemp < poTempDevice->uAxis; ++uTemp ) {
						pafInputValues[ uTemp ] = ( (f32)( ((s32 *)&oTempState)[ poTempDevice->auAxesOffset[ uTemp ] ] ) * _OO_AXIS_RANGE_MAX );
					}
					
					uCount = uTemp;

					//// Buttons.
					for( uTemp = 0; uTemp < poTempDevice->uButtons; ++uTemp ) {
						pafInputValues[ uCount + uTemp ] = ( oTempState.rgbButtons[ uTemp ] & 0x80 ) ? 1.0f : 0.0f;
					}
				}

	return TRUE;

} // _SampleDirectInputDevice

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

DWORD WINAPI _fpadio_SamplingThread( LPVOID pParam ) {
	FPadio_Sample_t *poTempSample;
	u32 uIndex, uSlot;

	do {
		WaitForSingleObject( _hSamplesAndDevicesMutex, INFINITE );

		uSlot = 0;

		// PC port: connected XInput pads take the first port slots.
		if( _pFcnXInputGetState && !Fang_ConfigDefs.bPadio_IgnoreDevices ) {
			DWORD dwNow = GetTickCount();
			XINPUT_STATE oState;

			for( uIndex = 0; ( uIndex < _XINPUT_USER_COUNT ) && ( uSlot < FPADIO_MAX_DEVICES ); ++uIndex ) {
				if( !_abXInputConnected[ uIndex ] && ( (s32)( dwNow - _adwXInputNextProbe[ uIndex ] ) < 0 ) ) {
					continue;
				}

				if( _pFcnXInputGetState( uIndex, &oState ) != ERROR_SUCCESS ) {
					if( _abXInputConnected[ uIndex ] ) {
						DEVPRINTF( "[ FPADIO ] XInput controller %u disconnected.\n", uIndex + 1 );
					}
					_abXInputConnected[ uIndex ] = FALSE;
					_adwXInputNextProbe[ uIndex ] = dwNow + _XINPUT_PROBE_INTERVAL_MS;
					continue;
				}

				if( !_abXInputConnected[ uIndex ] ) {
					DEVPRINTF( "[ FPADIO ] XInput controller %u connected (port %u).\n", uIndex + 1, uSlot + 1 );
					_abXInputConnected[ uIndex ] = TRUE;
					if( fkbm_IsInstalled() ) {
						fkbm_NoteGamepadInput();	// PC port: prompts show pad buttons for a controller that was just plugged in
					}
				}

				poTempSample = (FPadio_Sample_t *)&( _papaoCurrentSamples[ uSlot ][ _uValidSamples ] );
				_SampleXInputPad( &oState.Gamepad, poTempSample->afInputValues );
				poTempSample->bValid = TRUE;
				_anSlotXInputUser[ uSlot ] = (s32)uIndex;
				_anSlotDIDevice[ uSlot ] = -1;
				++uSlot;
			}
		}

		// Then DirectInput devices, in enumeration order.
		for( uIndex = 0; ( uIndex < FPADIO_MAX_DEVICES ) && ( uSlot < FPADIO_MAX_DEVICES ); ++uIndex ) {
			if( !_aoDevices[ uIndex ].bAcquired || Fang_ConfigDefs.bPadio_IgnoreDevices ) {
				continue;
			}

			poTempSample = (FPadio_Sample_t *)&( _papaoCurrentSamples[ uSlot ][ _uValidSamples ] );
			if( _SampleDirectInputDevice( uIndex, poTempSample->afInputValues ) ) {
				poTempSample->bValid = TRUE;
				_anSlotXInputUser[ uSlot ] = -1;
				_anSlotDIDevice[ uSlot ] = (s32)uIndex;
				++uSlot;
			}
		}

		// PC port: a controller input pushed past halfway tells button prompts to
		// show the pad's buttons again (fkbm_IsKeyboardLastUsed). Only presses
		// count, not held values, so an axis resting at an end changes nothing.
		if( fkbm_IsInstalled() ) {
			static u32 _auHeldInputs[ FPADIO_MAX_DEVICES ];
			BOOL bPressed = FALSE;
			for( uIndex = 0; uIndex < FPADIO_MAX_DEVICES; ++uIndex ) {
				u32 uHeld = 0;
				if( uIndex < uSlot ) {
					const f32 *pafValues = _papaoCurrentSamples[ uIndex ][ _uValidSamples ].afInputValues;
					for( u32 uInput = 0; uInput < FPADIO_MAX_INPUTS; ++uInput ) {
						if( FMATH_FABS( pafValues[ uInput ] ) > 0.5f ) {
							uHeld |= ( 1 << uInput );
						}
					}
				}
				bPressed |= ( ( uHeld & ~_auHeldInputs[ uIndex ] ) != 0 );
				_auHeldInputs[ uIndex ] = uHeld;
			}
			if( bPressed ) {
				fkbm_NoteGamepadInput();
			}
		}

		// PC port: keyboard and mouse buttons act on port 0. With no controller
		// they are port 0; with one they merge in, strongest input winning, so
		// either can be used at any moment.
		if( fkbm_IsInstalled() ) {
			f32 afKbm[ FPADIO_MAX_INPUTS ];
			BOOL bKbmActive = fkbm_SamplePad( afKbm );

			if( uSlot == 0 ) {
				poTempSample = (FPadio_Sample_t *)&( _papaoCurrentSamples[ 0 ][ _uValidSamples ] );
				fang_MemCopy( poTempSample->afInputValues, afKbm, sizeof( afKbm ) );
				poTempSample->bValid = TRUE;
				_anSlotXInputUser[ 0 ] = -1;
				_anSlotDIDevice[ 0 ] = -1;
				uSlot = 1;
			} else if( bKbmActive ) {
				poTempSample = (FPadio_Sample_t *)&( _papaoCurrentSamples[ 0 ][ _uValidSamples ] );
				for( uIndex = 0; uIndex < FPADIO_MAX_INPUTS; ++uIndex ) {
					if( FMATH_FABS( afKbm[ uIndex ] ) > FMATH_FABS( poTempSample->afInputValues[ uIndex ] ) ) {
						poTempSample->afInputValues[ uIndex ] = afKbm[ uIndex ];
					}
				}
			}
		}

		for( ; uSlot < FPADIO_MAX_DEVICES; ++uSlot ) {
			_papaoCurrentSamples[ uSlot ][ _uValidSamples ].bValid = FALSE;
			_anSlotXInputUser[ uSlot ] = -1;
			_anSlotDIDevice[ uSlot ] = -1;
		}

		if( _uValidSamples < ( _uSamplesPerBuffer - 1 ) ) {
			++_uValidSamples;
		}

		ReleaseMutex( _hSamplesAndDevicesMutex );

	} while( WAIT_TIMEOUT == WaitForSingleObject( _hPollingThreadMutex, _uMiliSecBetweenSamples ) );

	return 0; // no error.

} // _fpadio_SamplingThread

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -


