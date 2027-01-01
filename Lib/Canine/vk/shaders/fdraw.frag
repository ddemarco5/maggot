// fdraw.frag - Shapes, for fdraw_vk.cpp.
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

// The numbers of FDrawColorFunc_e. C and A are colour and alpha, of the texture (T) or the shape (I).
const uint DECAL_AI = 0;
const uint DECALTEX_AI = 1;
const uint DECALTEX_AT = 2;
const uint DIFFUSETEX_AI = 3;
const uint DIFFUSETEX_AT = 4;
const uint DIFFUSETEX_AIAT = 5;
const uint SPECULARTEX_AT = 6;
const uint ADD = 7;
const uint BLEND_AIPLUSAT = 8;
const uint CT_PLUS_CIAT_AI = 9;
const uint DECALTEX_AI_INTENSITY = 10;

layout( constant_id = 0 ) const uint ALPHA_TEST = ALWAYS;
layout( constant_id = 1 ) const uint COLOR_FUNC = DECAL_AI;

// The sizes are the ones in fvk_texture.cpp and fvk_texture.h.
layout( set = 0, binding = 0 ) uniform texture2D aTextures[4096];
layout( set = 0, binding = 1 ) uniform sampler aSamplers[32];

// The same as in fdraw.vert
layout( push_constant ) uniform Constants_t {
	mat4 ToPicture;
	float fDepthBias;
	uint nAlphaReference;		// From 0 to 255
	uint nTexture;				// 0 for none
	uint nSampler;
	float fMipBias;
} Constants;

layout( location = 0 ) in vec4 PixelColor;
layout( location = 1 ) in vec2 PixelST;

layout( location = 0 ) out vec4 Result;


vec4 ReadTexture() {
	return texture( sampler2D( aTextures[Constants.nTexture], aSamplers[Constants.nSampler] ), PixelST, Constants.fMipBias );
}

// Without a texture, Direct3D leaves the function out.
vec4 Combine( vec4 I ) {
	if( COLOR_FUNC == DECAL_AI || Constants.nTexture == 0 ) {
		return I;
	}
	const vec4 T = ReadTexture();
	switch( COLOR_FUNC ) {
	case DECALTEX_AI:			return vec4( T.rgb, I.a );
	case DECALTEX_AT:			return T;
	case DIFFUSETEX_AI:			return vec4( I.rgb * T.rgb, I.a );
	case DIFFUSETEX_AT:			return vec4( I.rgb * T.rgb, T.a );
	case DIFFUSETEX_AIAT:		return I * T;
	case SPECULARTEX_AT:		return vec4( I.rgb * T.rgb + I.a, T.a );
	case ADD:					return I + T;
	case BLEND_AIPLUSAT:		return vec4( mix( T.rgb, I.rgb, I.a ), I.a + T.a );
	case CT_PLUS_CIAT_AI:		return vec4( T.rgb + I.rgb * T.a, I.a );
	case DECALTEX_AI_INTENSITY:	return vec4( I.rgb * dot( T.rgb, vec3( 0.3, 0.59, 0.11 ) ), I.a );
	default:					return I;
	}
}

bool PassesAlphaTest( float fAlpha ) {
	// In the middle between two steps, it is the lower one, as in Direct3D 9.
	const uint nAlpha = uint( ceil( fAlpha * 255.0 - 0.5 ) );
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
	Result = clamp( Combine( PixelColor ), 0.0, 1.0 );
	if( !PassesAlphaTest( Result.a ) ) {
		discard;
	}
}
