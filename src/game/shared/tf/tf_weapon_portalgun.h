//========= Portal Gun for TF2 - original implementation =================//
//
// Purpose: Portal Gun - Scout primary weapon (placeholder visuals: the
//          Scattergun's view/world models, referenced by path).
//
//          Fires two linked, colored portals into world geometry. Entities
//          that cross one portal's threshold emerge from its linked partner
//          with position, facing, and velocity all transformed to match the
//          receiving portal's orientation - velocity magnitude (speed) is
//          preserved through the transform, so momentum carries through
//          exactly the way it does in Portal. See tf_portal_shared.h/.cpp
//          for the transform math and game/server/tf/tf_portal.h for where
//          the actual teleport happens (in the portal entity's StartTouch).
//
// IMPORTANT: This file is 100% original code, written against the public
// Source SDK 2013 / TF2 headers only. Valve has never released Portal's
// engine source, and none of it was referenced here - the placement,
// teleport, and momentum-conservation logic is implemented from first-
// principles 3D geometry (the same category of basis-change / change-of-
// frame math used for mirrors, periscopes, and any render-to-texture
// camera), not anything Portal-specific.
//
// Status:
//   Phase 1 - weapon shell, portal placement targeting/validity      [done]
//   Phase 2 - linked portal entity pair, trigger touch detection     [done]
//   Phase 3 - teleport transform: position, eye angles, velocity     [done]
//   Phase 4 - real-time "see into the other portal" rendering        [next]
//
//==========================================================================//

#ifndef TF_WEAPON_PORTALGUN_H
#define TF_WEAPON_PORTALGUN_H
#ifdef _WIN32
#pragma once
#endif

#include "tf_weaponbase_gun.h"
#include "tf_portal_shared.h"

#if defined( CLIENT_DLL )
#define CTFWeaponPortalgun C_TFWeaponPortalgun
#include "c_tf_portal.h"
#else
#include "tf_portal.h"
#endif

//=============================================================================
//
// Portal Gun.
//
//=============================================================================
class CTFWeaponPortalgun : public CTFWeaponBaseGun
{
public:

	DECLARE_CLASS( CTFWeaponPortalgun, CTFWeaponBaseGun );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CTFWeaponPortalgun();

	virtual void	Precache( void );
	virtual int		GetWeaponID( void ) const			{ return TF_WEAPON_PORTALGUN; }

	// Left click places/moves the blue portal, right click the orange one -
	// exactly like Portal's own control scheme.
	virtual void	PrimaryAttack( void );
	virtual void	SecondaryAttack( void );

	// The portal gun doesn't consume ammo on fire in Portal, and Phase 1
	// doesn't model an ammo type for it yet - always report "has ammo" so
	// CanAttack()/base-class ammo checks don't block firing.
	virtual bool	HasPrimaryAmmo( void )				{ return true; }
	virtual bool	HasSecondaryAmmo( void )			{ return true; }

private:

	void	FirePortal( PortalColor_t portalColor );

	// Validates a candidate placement: the surface must be roughly flat
	// across the whole footprint of the portal ellipse (checked via corner
	// traces, not just the center hit), and not sky/nodraw/a hitbox. On
	// success, fills in the placement basis (right/up, derived from the
	// surface normal) the portal entity uses for its own orientation.
	bool	IsValidPortalPlacement( const trace_t &tr, Vector &vecRight, Vector &vecUp ) const;

	// Portal spawning is server-only (not client-predicted) - see the
	// design note above FirePortal() in the .cpp for why. Each player's
	// portal gun owns exactly one blue and one orange portal; firing again
	// relocates the existing one rather than creating a new one.
#if defined( GAME_DLL )
	CHandle< CTFPortal >	m_hPortal[ PORTAL_COLOR_COUNT ];
#endif

	CTFWeaponPortalgun( const CTFWeaponPortalgun & );
};

#endif // TF_WEAPON_PORTALGUN_H
