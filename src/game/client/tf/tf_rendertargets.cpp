//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: L4D mod render targets are specified by and accessable through this singleton
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "tf_rendertargets.h"
#include "materialsystem/imaterialsystem.h"
#include "rendertexture.h"
#if defined( REPLAY_ENABLED )
#include "replay/replay_screenshot.h"
#endif

ConVar tf_water_resolution( "tf_water_resolution", "1024", FCVAR_NONE, "Needs to be set at game launch time to override." );
ConVar tf_monitor_resolution( "tf_monitor_resolution", "1024", FCVAR_NONE, "Needs to be set at game launch time to override." );
ConVar tf_portal_view_resolution( "tf_portal_view_resolution", "512", FCVAR_NONE, "Resolution of the live portal see-through render targets. Needs to be set at game launch time to override." );

//-----------------------------------------------------------------------------
// Purpose: Live "see through the portal" render targets -- one per portal
// colour, since both can be showing a view simultaneously. Named distinctly
// from the PORTAL-gated engine internals ("_rt_PortalBlue" etc, guarded
// behind an unrelated #ifdef PORTAL block in viewrender.cpp that this mod
// deliberately does not touch or enable) to avoid any name collision.
// Filled in every frame by CViewRender::DrawTFPortalViews (viewrender.cpp),
// hooked in next to the existing monitor system.
//-----------------------------------------------------------------------------
ITexture *CTFRenderTargets::CreatePortalViewTexture( const char *pszName, IMaterialSystem* pMaterialSystem, int iWidth, int iHeight )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		pszName,
		iWidth, iHeight, RT_SIZE_DEFAULT,
		pMaterialSystem->GetBackBufferFormat(),
		MATERIAL_RT_DEPTH_SHARED,
		0,
		CREATERENDERTARGETFLAGS_HDR );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ITexture *CTFRenderTargets::CreateItemModelPanelTexture( const char *pszName, IMaterialSystem* pMaterialSystem, int iSize )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		pszName,
		iSize, iSize, RT_SIZE_DEFAULT,
		pMaterialSystem->GetBackBufferFormat(),
		MATERIAL_RT_DEPTH_SHARED, 
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT,
		0 );
}

//-----------------------------------------------------------------------------
// Purpose: InitClientRenderTargets, interface called by the engine at material system init in the engine
// Input  : pMaterialSystem - the interface to the material system from the engine (our singleton hasn't been set up yet)
//			pHardwareConfig - the user's hardware config, useful for conditional render targets setup
//-----------------------------------------------------------------------------
extern const char *g_ItemModelPanelRenderTargetNames[];
extern const char *g_pszModelImagePanelRTName;
void CTFRenderTargets::InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig )
{
	BaseClass::InitClientRenderTargets( pMaterialSystem, pHardwareConfig, tf_water_resolution.GetInt(), tf_monitor_resolution.GetInt() );

	// rt for item model panels
	for ( int i = 0; i < ITEM_MODEL_IMAGE_CACHE_SIZE; i++ )
	{
		int index = m_tfRenderTargets.AddToTail();
		m_tfRenderTargets[index].Init( CreateItemModelPanelTexture( g_ItemModelPanelRenderTargetNames[i], pMaterialSystem, 256 ) );
	}

	// rt for CModelImagePanel
	int index = m_tfRenderTargets.AddToTail();
	m_tfRenderTargets[index].Init( CreateItemModelPanelTexture( g_pszModelImagePanelRTName, pMaterialSystem, 256 ) );

	// rt for the live portal see-through views (one per colour).
	// Sized to match the portal quad's real aspect ratio (64:108, from
	// TF_PORTAL_HALF_WIDTH/HEIGHT in tf_portal_shared.h) so the rendered
	// view isn't stretched when mapped onto it. 320x540 keeps that exact
	// ratio at a moderate resolution.
	int iPortalW = tf_portal_view_resolution.GetInt();
	int iPortalH = ( iPortalW * 108 ) / 64;
	int indexBlue = m_tfRenderTargets.AddToTail();
	m_tfRenderTargets[indexBlue].Init( CreatePortalViewTexture( "_rt_TFPortalBlue", pMaterialSystem, iPortalW, iPortalH ) );
	int indexOrange = m_tfRenderTargets.AddToTail();
	m_tfRenderTargets[indexOrange].Init( CreatePortalViewTexture( "_rt_TFPortalOrange", pMaterialSystem, iPortalW, iPortalH ) );

	CReplayScreenshotTaker::CreateRenderTarget( pMaterialSystem );
}

//-----------------------------------------------------------------------------
// Purpose: Shutdown client render targets. This gets called during shutdown in the engine
// Input  :  - 
//-----------------------------------------------------------------------------
void CTFRenderTargets::ShutdownClientRenderTargets()
{
	BaseClass::ShutdownClientRenderTargets();

	for ( int i = 0; i < m_tfRenderTargets.Count(); i++ )
	{
		m_tfRenderTargets[i].Shutdown();
	}
	m_tfRenderTargets.Purge();
}


static CTFRenderTargets g_TFRenderTargets;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CTFRenderTargets, IClientRenderTargets, 
	CLIENTRENDERTARGETS_INTERFACE_VERSION, g_TFRenderTargets );
CTFRenderTargets* g_pTFRenderTargets = &g_TFRenderTargets;