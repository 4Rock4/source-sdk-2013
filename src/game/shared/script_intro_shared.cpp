//========= Copyright Valve Corporation, All rights reserved. ============//
#include "cbase.h"

//-----------------------------------------------------------------------------
// Purpose: Calculate the FOV for the intro sequence (needed by both server and client)
//-----------------------------------------------------------------------------
float ScriptInfo_CalculateFOV( float flFOVBlendStartTime, float flNextFOVBlendTime, int nFOV, int nNextFOV, bool bSplineRamp )
{
	const float flDuration = flNextFOVBlendTime - flFOVBlendStartTime;
	if ( flDuration <= 0.0f )
		return nNextFOV;

	// Client interpolation can briefly precede the server's command time.
	// Keep both ramp types within the requested FOV range.
	float flFraction = clamp( ( gpGlobals->curtime - flFOVBlendStartTime ) / flDuration, 0.0f, 1.0f );
	if ( bSplineRamp )
		flFraction = SimpleSpline( flFraction );

	return Lerp( flFraction, (float)nFOV, (float)nNextFOV );
}
