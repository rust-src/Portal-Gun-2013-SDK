//========= Portal Gun for TF2 - original implementation =================//
//
// Purpose: See tf_weapon_portalgun.h for the full design/status notes.
//
//==========================================================================//

#include "cbase.h"
#include "tf_weapon_portalgun.h"
#include "tf_gamerules.h"
#include "in_buttons.h"

#if defined( CLIENT_DLL )
#include "c_tf_player.h"
#else
#include "tf_player.h"
#include "collisionutils.h"
#include "tf_fx.h"
#include "recipientfilter.h"
#endif

//=============================================================================
//
// Weapon Portalgun tables.
//
CREATE_SIMPLE_WEAPON_TABLE( TFWeaponPortalgun, tf_weapon_portalgun )

// Dot-product tolerance between the center hit's normal and each corner
// trace's normal. ~0.95 ≈ 18 degrees.
#define PORTALGUN_SURFACE_ANGLE_TOLERANCE	0.95f

//-----------------------------------------------------------------------------
CTFWeaponPortalgun::CTFWeaponPortalgun()
{
}

//-----------------------------------------------------------------------------
void CTFWeaponPortalgun::Precache( void )
{
	BaseClass::Precache();

	// TF2 migrated the Scattergun to the newer "c_models" combined
	// view/world system in the August 15, 2012 (Mann vs. Machine) update.
	// That combined-model routing is proprietary logic compiled into TF2's
	// own client/server binaries -- confirmed NOT present anywhere in this
	// open-source SDK checkout (grepped the weapon parsing/rendering code).
	//
	// This mod's own weapon parser (weapon_parse.cpp) only understands the
	// classic two-key scheme: "viewmodel" (first person) / "playermodel"
	// (third person). Scattergun's original classic-scheme model files
	// still ship in a live TF2 install for backward compatibility -- those
	// are the ones that work with OUR parser.
	PrecacheModel( "models/weapons/v_models/v_scattergun_scout.mdl" );
	PrecacheModel( "models/weapons/w_models/w_scattergun.mdl" );

#if defined( GAME_DLL )
	// NOTE: no particle-system precache here. The portal surface itself is
	// drawn by C_TFPortal::DrawModel() using Portal's real portal_1/2_particle
	// texture (see c_tf_portal.cpp) -- that's the actual visual now, not a
	// particle effect. We don't have verified real Portal particle-system
	// names (would need the .pcf files inspected), so rather than guess
	// another placeholder we're not using any burst particle at placement.

	// All Portalgun.* entries are defined in scripts/game_sounds_portalgun.txt
	// which is registered via scripts/game_sounds_manifest.txt.
	// The underlying WAV files live in Portal's "sound/" folder --
	// see game_sounds_portalgun.txt for the copy list.
	PrecacheScriptSound( "Portalgun.shoot_blue" );
	PrecacheScriptSound( "Portalgun.shoot_orange" );
	PrecacheScriptSound( "Portalgun.portal_open_blue" );
	PrecacheScriptSound( "Portalgun.portal_open_orange" );
	PrecacheScriptSound( "Portalgun.portal_invalid" );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Fire/move the BLUE portal.
//-----------------------------------------------------------------------------
void CTFWeaponPortalgun::PrimaryAttack( void )
{
	if ( !CanAttack() )
		return;

	m_iWeaponMode = TF_WEAPON_PRIMARY_MODE;

	FirePortal( PORTAL_COLOR_BLUE );

	// Independent fire-rate gate per portal colour.
	m_flNextPrimaryAttack = gpGlobals->curtime + 0.5f;
}

//-----------------------------------------------------------------------------
// Purpose: Fire/move the ORANGE portal.
//-----------------------------------------------------------------------------
void CTFWeaponPortalgun::SecondaryAttack( void )
{
	if ( !CanAttack() )
		return;

	m_iWeaponMode = TF_WEAPON_SECONDARY_MODE;

	FirePortal( PORTAL_COLOR_ORANGE );

	m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
}

//-----------------------------------------------------------------------------
// Purpose: Traces from the player's eyes, validates the surface, and (on the
//          server) creates/moves the portal entity.  Portal creation is
//          server-authoritative only - see header for why.
//-----------------------------------------------------------------------------
void CTFWeaponPortalgun::FirePortal( PortalColor_t portalColor )
{
	CTFPlayer *pPlayer = ToTFPlayer( GetOwner() );
	if ( !pPlayer )
		return;

	Vector vecSrc = pPlayer->EyePosition();
	Vector vecAiming;
	pPlayer->EyeVectors( &vecAiming );

	trace_t tr;
	UTIL_TraceLine( vecSrc, vecSrc + vecAiming * TF_PORTAL_MAX_RANGE,
	                MASK_SOLID_BRUSHONLY, pPlayer, COLLISION_GROUP_NONE, &tr );

	Vector vecRight, vecUp;
	bool bValidPlacement = IsValidPortalPlacement( tr, vecRight, vecUp );

#if defined( GAME_DLL )
	if ( !bValidPlacement )
	{
		EmitSound( "Portalgun.portal_invalid" );
		return;
	}

	CTFPortal *pPortal = m_hPortal[ portalColor ].Get();
	if ( !pPortal )
	{
		pPortal = static_cast< CTFPortal * >( CreateEntityByName( "tf_portal" ) );
		if ( !pPortal )
			return;

		DispatchSpawn( pPortal );
		pPortal->SetPortalColor( portalColor );
		m_hPortal[ portalColor ] = pPortal;
	}

	QAngle angPlacement;
	VectorAngles( tr.plane.normal, vecUp, angPlacement );
	pPortal->PlaceAt( tr.endpos, angPlacement, tr.plane.normal );

	// Link the pair together as soon as both exist.
	PortalColor_t otherColor = ( portalColor == PORTAL_COLOR_BLUE ) ? PORTAL_COLOR_ORANGE : PORTAL_COLOR_BLUE;
	CTFPortal *pOtherPortal = m_hPortal[ otherColor ].Get();
	if ( pOtherPortal )
	{
		pPortal->LinkTo( pOtherPortal );
	}

	// Gun-fire sound plays from the weapon (player position).
	const char *pszFireSound = ( portalColor == PORTAL_COLOR_BLUE )
		? "Portalgun.shoot_blue" : "Portalgun.shoot_orange";
	EmitSound( pszFireSound );

	// Portal-open sound plays from the wall where the portal landed.
	const char *pszOpenSound = ( portalColor == PORTAL_COLOR_BLUE )
		? "Portalgun.portal_open_blue" : "Portalgun.portal_open_orange";

	CPVSFilter filter( tr.endpos );
	EmitSound( filter, entindex(), pszOpenSound, &tr.endpos );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Checks that the full footprint lies on one continuous, flat
//          surface.  See header for full description.
//-----------------------------------------------------------------------------
bool CTFWeaponPortalgun::IsValidPortalPlacement( const trace_t &tr, Vector &vecRight, Vector &vecUp ) const
{
	if ( !tr.DidHit() || !tr.DidHitWorld() )
		return false;

	if ( tr.surface.flags & ( SURF_SKY | SURF_NODRAW | SURF_HITBOX ) )
		return false;

	Vector vecNormal = tr.plane.normal;
	VectorVectors( vecNormal, vecRight, vecUp );

	Vector vecCorners[4] =
	{
		tr.endpos + vecRight *  TF_PORTAL_HALF_WIDTH + vecUp *  TF_PORTAL_HALF_HEIGHT,
		tr.endpos + vecRight * -TF_PORTAL_HALF_WIDTH + vecUp *  TF_PORTAL_HALF_HEIGHT,
		tr.endpos + vecRight *  TF_PORTAL_HALF_WIDTH + vecUp * -TF_PORTAL_HALF_HEIGHT,
		tr.endpos + vecRight * -TF_PORTAL_HALF_WIDTH + vecUp * -TF_PORTAL_HALF_HEIGHT,
	};

	for ( int i = 0; i < 4; i++ )
	{
		trace_t cornerTrace;
		Vector vecStart = vecCorners[i] + vecNormal * 4.0f;
		Vector vecEnd   = vecCorners[i] - vecNormal * 4.0f;

		UTIL_TraceLine( vecStart, vecEnd, MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &cornerTrace );

		if ( !cornerTrace.DidHit() )
			return false;

		if ( cornerTrace.plane.normal.Dot( vecNormal ) < PORTALGUN_SURFACE_ANGLE_TOLERANCE )
			return false;
	}

	return true;
}
