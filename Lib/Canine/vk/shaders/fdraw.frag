// fdraw.frag - Shapes, for fdraw_vk.cpp.
//
// TODO: Textures, and the functions that combine them with the colour (step 5e in docs/PORT_PLAN.md).
#version 460

// The numbers of FDrawAlphaTest_e in fdraw.h
const uint ALWAYS = 0;
const uint NEVER = 1;
const uint LESS = 2;
const uint LESS_OR_EQUAL = 3;
const uint EQUAL = 4;
const uint NOT_EQUAL = 5;
const uint GREATER_OR_EQUAL = 6;
const uint GREATER = 7;

layout( constant_id = 0 ) const uint ALPHA_TEST = ALWAYS;

// The same as in fdraw.vert
layout( push_constant ) uniform Constants_t {
	mat4 ToPicture;
	float fDepthBias;
	uint nAlphaReference;		// From 0 to 255
} Constants;

layout( location = 0 ) in vec4 PixelColor;

layout( location = 0 ) out vec4 Result;


bool PassesAlphaTest( float fAlpha ) {
	// In the middle between two steps, it is the lower one, as in Direct3D 9.
	const uint nAlpha = uint( ceil( clamp( fAlpha, 0.0, 1.0 ) * 255.0 - 0.5 ) );
	switch( ALPHA_TEST ) {
	case NEVER:				return false;
	case LESS:				return nAlpha < Constants.nAlphaReference;
	case LESS_OR_EQUAL:		return nAlpha <= Constants.nAlphaReference;
	case EQUAL:				return nAlpha == Constants.nAlphaReference;
	case NOT_EQUAL:			return nAlpha != Constants.nAlphaReference;
	case GREATER_OR_EQUAL:	return nAlpha >= Constants.nAlphaReference;
	case GREATER:			return nAlpha > Constants.nAlphaReference;
	default:				return true;
	}
}

void main() {
	if( !PassesAlphaTest( PixelColor.a ) ) {
		discard;
	}
	Result = PixelColor;
}
